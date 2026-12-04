| Deliverable 5                         | CS 4620                     |
| ------------------------------------- | --------------------------- |
| SOP++: language-informed optimization | Course Project · pillar (a) |


# SOP Optimization Requirements

These requirements cover two optimizations that use facts only `topc` knows. LLVM never sees those facts, because by the time it gets the program every value is an `i64`:

- **T1, bounds-check elimination.** It removes an index check that can never fail.
- **T2, stable-sequence hoisting.** It reads a sequence's handle once before a loop, not on every iteration.

The language does not change. Every program that Deliverable 4 accepts is still accepted, every program it rejects is still rejected, and each one does the same thing when it runs. Each requirement is one testable rule, followed by the tests that prove it.

T2 replaces the TBAA alias classes of the first proposal, in response to the proposal feedback. Its soundness argument is local to one loop and uses the same facts as T1. The alias classes are an optional T3 (D5-R16). T3 was not implemented.

| Section                                                  | Requirements          |
| -------------------------------------------------------- | --------------------- |
| [Builds](#builds)                                        | R1–R3                 |
| [T1: bounds-check elimination](#t1-bounds-check-elimination) | R4–R8             |
| [T2: stable-sequence hoisting](#t2-stable-sequence-hoisting) | R9–R11            |
| [Inspection](#inspection)                                | R12, R13              |
| [Check counter](#check-counter)                          | R14                   |
| [Evaluation](#evaluation)                                | R15                   |
| [Non-goals](#non-goals)                                  | R16                   |

[Conventions](#conventions) · [Coverage matrix](#coverage-matrix) · [Traceability matrix](#traceability-matrix) · [Considered and rejected](#considered-and-rejected)


---



# Conventions

These define terms used below. They are not requirements.

**Runs and failure.** These are as in REQUIREMENTS4. A program is built with `bin/build.sh prog.top` and run as `./prog ARGS`. An operation **fails** when the program prints `[error] Error: Execution error, code: -1`, exits with status 255, and prints nothing after it.

**Range loop.** A numeric-range `for (i : lo .. hi)` or `for (i : lo .. hi by k)`. Its **binder** is `i`, and its **body** is everything inside it, including nested loops but not the bodies of lambdas.

**Base.** In `b[e]`, `&b[e]` and `#b`, the base `b` is either a variable `s` or `*p` for a variable `p`. The base's **variable** is `s` or `p`. The **handle** is the `i64` address of the sequence's block, the value stored in `s` or `*p`.

**Writes.** A loop body **writes** a variable `x` when it contains `x = …`, a nested range or sequence `for` whose binder is `x`, `&x` (a borrow of the whole variable), a destroy of `x`, or a declaration of `x`, such as a `case` arm binder named `x`. `&b[e]` borrows one slot and is not a write. Writes are matched by name, not by declaration, so a binder that reuses a variable's name cannot hide a later write to that variable.

**Proven.** An access is **proven** when T1's conditions (D5-R5 to D5-R7) hold for it. Every other access is **kept**.

**Examples.** Functions named in an example come from this prelude:

| Function | Definition                                                  |
| -------- | ----------------------------------------------------------- |
| `set`    | `set(p, v) { *p = v; return 0; }`                           |
| `bump`   | `bump(p) { *p = *p + 5; return 0; }`                        |
| `shrink` | `shrink(s) { return s[0:1]; }`                              |
| `sum`    | `sum(q) { var i, t; t = 0; for (i : 0 .. #*q) { t = t + (*q)[i]; } return t; }` |
| `dbl`    | `dbl(q) { var i, r; for (i : 0 .. #*q) { r = set(&(*q)[i], (*q)[i] * 2); } return 0; }` |


---



# Builds

**D5-R1.** `topc` has three builds:

- `topc -do` runs no optimization and neither T1 nor T2.
- `topc --no-sop-opt` runs LLVM's standard `O2` pipeline only.
- `topc`, the default, runs `O2` with T1 and T2.

`--san` combines with each of them, and `--count-checks` (D5-R14) and `--pbounds` (D5-R12) work in all three. Two hidden flags, `--no-sop-bce` (T2 only) and `--no-sop-hoist` (T1 only), exist for tests and benchmarks.

**Tests** — `system/run.py --mode none|std|sop` (the whole suite per build) · driver `d5.flags` (`--help` lists the flags) · driver `d5.ir.bce`

|     | Case                               | Input                                                       | Result                                 |
| --- | ---------------------------------- | ----------------------------------------------------------- | -------------------------------------- |
| ✓   | the default build removes a check  | `topc --count-checks --asm` on `opt-dbl.top`                | no `call @_top_bounds_error`           |
| ✓   | the standard build keeps it        | `topc --no-sop-opt --count-checks --asm` on `opt-dbl.top`   | the call is present                    |
| ✓   | no optimization                    | `topc -do --asm` on `opt-dbl.top`                           | two branches marked `!sop.bce`, check present |

**D5-R2.** The flags change only code generation. A program is accepted or rejected, with the same message, whatever flags are given.

**Tests** — `system/run.py --mode none|std|sop` (every `*error.top` is rejected in every build)

**D5-R3.** In every build, every program prints the same output, exits with the same status, fails at the same operation with the same message, and runs clean under the sanitizer. This holds for every TOP, SOP and Deliverable 4 memory test, and for every test below.

**Tests** — `bin/run-d5-modes.sh` (runs `system/run.py` and `bin/run-sop-memory-tests.sh` in all three builds) · every `system/opttests/*.expected`, run in all three builds

|     | Case                                    | Input                         | Result                                  |
| --- | --------------------------------------- | ----------------------------- | --------------------------------------- |
| ✓   | an optimized loop                       | `opt-dbl`, run with `3`       | prints `2 4 6 0` in every build         |
| ✗   | a kept check still fails the same way   | `opt-pairs`, run with `3`     | prints `2 3`, then fails, in every build |
| ✓   | two borrows of one sequence             | `opt-alias`                   | prints `11 22 33`, then `22 44 66`, in every build |


---



# T1: bounds-check elimination

## Pattern

**D5-R4.** T1 considers `b[e]` and `&b[e]` in the body of a range loop whose upper bound is `#b` for the same base `b`. Accesses outside a range loop, accesses inside a lambda in the body, and accesses whose base is not `s` or `*p` are kept. A lambda may run after the loop ends, so the loop's facts do not cover it.

**Tests** — `unit/semantic/BoundsFactsTest.cpp` (`D5-R4`) · `system/opttests/opt-funval.top`

|     | Case                         | Input                                                                  | Result                     |
| --- | ---------------------------- | ---------------------------------------------------------------------- | -------------------------- |
| ✓   | a read in the body           | `sum`                                                                  | `(*q)[i]` proven           |
| ✓   | a slot borrow in the body    | `dbl`                                                                  | `&(*q)[i]` and `(*q)[i]` proven |
| ✓   | a local sequence             | `for (i : 0 .. #s) { t = t + s[i]; }`                                  | `s[i]` proven              |
| ✗   | outside a range loop         | `x = s[i];`                                                            | kept                       |
| ✗   | inside a lambda in the body  | `for (i : 0 .. #s) { g = (p) => (*p)[i]; t = t + g(&s); }`             | `(*p)[i]` kept             |

## Conditions

**D5-R5.** The lower bound `lo` is an integer literal of at least 0. The step is either not written or a positive integer literal. Together with D4-R15 and D4-R17, this keeps the counter in `[lo, #b)` on every iteration: it starts at `lo`, only grows, and stops before it would pass `hi` or overflow.

**Tests** — `unit/semantic/BoundsFactsTest.cpp` (`D5-R5`) · `system/opttests/opt-step.top`, `opt-overflow.top`

|     | Case                       | Input                                              | Result                           |
| --- | -------------------------- | -------------------------------------------------- | -------------------------------- |
| ✓   | a literal positive step    | `for (i : 0 .. #s by 2) { output s[i]; }`          | proven                           |
| ✓   | a step that would overflow | `for (i : 0 .. #s by 9223372036854775807)`         | proven; prints `s[0]` only       |
| ✓   | a non-zero literal start   | `for (i : 1 .. #s)`                                | proven                           |
| ✗   | a variable step            | `for (i : 0 .. #s by k)`                           | kept                             |
| ✗   | a negative start           | `for (i : -1 .. #s)`                               | kept; fails on `s[-1]`           |
| ✗   | a computed start           | `for (i : n .. #s)`                                | kept                             |

**D5-R6.** The index is exactly the binder `i`, and the bound is `#b` for the same base: the same variable `s`, or `*p` for the same variable `p`.

**Tests** — `unit/semantic/BoundsFactsTest.cpp` (`D5-R6`) · `system/opttests/opt-pairs.top`, `opt-bounds.top`

|     | Case                          | Input                                                   | Result                              |
| --- | ----------------------------- | ------------------------------------------------------- | ----------------------------------- |
| ✓   | the binder itself             | `sum`                                                   | proven                              |
| ✗   | an expression of the binder   | `opt-pairs`: `output (*q)[i + 1]`                       | kept; fails on the last iteration   |
| ✗   | a bound one past the end      | `for (i : 0 .. #s + 1) { output s[i]; }`                | kept; fails after printing `s`      |
| ✗   | another sequence's length     | `for (i : 0 .. #t) { output s[i]; }`, `#t > #s`         | kept; fails at `i = #s`             |
| ✗   | an index of a second sequence | `addto`: `(*b)[i]` under bound `#*a`                    | `(*b)[i]` kept; `(*a)[i]` proven    |

**D5-R7.** The body writes neither the binder nor the base's variable (Conventions: assignment, a nested `for` binder, a whole borrow, a destroy, or a declaration). A write to either can make the index or the sequence different from the ones the bound was computed for.

**Tests** — `unit/semantic/BoundsFactsTest.cpp` (`D5-R7`) · `system/opttests/opt-rebind.top`, `opt-binder.top`, `opt-shadow.top`

|     | Case                                   | Input                                                                     | Result                         |
| --- | -------------------------------------- | ------------------------------------------------------------------------- | ------------------------------ |
| ✗   | the sequence is reassigned             | `for (i : 0 .. #s) { output s[i]; s = shrink(s); }`                       | kept; prints `1`, then fails   |
| ✗   | the borrowed formal is reassigned      | `for (i : 0 .. #*p) { t = t + (*p)[i]; p = q; }` with `#*q = 1`           | kept; fails                    |
| ✗   | the binder is changed through a borrow | `for (i : 0 .. #s) { r = bump(&i); output s[i]; }`                        | kept; fails                    |
| ✗   | a nested loop rebinds the binder       | `for (i : 0 .. #s) { for (i : 5 .. 7) { output i; } output s[i]; }`       | kept; prints `5 6`, then fails |
| ✗   | a nested loop rebinds the formal       | `for (i : 0 .. #*q) { for (q : r) { output (*q)[i]; } }`                  | kept; prints `9`, then fails   |
| ✗   | a write after an arm reusing the name  | `opt-shadow` 1: `output s[i]; case … { Full(s) -> … } s = shrink(s);`     | kept; prints `1 0`, then fails |
| ✓   | the slot borrow `&b[i]`                | `dbl`                                                                     | proven                         |
| ✓   | a different variable is written        | `for (i : 0 .. #s) { t = t + s[i]; }`                                     | proven                         |

## Effect

**D5-R8.** In the default build, a proven access runs no check. In `-do` it keeps its check; in `--no-sop-opt` it keeps it unless LLVM removes it on its own. A kept access keeps its check in every build and fails exactly as D4-R6 says. T1 never adds, moves or reorders an operation: it only takes away a branch that could never be taken.

**Tests** — driver `d5.ir.bce` · `system/opttests/*.checks` · `opt-sum`, `opt-dbl`, `opt-local`, `opt-nested`

|     | Case                               | Input                                  | Result                                         |
| --- | ---------------------------------- | -------------------------------------- | ---------------------------------------------- |
| ✓   | proven checks are gone             | `opt-dbl` (default build)              | `--count-checks` reports `0`                   |
| ✓   | the same program, unoptimized      | `opt-dbl` (`-do`)                      | one check per access per iteration             |
| ✓   | rows of a nested sequence          | `opt-nested`                           | outer and inner accesses proven; same output   |
| ✗   | a kept check fails as before       | `opt-bounds`, case `1`                 | fails after printing the sequence, every build |


---



# T2: stable-sequence hoisting

**D5-R9.** In a range loop whose body does not write the base's variable, the default build reads the base's handle once, before the loop. Every `b[e]`, `&b[e]` and `#b` in the body then uses that handle. Only D5-R7 matters here, and only for the base's variable: the index and the step may be anything. A base `*p` is hoisted only when the bound is `#*p` (D5-R10).

The handle cannot change during the loop. The slot that holds it changes only when the variable is written, which is excluded, or when something writes through a borrow of it. A borrow can neither overwrite nor move an owned value, so no callee can replace the sequence.

**Tests** — driver `d5.ir.hoist` (fixture `system/opttests/opt-hoist.top`, built with T1 off so that LLVM keeps the kernel out of line: under `--no-sop-opt` the handle is loaded in every loop header; under `--no-sop-bce`, T2 alone, in none) · `unit/semantic/BoundsFactsTest.cpp` (`D5-R9`) · `system/opttests/opt-dbl.top`, `opt-alias.top`, `opt-hoist.top`

|     | Case                               | Input                                 | Result                                                 |
| --- | ---------------------------------- | ------------------------------------- | ------------------------------------------------------ |
| ✓   | a borrowed sequence                | `dbl`                                 | `*q` read once before the loop                         |
| ✗   | a borrow that is not the bound's   | `addto`'s `(*b)[i]`                   | `*b` not hoisted (D5-R10); its check stays             |
| ✓   | two borrows of one sequence        | `opt-alias`: `addto(&x, &x)`          | prints `22 44 66`, as unoptimized                      |

**D5-R10.** T2 reads nothing before the loop that the unoptimized program does not read. Hoisting `s` loads only `s`'s own slot. Hoisting `*p` reads through `p`, so it happens only when the bound is `#*p`, which has already read through `p` (D4-R13); otherwise `p` may be an unassigned borrow that a loop running zero times, or an access never reached, would never touch. When `b` is the bound's base, `#b` in the body is the bound's value. No other length is moved out of the loop, and nothing is read through the handle before the first iteration.

**Tests** — `system/opttests/opt-zero.top`, `opt-unassigned.top` · `unit/semantic/BoundsFactsTest.cpp` (`D5-R10`) · driver `d5.ir.hoist`

|     | Case                                    | Input                                                  | Result                   |
| --- | --------------------------------------- | ------------------------------------------------------ | ------------------------ |
| ✓   | zero iterations, unassigned sequence    | `var s, i; for (i : 0 .. 0) { output s[i]; }`          | prints nothing; clean    |
| ✓   | zero iterations, empty sequence         | `s = [1][0:0]; for (i : 0 .. #s) { output s[i]; }`     | prints nothing; clean    |
| ✓   | `#b` in the body                        | `for (i : 0 .. #s) { output #s; }`                     | prints `#s`, `#s` times  |
| ✗   | `*p` unassigned, bound not `#*p`        | `opt-unassigned` 1: `for (i : 0 .. k * 3) { … (*p)[i] … }` while `p` is unassigned | `*p` not hoisted; prints `6`; clean |
| ✗   | `*p` unassigned, access not reached     | `opt-unassigned` 2: `for (i : 0 .. 3) { if (k > 0) { … (*p)[i] … } }` | `*p` not hoisted; prints `6`; clean |

**D5-R11.** A loop whose body writes the base's variable is not hoisted. Each access reads the variable as it is at that moment, so after `s = shrink(s)` the next access sees the new, shorter sequence, and the old one, already released, is never read.

**Tests** — `system/opttests/opt-rebind.top`, `opt-shadow.top`, `opt-declared.top` (run under `--san`) · `unit/semantic/BoundsFactsTest.cpp` (`D5-R9`)

|     | Case                       | Input                                                         | Result                                       |
| --- | -------------------------- | ------------------------------------------------------------- | -------------------------------------------- |
| ✗   | the sequence is replaced   | `for (i : 0 .. #s) { output s[i]; s = shrink(s); }`           | not hoisted; prints `1`, then fails; clean   |
| ✗   | the formal is replaced     | `for (i : 0 .. #*p) { t = t + (*p)[i]; p = q; }`              | not hoisted; the second iteration reads `*q` and fails, since `#*q = 1` |
| ✗   | declared in the body       | `opt-declared`: `case *p of { Full(v) -> output v[i]; … }`, with an outer `v` | not hoisted; prints the arm's `v`, not the outer one |


---



# Inspection

**D5-R12.** `topc --pbounds prog.top` prints one line for each `b[e]` and `&b[e]` in the program. Each line gives the function, the line, the access, and either `removed:` with the fact that proves it or `kept:` with the first condition that fails. Conditions are checked in this order: in a range loop, not in a lambda, base is `s` or `*p` (D5-R4); the index is a binder (D5-R6); the lower bound, then the step (D5-R5); the bound (D5-R6); writes (D5-R7). It also prints one `hoisted:` line for each base T2 hoists, with its fact: the loop does not write the base's variable. Nothing is compiled.

**Tests** — driver `d5.pbounds` (snapshot `system/opttests/opt-report.top.pbounds`)

|     | Case                     | Input                       | Result                                                                      |
| --- | ------------------------ | --------------------------- | --------------------------------------------------------------------------- |
| ✓   | a proven access          | `dbl`'s `(*q)[i]`           | `removed: i in [0, #*q); the loop writes neither i nor q`                   |
| ✗   | a kept access            | `pairs`' `(*q)[i + 1]`      | `kept: the index is not a loop variable`                                    |
| ✓   | a hoisted base           | `dbl`'s loop                | `hoisted: *q; the loop does not write q`                                    |

**D5-R13.** Code generation marks each proven check's branch with `!sop.bce`, whose operand is the same fact text that `--pbounds` prints. The custom pass `SOPBoundsCheckElim` runs first in the default pipeline. It turns each marked branch into a jump to the in-bounds path and leaves every unmarked branch alone. The marker appears in `-do --asm` output, which runs no passes, so the IR shows both the proof and, in the default build, its effect.

**Tests** — driver `d5.ir.bce` (marker present under `-do`; marked branch gone by default; unmarked check in `opt-pairs` still present by default) · `unit/codegen/BoundsCheckElimTest.cpp`


---



# Check counter

**D5-R14.** A program built with `--count-checks` counts every index check (`s[i]`, `&s[i]`) as it runs, including one that fails. At exit, normally or by failure, it prints `bounds checks executed: N` to stderr. Its stdout and exit status are those of the same build without the flag. The custom pass `SOPCheckCounter` adds the counting after every other pass, so it counts the check branches that survived that build. If LLVM merged two checks into one branch, that branch counts once. Slice checks are not index checks and are not counted.

**Tests** — `system/opttests/*.checks` (expected counts per build) · driver `d5.counter.stdout_unchanged` · `unit/codegen/BoundsCheckElimTest.cpp` (`D5-R14`)

|     | Case                          | Input                            | Result                                          |
| --- | ----------------------------- | -------------------------------- | ----------------------------------------------- |
| ✓   | unoptimized                   | `opt-dbl`, `3`, `-do`            | `6` (two accesses × 3 iterations)               |
| ✓   | default                       | `opt-dbl`, `3`                   | `0`                                             |
| ✗   | a failing check is counted    | `opt-pairs`, `3`, default        | `3`; stdout as without the flag; exit 255       |


---



# Evaluation

**D5-R15.** `bench/run.py` builds every kernel in `bench/` in the three builds and the two ablations, `t1` (`--no-sop-hoist`) and `t2` (`--no-sop-bce`), and reports, for each one: wall-clock time (median of repeated runs), index checks executed (`--count-checks` build), and vector instructions in the optimized IR. It writes `bench/results.md`. Inputs are generated literals, slices sized at run time, and repetition, because SOP has no general sequence builder.

**Tests** — `bench/run.py --quick` (runs each kernel once and checks that the three builds print the same output)


---



# Non-goals

**D5-R16.** These are left out on purpose:

1. Downward, variable-step, or computed-start loops (they are kept).
2. Relating two sequences' lengths, as in `b[i]` under bound `#a`.
3. Moving any length other than the bound's out of a loop.
4. Slice and step checks.
5. Loop versioning.
6. Devirtualization: LLVM already turns calls through the constant function table into direct calls.
7. Any change to the language.

T3, the ownership alias classes of the first proposal, was optional and was not implemented. If it is done later, it sits behind `--sop-tbaa` and a tag checker.

**Tests** — `unit/semantic/BoundsFactsTest.cpp` (`D5-R16`: a downward loop is kept; a variable step, a computed start and a second sequence are covered under D5-R5 and D5-R6)


---



# Coverage matrix

One row per legality boundary or interaction, and the tests on each side of it.

| Boundary                                   | Proven / hoisted side           | Kept side (near miss)                         | Run-time evidence                        |
| ------------------------------------------ | ------------------------------- | --------------------------------------------- | ---------------------------------------- |
| inside a range loop (R4)                   | `sum`, `dbl`                    | access outside a loop; inside a lambda        | `opt-funval`                             |
| lower bound (R5)                           | `0`, `1`                        | `-1`, `n`                                     | `opt-step` (fails on `s[-1]`)            |
| step (R5)                                  | none, `by 2`, `by 2^63-1`       | `by k`                                        | `opt-step`, `opt-overflow`               |
| index is the binder (R6)                   | `i`                             | `i + 1`                                       | `opt-pairs` (fails)                      |
| bound is `#b` of the same base (R6)        | `#*q`, `#s`                     | `#s + 1`, `#t`                                | `opt-bounds` (fails)                     |
| the base's variable not written (R7, R9)   | `&(*q)[i]` only                 | `s = shrink(s)`, `p = q`                      | `opt-rebind` (fails; clean)              |
| a name reused by a `case` binder (R7, R11) | —                               | arm binder `s`, `i`, `v`                      | `opt-shadow` (fails; clean), `opt-declared` |
| reading through `*p` early (R10)           | bound `#*p`                     | bound `k * 3`; access under `if`              | `opt-unassigned` (clean)                 |
| the binder not written (R7)                | `t = t + s[i]`                  | `bump(&i)`, nested `for (i …)`                | `opt-binder` (fails)                     |
| nested `for` binders (R7)                  | inner loop on another binder    | nested `for (q : r)`                          | `opt-binder` (prints `9`, fails)         |
| zero iterations (R10)                      | —                               | unassigned / empty sequence                   | `opt-zero` (clean)                       |
| aliasing borrows (R9)                      | `addto(&x, &x)`                 | —                                             | `opt-alias`                              |
| existing TOP feature                       | function value in the body      | lambda indexing its own parameter             | `opt-funval`                             |
| nested sequences                           | rows via `&t[j]`                | —                                             | `opt-nested`                             |
| every existing program                     | —                               | —                                             | `bin/run-d5-modes.sh`                    |


---



# Traceability matrix

One row per requirement and the tests that prove it.

| Requirement | Section                  | Tests                                                                                     |
| ----------- | ------------------------ | ----------------------------------------------------------------------------------------- |
| D5-R1       | Builds                   | `run.py --mode`, driver `d5.flags`                                                        |
| D5-R2       | Builds                   | `run.py --mode none|std|sop`                                                              |
| D5-R3       | Builds                   | `bin/run-d5-modes.sh`; every `opttests/*.expected` in three builds                        |
| D5-R4       | T1 · Pattern             | `BoundsFactsTest` `D5-R4`; `opt-funval`                                                   |
| D5-R5       | T1 · Conditions          | `BoundsFactsTest` `D5-R5`; `opt-step`, `opt-overflow`                                     |
| D5-R6       | T1 · Conditions          | `BoundsFactsTest` `D5-R6`; `opt-pairs`, `opt-bounds`                                      |
| D5-R7       | T1 · Conditions          | `BoundsFactsTest` `D5-R7`; `opt-rebind`, `opt-binder`, `opt-shadow`                       |
| D5-R8       | T1 · Effect              | driver `d5.ir.bce`; `opttests/*.checks`; `opt-sum`, `opt-dbl`, `opt-local`, `opt-nested`  |
| D5-R9       | T2                       | driver `d5.ir.hoist`; `BoundsFactsTest` `D5-R9`; `opt-dbl`, `opt-alias`, `opt-hoist`      |
| D5-R10      | T2                       | `opt-zero`, `opt-unassigned`; `BoundsFactsTest` `D5-R10`; driver `d5.ir.hoist`            |
| D5-R11      | T2                       | `opt-rebind`, `opt-shadow`, `opt-declared`; `BoundsFactsTest` `D5-R9`                     |
| D5-R12      | Inspection               | driver `d5.pbounds`                                                                       |
| D5-R13      | Inspection               | driver `d5.ir.bce`; `BoundsCheckElimTest`                                                 |
| D5-R14      | Check counter            | `opttests/*.checks`; driver `d5.counter.stdout_unchanged`; `BoundsCheckElimTest`          |
| D5-R15      | Evaluation               | `bench/run.py --quick`                                                                    |
| D5-R16      | Non-goals                | `BoundsFactsTest` `D5-R16`                                                                |


---



# Considered and rejected

These are alternatives we looked at and dropped. They are not requirements.

**TBAA alias classes as the second transformation.** These were the first proposal's T2. Every memory access gets a tag (length word, slot holding an owned value, slot holding a Copy value), and LLVM may assume that differently tagged accesses never touch the same word. In a hand prototype this unlocked the same vectorization as T2. But a wrong tag anywhere in the program is a silent miscompile, as the feedback points out, while T2 can only be wrong inside a loop the analysis approved. The classes were left as an optional T3, behind a run-time checker (D5-R16), and were not implemented.

**LLVM's `!invariant.load` on the handle load.** It is one line of code, but it promises that the memory never changes anywhere in the program. The caller's variable does change after the call returns, so the promise would be false and the program's behavior undefined.

**Hoisting every length out of the loop.** If the loop runs zero times, the unoptimized program never reads the length, and the sequence variable may be unassigned (`opt-zero`). Reading it early could crash a correct program. Only the bound's length is reused, because the loop has already read it.

**Removing checks in code generation instead of in a pass.** Skipping the branch while emitting IR would be simpler. But then the `-do` build would also lose it, the IR would not show what was removed and why, and the three-build comparison would mix two effects. Marking the branch and folding it in `SOPBoundsCheckElim` keeps the proof visible and the transformation switchable.

**Devirtualization.** Calls to named functions load from `_top_ftable`, a constant global, and LLVM's `O2` already turns them into direct calls. There was nothing left to win.
