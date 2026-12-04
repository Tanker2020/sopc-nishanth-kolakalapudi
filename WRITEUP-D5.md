# WRITEUP-D5: Ownership-Informed Bounds-Check Elimination

Nishanth Kolakalapudi · CS 4620 · Deliverable 5 (language-informed optimization, Integrated)

## 1. What I built, and how it differs from the proposal

`topc` now uses two facts that only the SOP compiler knows to make loops over sequences cheaper:

- **T1, bounds-check elimination.** Removes an index check that can never fail.
- **T2, stable-sequence hoisting.** Reads a sequence's handle (the address of its block) once, before a loop, instead of on every iteration.

T1 is a semantic analysis, `BoundsFacts`, plus a custom LLVM pass, `SOPBoundsCheckElim`, that removes the proven checks. T2 is done in code generation. A second custom pass, `SOPCheckCounter`, counts the checks that are left when the program runs.

**Scope change after feedback.** The first proposal's second transformation was a set of TBAA (type-based alias analysis) classes: every memory access tagged as a length word, a slot holding an owned value, or a slot holding a Copy value. The feedback accepted the proposal but asked:

> What is your second transformation if you cannot convince yourself they are sound?

A wrong alias tag gives no error. It is a silent miscompile anywhere in the program. So I replaced it with T2, whose soundness argument covers one loop and uses the same facts as T1. Before committing to it, I checked that it buys the same thing. I applied each transformation by hand to the unoptimized IR of a function that doubles a borrowed sequence, then ran LLVM 22 `opt -O2` with the function kept out of line:

| Applied by hand | LLVM 22 `-O2` result on the doubling loop |
| --- | --- |
| nothing | every check kept; "loop not vectorized" |
| T1 only | checks gone; still not vectorized, because the handle `*q` is reloaded every iteration |
| T1 + TBAA alias classes | vectorized (width 2, interleave 2) |
| T1 + T2 | vectorized (width 2, interleave 2) |

The alias classes stay an optional T3 in REQUIREMENTS5 (D5-R16), and I did not implement them. Everything else in the revised proposal was built, with four differences:

- The T2 IR test runs with T1 off, because with T1 on LLVM inlines its fixture (section 4).
- Two hidden flags, `--no-sop-bce` and `--no-sop-hoist`, turn off one transformation each, for that test and the benchmark.
- Under `--count-checks`, index failures call `_top_bounds_error` so the counter can find them (the fallback named in the proposal's risks).
- A borrowed sequence `*p` is hoisted only when the loop's bound is `#*p` (section 5).

## 2. The invariant

> A check on `b[i]` is removed only where `0 ≤ i < #b` holds every time the access runs. A handle is reused across a loop only where nothing in the loop can change which sequence `b` names.

Both halves rest on facts the earlier deliverables already enforce:

| Fact | Enforced by | Used by |
| --- | --- | --- |
| A range loop's counter starts at `lo`, moves by `step`, and stops before `hi` or overflow, whatever the body does | code generation (D4-R13, R15–R17) | T1 |
| A sequence's length never changes after allocation | the sequence layout (D4-R1, R11) | T1, T2 |
| A borrow exists only as a call argument or a `for` iterable, and nothing overwrites or moves an owned value through a borrow | the borrow checker and ownership rules (D3-R8, R17, R20) | T1, T2 |
| A moved sequence is never read again | move analysis (D3) | T1 |

The new analysis adds what is local to one loop: the bound is `#b` of the same base, the index is the binder, the lower bound and step are safe literals, and the body never writes the binder or the base's variable (REQUIREMENTS5 D5-R4 to D5-R7, D5-R9).

**What would go wrong without the check.** In `for (i : 0 .. #s) { output s[i]; s = shrink(s); }`, the second iteration reads `s[1]` of a one-element sequence. With the check removed, the program would read past the end of a block. With the handle hoisted, it would read the old sequence, which `shrink` has already freed. Both are memory errors that the unoptimized program turns into a clean failure.

## 3. Where each part of the invariant is checked

| Rule | Code path | Tests |
| --- | --- | --- |
| The access is in a range loop's body, not in a lambda (D5-R4) | `BoundsFactsBuilder::walk` tracks enclosing range loops and lambdas (`src/semantic/ownership/BoundsFacts.cpp`) | `BoundsFactsTest` D5-R4; `opt-funval` |
| The index is the binder of an enclosing loop (D5-R6) | `judge`: the innermost loop whose binder resolves, through the symbol table, to the index's declaration | `BoundsFactsTest` D5-R6; `opt-pairs` |
| `lo` is a literal `>= 0`; the step is absent or a positive literal (D5-R5) | `judge` → `isLiteralAtLeast` | `BoundsFactsTest` D5-R5; `opt-step`, `opt-overflow` |
| The bound is `#b` of the same base (D5-R6) | `judge` compares `BoundsFacts::baseKey` (declaration, dereferenced or not) | `BoundsFactsTest` D5-R6; `opt-bounds` |
| The body writes neither the binder nor the base's variable (D5-R7) | `collectWrites`: assignment, nested `for` binder, whole borrow, destroy, declaration; matched by name | `BoundsFactsTest` D5-R7; `opt-rebind`, `opt-binder`, `opt-shadow` |
| Only proven checks are removed (D5-R13) | Code generation marks the branch `!sop.bce`; `SOPBoundsCheckElimPass` folds only marked branches, first in the pipeline (`src/optimizer/SOPPasses.cpp`) | `BoundsCheckElimTest`; driver `d5.ir.bce` |
| A handle is reused only when its variable is not written (D5-R9) | `planHoists` uses the same `collectWrites`; `CodeGenVisitor::generate(ASTRangeForStmt*)` reads the handle after `lo`/`hi`/`step` | driver `d5.ir.hoist`; `opt-rebind`, `opt-shadow`, `opt-declared` under the sanitizer |
| Nothing is read before the loop that the unoptimized program does not read (D5-R10) | `planHoists` hoists `*p` only when the bound is `#*p`; only the handle is hoisted; the bound's length is `hi` itself | `opt-zero`, `opt-unassigned` |

Both decisions can be inspected. `--pbounds` prints each one with the fact behind it, and code generation copies the fact into the IR as the branch's `!sop.bce` operand:

```
$ topc --pbounds opt-report.top
dbl line 9: hoisted: *q; the loop does not write q
dbl line 9: (*q)[i] removed: i in [0, #*q); the loop writes neither i nor q
addto line 15: (*b)[i] kept: the bound is not #*b
$ topc -do --asm opt-dbl.top
  br i1 %index.inbounds, label %index.ok, label %index.fail, !sop.bce !0
!0 = !{!"i in [0, #*q); the loop writes neither i nor q"}
```

The facts the new analysis trusts are enforced elsewhere, and their existing tests still run:

- **Borrows are only call arguments or `for` iterables** (D3-R8, D3-R17). Enforced by `BorrowChecker::check`.
- **No owned value is overwritten or moved out through a borrow** (D3-R20). Enforced by `BorrowChecker` and, for callees, `FunctionEffectSummaries`, which report, for example, `cannot overwrite the owned value '*p' through a borrow`.
- **The hidden counter.** Enforced by `generate(ASTRangeForStmt*)`, which evaluates `lo`, `hi` and `step` once and stops before overflow.

## 4. The main design tradeoff, and a limitation

**Tradeoff: a syntactic proof in the front end versus a general analysis in LLVM.** T1 proves an access safe from a small set of source patterns, decided on the AST, where ownership and borrow facts are exact. A general analysis would cover more loops (downward loops, computed starts, two sequences of equal length), but it would have to rediscover facts LLVM cannot see once every value is an `i64`. I chose the narrow pattern because each condition is one check in `judge` with its own near-miss test, and because a missed optimization costs only speed while an unsound one costs memory safety. Section 7 shows the narrow pattern is enough in practice: the default build runs no per-element check in six of the seven benchmark kernels (in `axpy`, T1 keeps the second sequence's check and LLVM removes it after inlining), and the seventh is the near miss it is meant to leave alone.

**Limitation: T2 only pays off in functions LLVM keeps out of line.** When a kernel is inlined into the function that owns its sequence, the handle becomes a local value, and LLVM keeps it in a register without T2's help. LLVM inlines aggressively, even kernels called through a function value. T2's effect is visible only where the kernel stays out of line. In `opt-hoist` that is when T1 is off: driver `d5.ir.hoist` builds it with `--no-sop-opt`, where the handle is loaded in every loop header, and with `--no-sop-bce` (T2 alone), where it is loaded in none. With T1 on, LLVM inlines the kernel and T2 has nothing left to do (section 7).

## 5. Bugs found during implementation and review

**Nested loop binders are writes.** My first write rule said only that the body must not *assign* the binder or the sequence's variable, or borrow either one whole. A reviewer found this program, which satisfied that rule:

```
f(q, r) { var i; for (i : 0 .. #*q) { for (q : r) { output (*q)[i]; } } return 0; }
main() { var s, t; s = [1, 2, 3]; t = [[9]]; return f(&s, &t); }
```

The inner sequence `for` rebinds `q` to each row of `t` without any assignment in the source. So `(*q)[1]` reads a one-element row under a bound computed from `[1, 2, 3]`. Unoptimized, the program prints `9` and then fails. With the check removed, it would read past the end of the row. The lowering makes the cause visible: both loop forms store their binder at the top of each iteration (`generate(ASTRangeForStmt*)` and `generate(ASTSeqForStmt*)`). A nested range `for` over `i` breaks the binder half of the rule in the same way.

The fix was to define a write by its effect, not its syntax. `collectWrites` treats an assignment, a nested `for` binder, a whole borrow, and a destroy all as writes. The program is now the test `opt-binder` (case 3), alongside the nested `for (i …)` (case 2) and `bump(&i)` (case 1), and the unit test `D5-R7 a nested for rebinding the binder or the formal is a write`.

**Three more, found by adversarial review.** Before submitting, I had the analysis reviewed with one goal: find a valid program on which the default build and `-do` disagree. The review found three. All are fixed, and each is now a test:

1. **A variable declared in the loop body.** A `case` arm binder `v` is a new variable on every iteration, but T2 planned to read its handle before the loop, where it does not exist yet. The default build either failed to compile or, when an outer `v` had the same name, read the outer one and printed `100 200 300` instead of `5 6 7`. Fix: a declaration in the body is a write (`opt-declared`).
2. **A binder that reuses a name hides a later write.** After `case … { Full(s) -> … }` in the body, the symbol table resolves later uses of `s` to the arm's binder, while code generation, which looks variables up by name, still writes the real `s`. So `s = shrink(s)` was invisible, and the check on `s[i]` was removed. Fix: writes are matched by name, which can only make the analysis more cautious (`opt-shadow`). The scoping issue itself predates D5, and I left it alone: D5 no longer depends on it either way.
3. **Reading through an unassigned borrow.** Hoisting `*p` reads through `p`. If `p` is a borrow variable not yet assigned, and the loop runs zero times or never reaches the access, the unoptimized program never touches it, but the hoisted read crashed. Fix: `*p` is hoisted only when the bound is `#*p`, which has already read through `p` (`opt-unassigned`).

All three were T2 or write-set bugs, not flaws in the invariant. They came from forms of the language the first tests did not use: `case` arms inside loops, and borrow variables that start unassigned.

**A smaller one, found by measuring.** `--count-checks` printed nothing when every check had been removed, though it should have printed `0`. `SOPCheckCounter` returned early when no function called `_top_bounds_error`, so it never registered the report. The `.checks` files for `opt-sum` and `opt-nested`, whose expected default count is `0`, now catch it.

## 6. How the tests would catch a wrong implementation

Eight legality conditions can be switched off for testing (`TOPC_UNSAFE_DISABLE`, the same mechanism the D3/D4 adequacy harness uses). With one off, the optimizer is deliberately unsound. `bin/run-d5-mutants.sh` builds every opttest that way, in the default build under the sanitizer, and lists the tests that notice: wrong output, wrong exit status, a sanitizer report, or a valid program that no longer compiles.

| Plausible wrong implementation | Caught by | How it shows |
| --- | --- | --- |
| accepts any lower bound | `opt-step` (1, 3) | `s[-1]` reads the length word and prints it instead of failing |
| accepts any step | `opt-step` (−1) | `for (i : 9 .. #s by k)` runs downward and reads past the end |
| accepts any index, not just the binder | `opt-pairs` (3) | the last `(*q)[i + 1]` reads past the end instead of failing |
| accepts any bound | `opt-bounds` (1, 2) | `#s + 1` and `#t` read past the end of `s` |
| ignores nested `for` binders | `opt-binder` (2, 3) | the section 5 program reads past the end of a row |
| ignores whole borrows | `opt-binder` (1) | `bump(&i)` moves `i` to 5, then `s[5]` reads past the end |
| ignores assignments (T1 and T2) | `opt-rebind` (1, 2) | after `s = shrink(s)`, a hoisted handle reads freed memory |
| ignores declarations in the body | `opt-declared` | `fresh` no longer compiles: T2 reads `v` before it exists |
| *(not switchable)* the pass folds unmarked branches | `BoundsCheckElimTest`, driver `d5.ir.bce` | `opt-pairs`'s kept check disappears |
| *(not switchable)* T2 reads through a handle early | `opt-zero`, `opt-unassigned` | a loop that never reaches the access dereferences 0 |

All eight switchable conditions are caught, each by the fixture written for it. "Not inside a lambda" has no switch, and needs none. A lambda captures only Copy, borrow-free values (D3-R28), so it can never name the loop's sequence, and the bound rule already keeps every access inside one. That condition is defense in depth.

## 7. Evaluation: three builds and two ablations

`bench/run.py` times seven kernels with sequences of 4,096 elements and 20,000 repetitions each, on an Apple M4 with LLVM 22.1.8. Each build runs once to warm up and to check that it prints what the unoptimized build prints. Then the five builds take turns, five rounds, and the table gives the median. Machine code comes from `llc -O2` in every build, which runs no IR optimization pipeline, only code generation, so the builds differ only in what `topc` did. `std` is LLVM's standard `O2`; `t1` and `t2` are the default build with only one transformation. The full table, with the spread of each set of runs, is in `bench/results.md`.

| Kernel | `none` (ms) | `std` (ms) | `t1` (ms) | `t2` (ms) | default (ms) | Default vs `std` | Checks executed, `std` → default | Vector instructions, `std` → default |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `work` (large, called twice) | 775.0 | 248.3 | 85.0 | 250.6 | 85.2 | 2.92× | 655,360,000 → 0 | 0 → 36 |
| `axpy` (two sequences) | 168.2 | 33.9 | 12.0 | 11.8 | 11.8 | 2.88× | 163,840,002 → 80,002 | 0 → 10 |
| `sum` | 238.0 | 33.8 | 12.5 | 33.9 | 12.3 | 2.75× | 81,920,000 → 0 | 0 → 8 |
| `scale` (in place) | 163.5 | 33.6 | 15.2 | 33.1 | 15.1 | 2.23× | 81,920,002 → 2 | 0 → 0 |
| `rows` (nested) | 976.3 | 62.8 | 41.2 | 62.3 | 41.1 | 1.53× | 82,040,000 → 0 | 24 → 32 |
| `stride` (`by 2`) | 78.7 | 18.0 | 12.8 | 17.8 | 12.8 | 1.41× | 40,964,096 → 0 | 0 → 8 |
| `stencil` (near miss) | 312.5 | 22.5 | 22.1 | 22.0 | 22.1 | 1.02× | 0 → 0 | 12 → 12 |

**What improved, and why.** In six kernels the default build is 1.4× to 2.9× faster than LLVM's own `O2`, because the index checks LLVM kept are gone. Without those early exits, LLVM vectorizes four of the loops it previously could not (`work`, `axpy`, `sum`, `stride`) and vectorizes more of `rows`. `scale` gets faster without vectorizing: LLVM's cost model declines to vectorize its 64-bit multiply on arm64, so the gain comes from the removed checks alone. In `axpy`, T1 keeps the second sequence's check (D5-R16), but after inlining LLVM sees that both slices have length `n`. It then runs a few checks per call (4 per call, plus 2 in `main`, gives 80,002) instead of one per element.

**What did not improve, and why.**

- **`stencil` is the near miss.** `(*q)[i + 1]` is not the binder, so T1 leaves the check alone, as designed. LLVM removes it by itself anyway: after inlining, the bound `#*q - 1` and the index `i + 1` are both visible to it. The four optimized builds run within 0.5 ms of each other.
- **T2 speeds up only `axpy` on its own, and only indirectly.** In `axpy`, T2 alone is as fast as T1 alone: reusing the bound as the length lets LLVM delete the proven checks itself. In `work`, the kernel meant to show T2, T1 removes the checks, which shrinks `work` enough that LLVM inlines it. Once inlined, the handle is a local value, and T2 has nothing left to do. T2 alone does move the handle loads out of every loop header (driver test `d5.ir.hoist`), but the checks that remain still block vectorization, so the time does not change. T1 carries most of the speedups. Elsewhere T2's benefit is structural, fewer loads in loop headers, rather than measured in time.

## 8. TOP and SOP programs still compile and run as before

The language did not change, so the evidence is that every existing test passes in every build. `bin/run-d5-modes.sh` runs the whole system suite and the Deliverable 4 memory tests three times: unoptimized (`-do`), standard (`--no-sop-opt`), and the default.

| Suite | `-do` | `--no-sop-opt` | default |
| --- | ---: | ---: | ---: |
| System tests (TOP, SOP, D5 opttests, driver), all under AddressSanitizer | 418 / 418 | 418 / 418 | 418 / 418 |
| Deliverable 4 memory tests (leaks, double frees, use after free) | 9 / 9 | 9 / 9 | 9 / 9 |
| Unit tests (`ctest`, 870 existing + 23 new) | 893 / 893 | | |

The D5 tests are 18 opttest programs with 33 expected runs, each run in all three builds, 9 `.checks` files of expected check counts, 5 driver tests, and 23 unit tests. In the `--no-sop-opt` and default builds, the memory tests are a weaker leak check than in `-do`: `O2` deletes an allocation that nothing uses, so a leaked sequence can disappear before the sanitizer sees it. The leak evidence comes from the `-do` run.

The opttests also run each program in all three builds within one suite run, and compare stdout and exit status against the same expected file, with no sanitizer report allowed, so "same output, same failure, same message" is checked directly (D5-R3).

One existing expected file changed on purpose: `test/system/iotests/fib.top.ll`, a snapshot of optimized IR. The new `O2` pipeline produces different, shorter IR for the same program, and the optimizer now records the target's data layout. The driver test that compares it now skips header lines (`; ModuleID`, `source_filename`, `target …`) by content rather than by position, because those lines name the host machine. No program's behavior changed.
