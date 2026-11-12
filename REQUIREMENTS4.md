| Deliverable 4                | CS 4620                     |
| ---------------------------- | --------------------------- |
| Code Generation & Runtime    | Course Project · pillar (a) |


# SOP Run-Time Requirements

These are the run-time requirements for SOP's new constructs: what the generated code does when the program runs. Every construct has up to four sections: the value it produces and the order it evaluates its parts in, the inputs on which it fails and what the program does then, what it allocates and who releases it, and what it leaves out. A section a construct does not need is left out. Each requirement is one testable rule, followed by the tests that prove it.

This document builds on REQUIREMENTS3: every program it accepts is now also compiled and run. Running programs exposed three things in the semantic analyses, fixed as the deliverable allows ("only fixes that running programs expose"):

- **The lambda release.** A lambda now records which owned parameters it must release (D3-R27 said it does, but nothing recorded it for code generation).
- **The PDF's generic `sEq`.** It is now accepted. Its `(*p)[i] == (*q)[i]` is judged at each call, like `*p == *q`: the elements behind `p` must be Copy, so a call on owned elements is still rejected (`iotests/seq-equal-owned-error.top`).
- **Compile time.** The function-effect summary no longer doubles a list at every `if`, which made a function with 20 conditionals take minutes to compile (`selftests/many-ifs.top`).

Nothing else changes what the semantics accepts or rejects.


| Construct                                         | Value & order | Failure | Memory  | Non-goals |
| ------------------------------------------------- | ------------- | ------- | ------- | --------- |
| [Sequence literal](#sequence-literal)             | R1            | —       | R2      | —         |
| [Length](#length)                                 | R3            | —       | R4      | —         |
| [Index](#index)                                   | R5, R7        | R6      | R8      | —         |
| [Slice](#slice)                                   | R9, R11       | R10     | R12     | —         |
| [Numeric-range `for`](#numeric-range-for)         | R13, R15–R17  | R14     | —       | —         |
| [Sequence `for`](#sequence-for)                   | R18           | —       | R19     | —         |
| [Lambda](#lambda)                                 | R20, R21      | —       | R22–R23 | —         |
| [Across constructs](#across-constructs)           | R26           | —       | R24–R25 | R27       |

[Conventions](#conventions) · [Memory-safety matrix](#memory-safety-matrix) · [Traceability matrix](#traceability-matrix) · [Considered and rejected](#considered-and-rejected)


---



# Conventions

These define terms used below. They are not requirements.

**Runs.** A program is built with `bin/build.sh prog.top` and run as `./prog ARGS`. Each `output v;` prints one line `Program output: v`, and the value `main` returns prints last. The arguments of `main` are integers read from the command line. A run is **clean** when it prints no AddressSanitizer or LeakSanitizer report: the program is built with `bin/build.sh --san prog.top` and run with `ASAN_OPTIONS=detect_leaks=1`. Every run below is clean unless it says otherwise.

**Failure.** An operation **fails** when the program stops at it: it prints `[error] Error: Execution error, code: -1`, exits with status 255, and prints nothing else. Output printed before the failing operation stays printed. Nothing runs after it. The wording of that line is not a requirement (D4-R27). TOP's own run-time errors, such as division by zero, keep their own messages (D4-R26).

**Examples.** Code is a statement inside `main`, which declares every name the example assigns with `var`, unless the row shows a whole program. In a row that says *prints*, the list is every `Program output:` value in order, and the last one is the value `main` returns. Functions named in an example come from this prelude, and a test includes only the ones its example calls:

| Function  | Definition                                                                        |
| --------- | --------------------------------------------------------------------------------- |
| `f`       | `f(n) { output n; return n; }`                                                    |
| `k`       | `k() { output 7; return [1, 2, 3]; }`                                             |
| `mk`      | `mk() { return [4, 5, 6]; }`                                                      |
| `mk0`     | `mk0() { return []; }`                                                            |
| `rd`      | `rd(p) { return **p; }`                                                           |
| `get`     | `get(p) { return *p; }`                                                           |
| `set`     | `set(p, v) { *p = v; return 0; }`                                                 |
| `rowlen`  | `rowlen(r) { return #*r; }`                                                       |
| `cell`    | `cell(r, j) { return (*r)[j]; }`                                                  |
| `rowsum`  | `rowsum(r) { var e, a; a = 0; for (e : r) { a = a + e; } return a; }`             |
| `apply`   | `apply(f, v) { return f(v); }`                                                    |
| `add`     | `add(a, b) { return a + b; }`                                                     |
| `fold`    | `fold(s, acc, f) { var e; for (e : s) { acc = f(acc, e); } return acc; }`         |
| `make`    | `make(x) { return (y) => x + y; }`                                                |
| `compose` | `compose(f, g) { return (x) => f(g(x)); }`                                        |
| `sEq`     | `sEq(p, q) { var eq, i; eq = #*p == #*q; if (eq) { for (i : 0 .. #*p) { if (eq) { eq = (*p)[i] == (*q)[i]; } } } return eq; }` |

**Layout.** A sequence value is one `i64` like every TOP value: the address of one heap block of 1 + n eight-byte words, allocated with `calloc(n + 1, 8)`. Word 0 holds the length n. Word k holds element k − 1. An owned element (a row, an `alloc` box) is stored as its own address; a nested row is a separate block with its own length word.

```text
s = [10, 20, 30]

  s ──► ┌────┬────┬────┬────┐
        │ 3  │ 10 │ 20 │ 30 │      word 0 = length, words 1..n = elements 0..n-1
        └────┴────┴────┴────┘

t = [[1, 2], [3]]

  t ──► ┌───┬───┬───┐
        │ 2 │ ● │ ● │              word 0 = number of rows, then one address per row
        └───┴─│─┴─│─┘
              │   └──► ┌───┬───┐
              │        │ 1 │ 3 │    row 1: length 1, element 3
              │        └───┴───┘
              └──► ┌───┬───┬───┐
                   │ 2 │ 1 │ 2 │    row 0: length 2, elements 1 and 2
                   └───┴───┴───┘
```

**Binders.** This deliverable keeps D3-R16: over owned elements the binder of a sequence `for` is a borrow of the element, not the element. The binder therefore holds the address of the element's slot, and a borrowed binder is passed on as `rowsum(r)` and `rd(e)`, not as `rowsum(&r)` or `rd(&e)`.

**Tests.** Every requirement ends with a **Tests** line and a table.

- Test files are named relative to `test/`. The kinds are: self-checking programs `system/selftests/sop-*.top` (they compute, test with `if (x != expected) error N;`, and return 0); run-time error tests `system/iotests/sopindex`, `sopslice`, `sopslicehi`, `sopstep` (one `.top`, and one `<prog>-<arg>.expected` per argument); memory tests `system/memtests/mem-*.top` (run by `bin/run-sop-memory-tests.sh`); and IR unit tests in `unit/codegen/SOPCodegenTest.cpp` (Catch2, tagged `[D4]`, each name starts with the requirement id, run with `"[D4]"` or `-c "<name>"`).
- A ✓ row is a program that runs and gives the result shown. A ✗ row is a program that compiles, and then fails at run time. A row with an empty **Case** continues the row above it.
- A self-checking program records order in a counter (`c = c * 10 + v`) where this document prints, so that the order is checked without reading output. The rows below show the printing form.
- The traceability matrix names a test by its file stem (`sop-index`, `sopindex`, `mem-moved`) and the IR tests as `IR`.
- Every requirement traces to at least one test, and every test names the requirements it covers in its first line.


---



# Sequence literal

## Value and order

**D4-R1.** `[e1, …, en]` evaluates `e1`, …, `en` once each, from left to right, and yields a new sequence of length n whose element k is the value of `e(k+1)`. It is laid out as in Conventions: one block of n + 1 words, word 0 holding n. `[]` yields a sequence of length 0, a block of one word. A literal never fails.

**Tests** — `system/selftests/sop-literal-length.top`, `sop-order.top`, `sop-nested.top` · IR `D4-R1 a sequence literal allocates length+1 words and stores the length first`, `D4-R1 the empty sequence has length 0 and one word`

|     | Case                              | Input                                                                              | Result                          |
| --- | --------------------------------- | ---------------------------------------------------------------------------------- | ------------------------------- |
| ✓   | elements are stored in order      | `main() { var s; s = [10, 20, 30]; output #s; output s[0]; output s[2]; return s[1]; }` | prints `3 10 30 20`        |
| ✓   | elements evaluate left to right   | `main() { var s; s = [f(1), f(2), f(3)]; return 0; }`                              | prints `1 2 3 0`                |
| ✓   | the same, in the other order      | `s = [f(3), f(1)];`                                                                | prints `3 1`                    |
| ✓   | a nested literal is one element   | `t = [[1, 2], [3]]; return #t;`                                                    | returns `2`                     |
| ✓   | the empty literal has length 0    | `s = mk0(); return #s;`                                                            | returns `0`                     |
| ✓   | an empty row inside a literal     | `t = [[], [1]]; return rowlen(&t[0]);`                                             | returns `0`                     |

## Memory

**D4-R2.** A literal allocates its block. Its owner releases it: the named variable that holds it, or the read that consumes it when it is never named (D4-R4, D4-R8, D4-R12). An owned element placed in a literal (a nested row, an `alloc` box) moves into the block and is stored as its address. Releasing the sequence releases each such element once, and then the block (D4-R24); nothing else releases the element.

**Tests** — `system/selftests/sop-literal-length.top`, `sop-nested.top` · `system/memtests/mem-owning-elements.top`, `mem-nested.top`

|     | Case                                    | Input                                                                    | Result                          |
| --- | --------------------------------------- | ------------------------------------------------------------------------ | ------------------------------- |
| ✓   | a literal of owned boxes                | `o = [alloc 1, alloc 2, alloc 3]; n = rd(&o[0]) + rd(&o[2]);`            | `n` is `4`; clean               |
| ✓   | a literal of one box, never named       | `n = #[alloc 5];`                                                        | `n` is `1`; clean               |
| ✓   | a literal of rows                       | `m = [[1, 2], [3, 4], []]; return #m;`                                   | returns `3`; clean              |
| ✓   | rows of boxes                           | `o = [[alloc 1, alloc 2], [alloc 3]]; return #o;`                        | returns `2`; clean              |


---



# Length

## Value and order

**D4-R3.** `#e` evaluates `e` once and yields word 0 of its block: the number of elements of `e`. It never fails. It does not change `e`. The length of a nested sequence is its number of rows, not its number of cells.

**Tests** — `system/selftests/sop-literal-length.top`, `sop-nested.top`, `sop-seq-equal.top` · IR `D4-R3 the length is a load from the start of the sequence block`

|     | Case                              | Input                                                | Result                     |
| --- | --------------------------------- | ---------------------------------------------------- | -------------------------- |
| ✓   | a named sequence                  | `s = [10, 20, 30]; return #s;`                       | returns `3`                |
| ✓   | the empty sequence                | `s = mk0(); return #s;`                              | returns `0`                |
| ✓   | a sequence of one                 | `return #[7];`                                       | returns `1`                |
| ✓   | a longer literal                  | `return #[1, 2, 3, 4, 5];`                           | returns `5`                |
| ✓   | rows count once                   | `w = [[1, 2], [3]]; return #w;`                      | returns `2`                |
| ✓   | the length of a row, through a borrow | `t = [[1, 2], [3]]; output #t; output rowlen(&t[0]); return 0;` | prints `2 2 0`   |
| ✓   | an empty slice                    | `s = [1, 2, 3, 4, 5]; d = s[2:2]; return #d;`        | returns `0`                |

## Memory

**D4-R4.** When the operand of `#` is never bound to a name (a literal, a call result, a slice), generated code releases it right after the length is read. A named operand is not released by `#`: it is still owned, and its owner releases it (D4-R24). D3-R12 plans no destroy statement for an unnamed operand, so this release is made by code generation.

**Tests** — `system/selftests/sop-literal-length.top` · `system/memtests/mem-unnamed.top` · IR `D4-R24 D4-R4 an unnamed sequence is released right after the read`

|     | Case                                   | Input                                                                        | Result                     |
| --- | -------------------------------------- | ---------------------------------------------------------------------------- | -------------------------- |
| ✓   | a call result                          | `return #mk();`                                                              | returns `3`; clean         |
| ✓   | a literal                              | `return #[1, 2, 3];`                                                         | returns `3`; clean         |
| ✓   | a slice                                | `s = [1, 2, 3]; return #(s[1:3]);`                                           | returns `2`; clean         |
| ✓   | all three in one expression            | `s = [1, 2, 3]; return #mk() + #(s[1:3]) + [7, 8, 9][0];`                    | returns `12`; clean        |
| ✓   | a named sequence is read twice         | `s = [1, 2, 3]; n = #s; m = #s;`                                             | both `3`; `s` released once at exit |


---



# Index

## Value and order

**D4-R5.** `e[i]` evaluates `e` once, then `i` once, and yields element `i` of `e`, counting from 0, when `0 <= i < #e` (D4-R6). It does not change `e`. The base may be any expression of sequence type, named or not.

**Tests** — `system/selftests/sop-index.top`, `sop-order.top`, `sop-seq-equal.top` · `system/iotests/sopindex.top`

|     | Case                                   | Input                                                                                             | Result                       |
| --- | -------------------------------------- | ------------------------------------------------------------------------------------------------- | ---------------------------- |
| ✓   | first, last, and the length            | `main() { var s; s = [10, 20, 30]; output #s; output s[0]; output s[2]; return s[1]; }`           | prints `3 10 30 20`          |
| ✓   | the index is any int expression        | `s = [10, 20, 30]; i = 1; x = s[i - 1] + s[i + 1] + s[#s - 1];`                                   | `x` is `70`                  |
| ✓   | an index that is itself an index       | `s = [7, 20, 30]; x = s[s[0] - 7];`                                                               | `x` is `7`                   |
| ✓   | an unnamed base                        | `x = mk()[0]; y = [7, 8, 9][1];`                                                                  | `x` is `4`, `y` is `8`       |
| ✓   | the base is evaluated before the index | `main() { var x; x = k()[f(0)]; return x; }`                                                      | prints `7 0 1`               |
| ✓   | a valid index read from the command line | `main(i) { var s; s = [10, 20, 30]; output s[0]; output s[i]; output s[2]; return 0; }`, run with `1` | prints `10 20 30 0`      |

## Failure

**D4-R6.** `e[i]` fails unless `0 <= i < #e`. Both a negative `i` and an `i` of at least `#e` fail, and every index of an empty sequence fails. `e` and `i` are evaluated first, so output they print appears before the failure, and the run prints nothing after it. The compiler cannot make this check, since `i` may be read from the command line (D3-R33).

**Tests** — `system/iotests/sopindex.top` (arguments `3`, `-1`, `5`), `sopfail.top` (arguments `1`: constant `s[5]`, `2`: empty sequence) · IR `D4-R6 indexing is guarded by one unsigned bounds check that fails with error -1`

|     | Case                             | Input                                                                                                  | Result                       |
| --- | -------------------------------- | ------------------------------------------------------------------------------------------------------ | ---------------------------- |
| ✗   | one past the end                 | the `main(i)` above, run with `3`                                                                      | prints `10`, then fails      |
| ✗   | far past the end                 | the same, run with `5`                                                                                 | prints `10`, then fails      |
| ✗   | negative                         | the same, run with `-1`                                                                                | prints `10`, then fails      |
| ✗   | a constant index past the end    | `s = [1, 2, 3]; x = s[5]; return x;`                                                                   | fails                        |
| ✗   | any index of an empty sequence   | `s = mk0(); x = s[0] + 1; return x;`                                                                   | fails                        |
| ✓   | the last valid index             | `s = [10, 20, 30]; return s[2];`                                                                       | returns `30`                 |

**D4-R7.** `&e[i]` evaluates `e` and `i` as `e[i]` does and, after the check of D4-R6, passes the address of element slot `i` to the callee. The element is neither copied nor moved. A callee that reads `*p` sees the element. A callee that writes `*p = v` changes the element in place, and a later read of `e[i]` sees `v`. When the element is a row, `&e[i]` borrows the row, and the callee reads it with `#*p` and `(*p)[j]`. `&e[i]` fails exactly when `e[i]` does.

**Tests** — `system/selftests/sop-index.top`, `sop-slice.top`, `sop-nested.top` · `system/memtests/mem-owning-elements.top` · `system/iotests/sopfail.top` (argument `3`: `&s[3]`)

|     | Case                                    | Input                                                                                    | Result                          |
| --- | --------------------------------------- | ---------------------------------------------------------------------------------------- | ------------------------------- |
| ✓   | a callee reads the slot                 | `s = [10, 20, 30]; x = get(&s[1]);`                                                      | `x` is `20`                     |
| ✓   | a callee writes the slot                | `s = [1, 2, 3]; z = set(&s[1], 99); x = s[0] + s[1] + s[2];`                             | `x` is `103`                    |
| ✓   | the other elements keep their values    | `s = [10, 20, 30]; z = set(&s[1], 99);`                                                  | `s[0]` is `10`, `s[2]` is `30`  |
| ✓   | a row is borrowed, not copied           | `t = [[1, 2], [3]]; output #t; output rowlen(&t[0]); output cell(&t[1], 0); return 0;`   | prints `2 2 3 0`                |
| ✓   | a box is read in place                  | `o = [alloc 1, alloc 2]; x = rd(&o[1]);`                                                 | `x` is `2`; clean               |
| ✗   | a slot past the end                     | `s = [1, 2, 3]; z = set(&s[3], 9);`                                                      | fails                           |

## Memory

**D4-R8.** When the base of `e[i]` is never bound to a name (a literal, a call result, a slice), generated code releases it right after the element is read. The element was read before the release, so the value is not affected. A named base is not released by the read.

**Tests** — `system/selftests/sop-index.top`, `sop-extra.top` · `system/memtests/mem-unnamed.top`

|     | Case                                   | Input                                                | Result                |
| --- | -------------------------------------- | ---------------------------------------------------- | --------------------- |
| ✓   | a call result                          | `x = mk()[2];`                                       | `x` is `6`; clean     |
| ✓   | a literal                              | `x = [7, 8, 9][1];`                                  | `x` is `8`; clean     |
| ✓   | two unnamed bases, each released       | `x = mk()[1] + mk()[1];`                             | `x` is `10`; clean    |
| ✓   | a one-element literal                  | `x = [1][0];`                                        | `x` is `1`; clean     |


---



# Slice

## Value and order

**D4-R9.** `e[lo:hi]` evaluates `e`, then `lo`, then `hi`, once each. An omitted `lo` is `0` and is not evaluated; an omitted `hi` is `#e` and is not evaluated. `e[:]` is the whole sequence.

**Tests** — `system/selftests/sop-slice.top`, `sop-order.top`, `sop-extra.top`, `sop-seq-equal.top` · `system/iotests/sopslice.top`, `sopslicehi.top`

|     | Case                                    | Input                                                                                              | Result                                     |
| --- | --------------------------------------- | -------------------------------------------------------------------------------------------------- | ------------------------------------------ |
| ✓   | both bounds written                     | `s = [1, 2, 3, 4, 5]; a = s[1:3];`                                                                 | `#a` is `2`, `a[0]` is `2`, `a[1]` is `3`  |
| ✓   | `lo` omitted                            | `b = s[:2];`                                                                                       | `#b` is `2`, `b[0]` is `1`                 |
| ✓   | `hi` omitted                            | `c = s[3:];`                                                                                       | `#c` is `2`, `c[0]` is `4`                 |
| ✓   | both omitted                            | `d = s[:];`                                                                                        | `#d` is `5`                                |
| ✓   | the bounds are evaluated, in order      | `s = [1, 2, 3, 4, 5]; t = s[f(1):f(3)];`                                                           | prints `1 3`; `#t` is `2`                  |
| ✓   | base, then `lo`, then `hi`              | `t = k()[f(1):f(3)];`                                                                              | prints `7 1 3`                             |
| ✓   | an omitted bound is not evaluated       | `u = s[:f(2)];`                                                                                    | prints `2`; `#u` is `2`                    |

## Failure

**D4-R10.** `e[lo:hi]` succeeds when `0 <= lo <= hi <= #e`. In every other case it fails, as in D4-R6: a negative `lo`, a `lo` above `hi`, and a `hi` above `#e`. `lo = hi` is valid and gives an empty slice, and so are `lo = hi = 0` and `lo = hi = #e`. The bounds are evaluated first, so output they print appears before the failure.

**Tests** — `system/iotests/sopslice.top` (arguments `0`, `2`, `3`, `-1`), `sopslicehi.top` (arguments `0`, `3`, `4`) · IR `D4-R10 a slice checks 0 <= lo <= hi <= #e and copies with memcpy`

The two programs are `main(lo) { var s, u; s = [1, 2, 3]; output 1; u = s[lo:2]; output #u; return 0; }` and `main(hi) { var s, u; s = [1, 2, 3]; output 1; u = s[1:hi]; output #u; return 0; }`.

|     | Case                              | Input                                            | Result                    |
| --- | --------------------------------- | ------------------------------------------------ | ------------------------- |
| ✓   | the whole range                   | `s[lo:2]`, `lo = 0`                              | prints `1 2 0`            |
| ✓   | `lo = hi`: an empty slice         | `s[lo:2]`, `lo = 2`                              | prints `1 0 0`            |
| ✓   | `hi` at the end                   | `s[1:hi]`, `hi = 3`                              | prints `1 2 0`            |
| ✓   | both bounds at the end            | `s = [1, 2, 3, 4, 5]; h = s[5:5];`               | `#h` is `0`               |
| ✓   | both bounds at the start          | `k0 = s[0:0];`                                   | `#k0` is `0`              |
| ✗   | `lo` above `hi`                   | `s[lo:2]`, `lo = 3`                              | prints `1`, then fails    |
| ✗   | `lo` negative                     | `s[lo:2]`, `lo = -1`                             | prints `1`, then fails    |
| ✗   | `hi` below `lo`                   | `s[1:hi]`, `hi = 0`                              | prints `1`, then fails    |
| ✗   | `hi` above the length             | `s[1:hi]`, `hi = 4`                              | prints `1`, then fails    |

**D4-R11.** `e[lo:hi]` yields a new sequence of `hi − lo` elements: a copy of `e[lo]`, …, `e[hi − 1]`. It shares no storage with `e`. A write through `&e[i]` is not seen in the slice, and a write through `&u[i]` to the slice `u` is not seen in `e`. A slice costs time proportional to `hi − lo` and one block of `hi − lo + 1` words; an empty slice is a block of one word. `e` is not changed. A slice is defined only for elements that are Copy (D3-R10).

**Tests** — `system/selftests/sop-slice.top`, `sop-seq-equal.top` · `system/memtests/mem-slice-copy.top`

|     | Case                                    | Input                                                                                          | Result                            |
| --- | --------------------------------------- | ---------------------------------------------------------------------------------------------- | --------------------------------- |
| ✓   | a span of the middle                    | `s = [1, 2, 3, 4, 5]; a = s[1:3];`                                                             | `a` is `[2, 3]`, 3 words          |
| ✓   | the last element                        | `m = s[4:5];`                                                                                  | `#m` is `1`, `m[0]` is `5`        |
| ✓   | an empty slice is still a sequence      | `d = s[2:2]; return #d;`                                                                       | returns `0`; clean                |
| ✓   | the slice does not see a later write    | `main() { var s, u, z; s = [1, 2, 3]; u = s[0:2]; z = set(&s[0], 99); output s[0]; output u[0]; return 0; }` | prints `99 1 0`   |
| ✓   | the source does not see a write to the slice | `s = [1, 2, 3, 4, 5]; f2 = s[:]; z = set(&f2[3], 77);`                                    | `s[3]` is `4`, `f2[3]` is `77`    |
| ✓   | a whole copy compares equal             | `s = [1, 2, 3]; u = s[:]; eq = sEq(&s, &u);`                                                   | `eq` is `1`                       |

## Memory

**D4-R12.** When the base of `e[lo:hi]` is never bound to a name, generated code releases it right after the copy is made, not before. A slice result that is itself never named is released by the read that consumes it (D4-R4, D4-R8). A slice result bound to a name is a new sequence with its own owner and its own release (D4-R24); it is not released with its base.

**Tests** — `system/selftests/sop-slice.top` · `system/memtests/mem-unnamed.top`

|     | Case                                     | Input                                                 | Result              |
| --- | ---------------------------------------- | ----------------------------------------------------- | ------------------- |
| ✓   | a literal base                           | `x = [1, 2, 3][0:2]; return #x;`                      | returns `2`; clean  |
| ✓   | a call-result base, read at once         | `x = mk4()[1:3][1];` with `mk4() { return [4, 5, 6, 7]; }` | `x` is `6`; clean |
| ✓   | the result is unnamed too                | `n = #mk4()[:3];`                                     | `n` is `3`; clean   |
| ✓   | an empty unnamed result                  | `n = #mk4()[4:];`                                     | `n` is `0`; clean   |
| ✓   | a named base is not released by the copy | `s = [1, 2, 3, 4, 5]; n = #(s[1:3]) + #s;`            | `n` is `7`; clean   |


---



# Numeric-range `for`

## Value and order

**D4-R13.** In `for (i : lo .. hi by step)`, `lo`, `hi`, and `step` (if written; otherwise it is `1` and is not evaluated) are each evaluated once, in that order, before the first iteration. Assignments the body makes to the variables they read have no effect on the loop.

**Tests** — `system/selftests/sop-range.top`, `sop-order.top`

|     | Case                                    | Input                                                                                     | Result                           |
| --- | --------------------------------------- | ----------------------------------------------------------------------------------------- | -------------------------------- |
| ✓   | `lo`, then `hi`, then `step`            | `for (i : f(0) .. f(2) by f(1)) { output 50; }`                                           | prints `0 2 1 50 50`             |
| ✓   | the bound is read once                  | `n = 3; c = 0; for (i : 0 .. n) { n = n + 1; c = c + 1; }`                                | `c` is `3`, `n` is `6`           |
| ✓   | the end is read once                    | `hi = 5; c = 0; for (i : 0 .. hi) { hi = 0; c = c + 1; }`                                 | `c` is `5`                       |
| ✓   | the start is read once                  | `lo = 0; c = 0; for (i : lo .. 4) { lo = 100; c = c + 1; }`                               | `c` is `4`                       |
| ✓   | the step is read once                   | `st = 2; c = 0; for (i : 0 .. 10 by st) { st = 100; c = c + 1; }`                         | `c` is `5`                       |

## Failure

**D4-R14.** A written step of `0` fails, as in D4-R6. The step is checked after `lo`, `hi`, and `step` are evaluated and before the first iteration, so it fails even when the range is empty. A step that is not written is `1` and is never checked. A step read from the command line is checked when the program runs.

**Tests** — `system/iotests/sopstep.top` (arguments `0`, `1`, `2`, `-1`), `sopfail.top` (argument `4`: `3 .. 3 by 0`) · IR ``D4-R14 D4-R15 D4-R17 a range loop picks its direction with select and stops on overflow, and `by` adds a zero-step check``

The program is `main(k) { var i, n; n = 0; output 1; for (i : 0 .. 4 by k) { n = n + 1; } output n; return 0; }`.

|     | Case                              | Input                                              | Result                    |
| --- | --------------------------------- | -------------------------------------------------- | ------------------------- |
| ✓   | step 1                            | `k = 1`                                            | prints `1 4 0`            |
| ✓   | step 2                            | `k = 2`                                            | prints `1 2 0`            |
| ✓   | a negative step against `0 .. 4`  | `k = -1`                                           | prints `1 0 0`            |
| ✗   | step 0                            | `k = 0`                                            | prints `1`, then fails    |
| ✗   | step 0 over an empty range        | `for (i : 3 .. 3 by 0) { n = n + 1; }`             | fails                     |

## Value and order (direction, binder, overflow)

**D4-R15.** With a positive step the loop runs while the counter is below `hi`; with a negative step it runs while the counter is above `hi`. The counter starts at `lo` and moves by `step`. `hi` itself is never visited. When `lo` is already at or past `hi` in the direction of the step (`lo = hi`, or a direction that does not match the step), the body runs zero times; that is not an error.

**Tests** — `system/selftests/sop-range.top` · `system/iotests/sopstep.top` · IR ``D4-R14 D4-R15 D4-R17 a range loop picks its direction with select and stops on overflow, and `by` adds a zero-step check``

|     | Case                              | Input                                                                | Result                                |
| --- | --------------------------------- | -------------------------------------------------------------------- | ------------------------------------- |
| ✓   | the default step                  | `for (i : 0 .. 3) { output i; }`                                     | prints `0 1 2`                        |
| ✓   | a positive step                   | `for (i : 0 .. 10 by 3) { output i; }`                               | prints `0 3 6 9`                      |
| ✓   | a negative step                   | `for (i : 5 .. 0 by -2) { output i; }`                               | prints `5 3 1`                        |
| ✓   | a negative step to a negative end | `for (i : 6 .. 0 - 5 by -2) { c = c + 1; t = t + i; }`               | `c` is `6`, `t` is `6`                |
| ✓   | a range that starts below zero    | `for (i : 0 - 2 .. 2) { c = c + 1; t = t + i; }`                     | `c` is `4`, `t` is `-2`               |
| ✓   | a direction mismatch (up step, `lo` above `hi`) | `for (i : 5 .. 0) { output i; }`                       | prints nothing                        |
| ✓   | a direction mismatch (down step, `lo` below `hi`) | `for (i : 0 .. 5 by -1) { c = c + 1; }`              | `c` stays `0`                         |
| ✓   | an empty range                    | `for (i : 3 .. 3) { c = c + 1; }`                                    | `c` stays `0`                         |
| ✓   | a step larger than the span       | `for (i : 0 .. 1 by 5) { c = c + 1; }`                               | `c` is `1`                            |
| ✓   | the PDF run, all five loops       | `main() { var i; for (i : 0 .. 3) { output i; } output 100; for (i : 0 .. 10 by 3) { output i; } output 200; for (i : 5 .. 0 by -2) { output i; } output 300; for (i : 5 .. 0) { output i; } output 400; for (i : 3 .. 3) { output i; } return i; }` | prints `0 1 2 100 0 3 6 9 200 5 3 1 300 400 1` |

**D4-R16.** At the start of each iteration the binder is set to the loop's counter. Assignments the body makes to the binder change only the binder; they do not change the counter, so the next iteration's value is unaffected. After the loop the binder holds the last value the loop gave it, and is unchanged when the body ran zero times.

**Tests** — `system/selftests/sop-range.top`

|     | Case                                   | Input                                                                 | Result                          |
| --- | -------------------------------------- | --------------------------------------------------------------------- | ------------------------------- |
| ✓   | a body that assigns the binder         | `for (i : 0 .. 5) { i = i + 10; output i; }`                          | prints `10 11 12 13 14`         |
| ✓   | the same, counting down                | `c = 0; for (i : 4 .. 0 by -1) { i = 100; c = c + 1; }`               | `c` is `4`                      |
| ✓   | the binder after a loop that ran       | `i = 42; for (i : 0 .. 3) { }`                                        | `i` is `2`                      |
| ✓   | the binder after a stepped loop        | `for (i : 0 .. 10 by 3) { }`                                          | `i` is `9`                      |
| ✓   | the binder after a downward loop       | `for (i : 5 .. 0 by -2) { }`                                          | `i` is `1`                      |
| ✓   | the binder after an empty loop         | `i = 42; for (i : 7 .. 3) { }`                                        | `i` is `42`                     |
| ✓   | the binder after a one-point range     | `i = 42; for (i : 3 .. 3) { }`                                        | `i` is `42`                     |

**D4-R17.** A loop never wraps past the largest or smallest integer. When the next counter value would be out of range for a 64-bit integer, the loop stops; this is neither a failure nor an extra iteration.

**Tests** — `system/selftests/sop-range.top` · IR ``D4-R14 D4-R15 D4-R17 a range loop picks its direction with select and stops on overflow, and `by` adds a zero-step check``

With `mx = 9223372036854775807` and `mn = 0 - mx - 1`:

|     | Case                                        | Input                                                                 | Result                 |
| --- | ------------------------------------------- | --------------------------------------------------------------------- | ---------------------- |
| ✓   | the PDF run: next value would pass `mx`     | `for (i : 9223372036854775806 .. 9223372036854775807 by 2) { n = n + 1; }` | `n` is `1`        |
| ✓   | a large step from near the top              | `for (i : mx - 1 .. mx by 5) { n = n + 1; }`                          | `n` is `1`             |
| ✓   | up to the largest integer, step 1           | `for (i : mx - 2 .. mx) { n = n + 1; }`                               | `n` is `2`             |
| ✓   | a step as large as the largest integer      | `for (i : 0 .. mx by mx) { n = n + 1; }`                              | `n` is `1`             |
| ✓   | down past the smallest integer              | `for (i : mn + 1 .. mn by -2) { n = n + 1; }`                         | `n` is `1`             |
| ✓   | down to the smallest integer, step -1       | `for (i : mn + 2 .. mn by -1) { n = n + 1; }`                         | `n` is `2`             |
| ✓   | a step that overshoots in the middle        | `for (i : mx - 5 .. mx by 3) { n = n + 1; }`                          | `n` is `2`             |


---



# Sequence `for`

## Value and order

**D4-R18.** In `for (e : it)`, the iterated expression (a borrowed sequence, D3-R15) is evaluated once, and the length is read once, before the first iteration. The body then runs once for each element, in order from element 0 to element n − 1. An empty sequence runs the body zero times and leaves the binder as it was. The loop does not change the sequence.

**Tests** — `system/selftests/sop-seqfor.top`, `sop-nested.top`, `sop-lambda.top`, `sop-seq-equal.top` · IR `D4-R18 a sequence for loop has a head and body block and reads the length once`

|     | Case                                   | Input                                                                                                    | Result                          |
| --- | -------------------------------------- | -------------------------------------------------------------------------------------------------------- | ------------------------------- |
| ✓   | elements in order                      | `s = [1, 2, 3]; acc = 0; for (e : &s) { acc = acc * 10 + e; }`                                           | `acc` is `123`                  |
| ✓   | rows in order                          | `m = [[1, 2], [3, 4, 5], [6]]; tot = 0; for (r : &m) { tot = tot * 10 + rowsum(r); }`                    | `tot` is `426`                  |
| ✓   | every cell of nested rows              | `m = [[1, 2], [3, 4]]; acc = 0; for (r : &m) { for (e : r) { acc = acc + e; } } return acc;`             | returns `10`; clean             |
| ✓   | a borrowed formal as the operand       | `s = [1, 2, 3, 4]; output fold(&s, 0, (a, b) => a + b); output fold(&s, 1, (a, b) => a * b); return #s;` | prints `10 24 4`        |
| ✓   | an empty sequence runs no iteration    | `s = [1, 2, 3]; em = s[1:1]; acc = 7; e = 55; for (e : &em) { acc = acc + 1; }`                          | `acc` is `7`, `e` is `55`       |
| ✓   | the sequence is unchanged by the loop  | `s = [1, 2, 3]; for (e : &s) { acc = acc + e; }`                                                         | `#s` is `3`                     |
| ✓   | rows of different lengths              | `g = [[5, 5], [6]]; tot = 0; for (r : &g) { tot = tot + rowsum(r); }`                                    | `tot` is `16`                   |

## Memory

**D4-R19.** The binder follows D3-R16. When the elements are Copy, it holds a copy of the element, so assigning to it changes the binder and not the sequence. When the elements are owned, it is a borrow: it holds the address of the element's slot and is passed on to a call that reads it (`rd(e)`, `rowsum(r)`). Nothing frees the binder when an iteration or the loop ends, because it owns nothing. The sequence still owns every element and releases each one once (D4-R24).

**Tests** — `system/selftests/sop-seqfor.top`, `sop-nested.top` · `system/memtests/mem-owning-elements.top`

|     | Case                                          | Input                                                                                                        | Result                                  |
| --- | --------------------------------------------- | ------------------------------------------------------------------------------------------------------------ | --------------------------------------- |
| ✓   | a Copy binder is a copy                       | `s = [1, 2, 3]; acc = 0; for (e : &s) { e = e + 100; acc = acc + e; }`                                       | `acc` is `306`; `s` is still `[1, 2, 3]`|
| ✓   | an owned binder is a borrow of the box        | `o = [alloc 1, alloc 2, alloc 3]; acc = 0; for (b : &o) { acc = acc * 10 + rd(b); }`                         | `acc` is `123`; clean                   |
| ✓   | the sequence still owns its elements          | the loop above, then `n = #o + rd(&o[0]);`                                                                   | `n` is `4`; clean                       |
| ✓   | the PDF run, with the owned elements moved    | `main() { var s, t, e, acc; s = mk1(1); t = s; acc = 0; for (e : &t) { acc = acc + rd(e); } return acc + #t; }` with `mk1(n) { return [alloc n, alloc n + 1]; }` | prints `5`; clean |
| ✓   | rows are borrowed, cells are copied           | `m = [[1, 2], [3, 4]]; acc = 0; for (r : &m) { for (e : r) { acc = acc + e; } }`                             | `acc` is `10`; clean                    |
| ✓   | rows of boxes, borrowed twice                 | `o = [[alloc 1, alloc 2], [alloc 3]]; acc = 0; for (r : &o) { for (b : r) { acc = acc * 10 + rd(b); } }`     | `acc` is `123`; clean                   |


---



# Lambda

## Value and order

**D4-R20.** `(x1, …, xn) => e` evaluates to a function value. Evaluating it does not run its body. Each name of the enclosing function that the body uses is copied into the lambda at the moment the lambda expression is evaluated; assigning to that name later does not change what the lambda sees. Evaluating the same lambda expression again (in a loop, or on each call of the function that returns it) makes a new value with its own copies.

**Tests** — `system/selftests/sop-lambda.top` · `system/memtests/mem-closure.top` · IR `D4-R20 D4-R23 a capture-free lambda is a constant global record with no allocation`, `D4-R20 D4-R23 a capturing lambda builds its record with _top_closure_alloc`

|     | Case                                        | Input                                                                                           | Result                          |
| --- | ------------------------------------------- | ----------------------------------------------------------------------------------------------- | ------------------------------- |
| ✓   | a capture is a copy                         | `t = 1; g = (x) => x + t; t = 100; n = g(1);`                                                   | `n` is `2`                      |
| ✓   | the same, in a stored lambda                | `n = 5; h = (x) => x + n; n = 50; m = h(1);`                                                    | `m` is `6`                      |
| ✓   | a lambda stored in a sequence keeps its copy | `t = 1; g = (x) => x + t; t = 100; fs = [g, (z) => z * t]; a = fs[0](1); b = fs[1](2);` | `a` is `2`, `b` is `200`        |
| ✓   | a lambda made anew in each iteration        | `acc = 0; for (i : 0 .. 4) { f = (x) => x + i; acc = acc + f(10); }`                            | `acc` is `46`                   |
| ✓   | a lambda returned by a function copies its argument | `h = make(5); n = h(1); m = make(n)(0);`                                                | `n` is `6`, `m` is `6`          |
| ✓   | a capture-free lambda                       | `g = (x) => x * 2; n = g(4);`                                                                   | `n` is `8`                      |
| ✓   | curried lambdas capture each level          | `k2 = curry(1)(2); n = k2(3);` with `curry(p) { return (a) => (b) => a + b + p; }`              | `n` is `6`                      |

**D4-R21.** Calling a function value, `f(a1, …, an)`, runs the lambda or the named function that `f` denotes on the arguments and yields its result. Named functions and lambdas are interchangeable as values. They can be passed to a function that calls them (`apply`, `fold`), stored in a sequence, returned from a function, and called at once. A direct call to a named function by its name is unchanged.

**Tests** — `system/selftests/sop-lambda.top`, `sop-extra.top` · IR `D4-R21 a call through a value chooses between a named function and a closure at run time`

|     | Case                                    | Input                                                                                                                              | Result                      |
| --- | --------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------- | --------------------------- |
| ✓   | the PDF run                             | `main() { var g, h, fs; g = (x) => x * 2; h = adder(); output apply(g, 4); output h(1); output ((a, b) => a - b)(9, 4); fs = [g, h]; output fs[1](5); return 0; }` with `adder() { return (x) => x + 10; }` | prints `8 11 5 15 0` |
| ✓   | a lambda passed to `fold`               | `s = [1, 2, 3, 4]; n = fold(&s, 0, (a, b) => a + b);`                                                                              | `n` is `10`                 |
| ✓   | a named function passed to `fold`       | `n = fold(&s, 0, add);`                                                                                                            | `n` is `10`                 |
| ✓   | a lambda and a named function in one sequence | `fs = [(x) => x * 2, addone]; n = fs[0](5) + fs[1](5);` with `addone(x) { return x + 1; }`                                   | `n` is `16`                 |
| ✓   | a lambda called at once                 | `n = ((x) => x * 3)(7);`                                                                                                           | `n` is `21`                 |
| ✓   | lambdas composed                        | `dbl = (x) => x * 2; inc = (x) => x + 1; a = compose(dbl, inc)(3); b = compose(inc, dbl)(3);`                                      | `a` is `8`, `b` is `7`      |
| ✓   | a lambda returned by a function         | `n = curry(10)(20)(30);`                                                                                                           | `n` is `60`                 |

## Memory

**D4-R22.** An owned parameter of a lambda (D3-R27) is released when the lambda returns, unless the body returns it or passes it on. The result is computed first and the parameter is released after it. The caller no longer owns the argument: it was moved into the lambda.

**Tests** — `system/memtests/mem-lambda-param.top` · `system/selftests/sop-lambda.top`

|     | Case                                          | Input                                                                                                                         | Result                  |
| --- | --------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- | ----------------------- |
| ✓   | a named sequence is moved in and released     | `g = (q) => #q; s = [1, 2]; n = g(s);`                                                                                        | `n` is `2`; clean       |
| ✓   | an unnamed sequence is moved in and released  | `m = ((q) => #q + 1)([7]);`                                                                                                   | `m` is `2`; clean       |
| ✓   | a parameter that is returned is not released  | `h = (q) => q; t = h([4, 5, 6]);`                                                                                             | `#t` is `3`; clean      |
| ✓   | all three together                            | `main() { var g, h, s, t, n, m; g = (q) => #q; s = [1, 2]; n = g(s); h = (q) => q; t = h([4, 5, 6]); m = ((q) => #q + 1)([7]); return n + #t + m; }` | returns `7`; clean |

**D4-R23.** A lambda that captures something has a closure record, which is allocated when the lambda is evaluated and stays alive until `main` returns; the runtime releases every record, once each, at that point. A lambda is Copy and has no single owner, so no other point releases a record. A lambda that captures nothing allocates nothing.

**Tests** — `system/memtests/mem-closure.top` · `system/selftests/sop-lambda.top` · IR `D4-R20 D4-R23 a capture-free lambda is a constant global record with no allocation`, `D4-R20 D4-R23 a capturing lambda builds its record with _top_closure_alloc`

|     | Case                                          | Input                                                                                                    | Result                   |
| --- | --------------------------------------------- | -------------------------------------------------------------------------------------------------------- | ------------------------ |
| ✓   | ten records made in a loop, all alive to the end | `acc = 0; for (i : 0 .. 10) { acc = acc + make(i)(1); }`                                              | `acc` is `55`; clean     |
| ✓   | a record outlives later assignments           | `t = 5; g = (x) => x * t; t = 100; n = g(2);`                                                            | `n` is `10`; clean       |
| ✓   | a capture-free lambda allocates no record     | `g = (x) => x + 1; n = g(2);`                                                                            | `n` is `3`; no allocation call in the IR |
| ✓   | a capturing lambda allocates a record         | `t = 1; g = (x) => x + t;`                                                                               | the IR calls `_top_closure_alloc` |


---



# Across constructs

## Memory

**D4-R24.** Every sequence is released exactly once: no leak, no release twice, and no read of a sequence after its release. A run is clean. The ways a sequence ends its life, and the point where generated code releases it, are in the [memory-safety matrix](#memory-safety-matrix). A sequence whose elements own something is released by destroying each element by its own type and then freeing the block; a sequence of Copy elements is freed as one block.

**Tests** — `system/memtests/mem-returned.top`, `mem-moved.top`, `mem-nested.top`, `mem-slice-copy.top`, `mem-unnamed.top`, `mem-owning-elements.top`, `mem-return-order.top`, `mem-lambda-param.top`, `mem-closure.top` · `system/selftests/sop-nested.top`, `sop-seq-equal.top` · IR `D4-R24 a sequence of Copy elements is released with a plain free`, `D4-R24 a sequence of sequences is released by a generated destroy function`, `D4-R24 D4-R4 an unnamed sequence is released right after the read`

|     | Case                                        | Input                                                                                                          | Result                  |
| --- | ------------------------------------------- | -------------------------------------------------------------------------------------------------------------- | ----------------------- |
| ✓   | returned                                    | `mk() { return [1, 2, 3]; } main() { var s; s = mk(); return #s; }`                                            | prints `3`; clean       |
| ✓   | moved by assignment                         | `main() { var s, t; s = [1, 2, 3]; t = s; return #t; }`                                                        | prints `3`; clean       |
| ✓   | moved into a callee                         | `size(q) { return #q; } main() { var u; u = [4, 5]; return size(u); }`                                         | prints `2`; clean       |
| ✓   | nested                                      | `main() { var m, r, e, acc; m = [[1, 2], [3, 4]]; acc = 0; for (r : &m) { for (e : r) { acc = acc + e; } } return acc; }` | prints `10`; clean |
| ✓   | copied by a slice                           | `main() { var s, u; s = [1, 2, 3]; u = s[:]; return #s + #u; }`                                                | prints `6`; clean       |
| ✓   | never named                                 | `main() { var s; s = [1, 2, 3]; return #mk() + #(s[1:3]) + [7, 8, 9][0]; }` with `mk() { return [4, 5, 6]; }`  | prints `12`; clean      |
| ✓   | a slice taken from a sequence never named   | `main() { var x; x = [1, 2, 3][0:2]; return #x; }`                                                             | prints `2`; clean       |
| ✓   | owning its elements                         | `main() { var s, t, e, acc; s = mk1(1); t = s; acc = 0; for (e : &t) { acc = acc + rd(e); } return acc + #t; }` | prints `5`; clean      |

**D4-R25.** A function releases its owners after its return value is computed, and then returns. The return expression may read an owner the function is about to release. Releasing first would read freed memory, which AddressSanitizer reports as a heap-use-after-free.

**Tests** — `system/memtests/mem-return-order.top` · IR `D4-R25 owners are released after the return value is computed`

|     | Case                                    | Input                                                                      | Result                |
| --- | --------------------------------------- | -------------------------------------------------------------------------- | --------------------- |
| ✓   | the return value reads a named sequence | `main() { var s; s = [1, 2, 3]; return s[0] + #s; }`                       | prints `4`; clean     |
| ✓   | the same, in a callee                   | `f() { var s; s = [1, 2, 3]; return s[0] + #s; } main() { return f(); }`   | prints `4`; clean     |

## Value and order

**D4-R26.** Every TOP program compiles and runs as before. Direct calls to a named function are unchanged, and TOP's own run-time errors keep their own messages and status; this deliverable adds no check to a program without SOP constructs.

**Tests** — every test under `system/` that existed before this deliverable, run by `bin/runtests.sh` (for example `system/iotests/divide.top` with its `.expected` files, and `fib.top`) · IR `D4-R26 a direct call to a named function is unchanged`

|     | Case                               | Input                                                                    | Result                                       |
| --- | ---------------------------------- | ------------------------------------------------------------------------ | -------------------------------------------- |
| ✓   | a TOP program with a division      | `divide.top`, run with `4`                                               | prints `25 -1537228672809129301 0`           |
| ✓   | a TOP program with a loop          | `fib.top`, run with `7`                                                  | prints `21`                                  |
| ✗   | TOP's own run-time error           | `divide.top`, run with `0`                                               | fails with `division by zero on line 6`, TOP's message, not the SOP one |
| ✓   | a direct call has a constant callee | `f(x) { return x + 1; } main() { return f(1); }`                        | returns `2`; the IR has a constant function-table index and no run-time test of the callee |

## Non-goals

**D4-R27.** These are left out on purpose. (1) The text of the line printed when an operation fails: the requirement is that the program stops, exits with status 255, and prints nothing after it (D4-R6, D4-R10, D4-R14). The tests compare against the line this compiler prints, so a different wording would change the `.expected` files and not these requirements. (2) Reclaiming a closure record before the program ends: records are released when `main` returns (D4-R23). (3) Proving at compile time that an index, a slice, or a step is in range: the value may come from the command line, so the checks run when the program runs (D4-R6, D4-R10, D4-R14).

**Tests** — `system/iotests/sopindex.top`, `sopslice.top`, `sopslicehi.top`, `sopstep.top`, `sopfail.top` · `system/memtests/mem-closure.top`

|     | Case                                          | Input                                                                                | Result                         |
| --- | --------------------------------------------- | ------------------------------------------------------------------------------------ | ------------------------------ |
| ✓   | a closure record stays until the end          | `for (i : 0 .. 10) { acc = acc + make(i)(1); }`                                      | `acc` is `55`; clean           |
| ✓   | an in-range index from the command line       | `sopindex`, run with `1`                                                             | prints `10 20 30 0`            |
| ✗   | a constant out-of-range index compiles, then fails | `s = [1, 2, 3]; x = s[5]; return x;`                                            | accepted by the compiler; fails when run |
| ✗   | an index read from the command line           | `sopindex`, run with `3`                                                             | prints `10`, then fails        |
| ✗   | a step read from the command line             | `sopstep`, run with `0`                                                              | prints `1`, then fails         |


---



# Memory-safety matrix

One row for each way a sequence can end its life. **Where released** names the point in the generated code. Every test here is run under the sanitizer with leak detection on and must be clean (`bin/run-sop-memory-tests.sh`).

| Row                              | Example                                                                                    | Test                                                    | Where generated code releases it                                                                                                                                 |
| -------------------------------- | ------------------------------------------------------------------------------------------ | ------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| returned                         | `mk() { return [1, 2, 3]; }` and `s = mk();`                                                | `mem-returned`                                          | The caller's destroy at its exit. The callee has none: its result is not an owner of the function that made it.                                                    |
| moved                            | `s = [1, 2, 3]; t = s;`, and `n = size(u)`                                                  | `mem-moved`                                             | The new owner's destroy: `t`'s at `main`'s exit, or the callee's at its exit. None for the old name.                                                              |
| nested                           | `m = [[1, 2], [3, 4], []]`                                                                  | `mem-nested`                                            | `_top_destroy_seqN` frees each row, then the outer block, at `main`'s exit.                                                                                       |
| copied by a slice                | `u = s[:];` and `v = s[1:1];`                                                               | `mem-slice-copy`                                        | The copy is its own block with its own destroy at `main`'s exit; `s` keeps its own.                                                                              |
| never named                      | `#mk() + #(s[1:3]) + [7, 8, 9][0]` and `x = [1, 2, 3][0:2];`                                | `mem-unnamed`                                           | Right after `#`, `[i]` or `[:]` reads it (code generation, D3-R12). A slice bound to `x` is a named sequence and is released at its owner's exit.                 |
| owning its elements              | `s = mk(1)` with `mk(n) { return [alloc n, alloc n + 1]; }`, then `t = s;` and a `for`     | `mem-owning-elements`                                   | `_top_destroy_seqN` destroys each element by its type (boxes freed, rows recursively), then frees the block, at the last owner's destroy.                          |
| named, read by the return value  | `return s[0] + #s;`                                                                         | `mem-return-order`                                      | The function's destroy, after the return value is computed (D4-R25).                                                                                              |
| a lambda's owned parameter       | `g = (q) => #q; n = g(s);`, `((q) => #q + 1)([7])`                                          | `mem-lambda-param`                                      | When the lambda returns, after its result, unless it returns or passes the parameter on (D4-R22).                                                                 |
| closure records                  | `make(i)(1)` in a loop                                                                      | `mem-closure`                                           | The runtime (`_top_free_closures`), when `main` returns (D4-R23). A lambda is Copy and has no single owner.                                                       |

The IR tests `D4-R24 a sequence of Copy elements is released with a plain free`, `D4-R24 a sequence of sequences is released by a generated destroy function`, `D4-R24 D4-R4 an unnamed sequence is released right after the read` and `D4-R25 owners are released after the return value is computed` check the same release points in the generated IR.


---



# Traceability matrix

One row per requirement: the section it is in and the tests that prove it. `IR` is `unit/codegen/SOPCodegenTest.cpp`.

| Requirement | Section                          | Tests                                                                                                                         |
| ----------- | -------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| D4-R1       | Sequence literal · Value & order | `sop-literal-length`, `sop-order`, `sop-nested`; IR `D4-R1` (two tests)                                                       |
| D4-R2       | Sequence literal · Memory        | `sop-literal-length`, `sop-nested`, `mem-owning-elements`, `mem-nested`                                                       |
| D4-R3       | Length · Value & order           | `sop-literal-length`, `sop-nested`, `sop-seq-equal`; IR `D4-R3`                                                               |
| D4-R4       | Length · Memory                  | `sop-literal-length`, `mem-unnamed`; IR `D4-R24 D4-R4`                                                                        |
| D4-R5       | Index · Value & order            | `sop-index`, `sop-order`, `sop-seq-equal`, `sopindex`                                                                         |
| D4-R6       | Index · Failure                  | `sopindex` (3, -1, 5), `sopfail` (1, 2); IR `D4-R6`                                                                                             |
| D4-R7       | Index · Value & order            | `sop-index`, `sop-slice`, `sop-nested`, `mem-owning-elements`, `sopfail` (3)                                                               |
| D4-R8       | Index · Memory                   | `sop-index`, `sop-extra`, `mem-unnamed`                                                                                                  |
| D4-R9       | Slice · Value & order            | `sop-slice`, `sop-order`, `sop-extra`, `sop-seq-equal`, `sopslice`, `sopslicehi`                                                           |
| D4-R10      | Slice · Failure                  | `sopslice` (0, 2, 3, -1), `sopslicehi` (0, 3, 4); IR `D4-R10`                                                                 |
| D4-R11      | Slice · Value & order            | `sop-slice`, `sop-seq-equal`, `mem-slice-copy`                                                                                |
| D4-R12      | Slice · Memory                   | `sop-slice`, `mem-unnamed`                                                                                                    |
| D4-R13      | Numeric-range `for` · Value & order | `sop-range`, `sop-order`                                                                                                   |
| D4-R14      | Numeric-range `for` · Failure    | `sopstep` (0, 1, 2, -1), `sopfail` (4); IR `D4-R14 D4-R15 D4-R17`                                                                            |
| D4-R15      | Numeric-range `for` · Value & order | `sop-range`, `sopstep`; IR `D4-R14 D4-R15 D4-R17`                                                                          |
| D4-R16      | Numeric-range `for` · Value & order | `sop-range`                                                                                                                |
| D4-R17      | Numeric-range `for` · Value & order | `sop-range`; IR `D4-R14 D4-R15 D4-R17`                                                                                     |
| D4-R18      | Sequence `for` · Value & order   | `sop-seqfor`, `sop-nested`, `sop-lambda`, `sop-seq-equal`; IR `D4-R18`                                                        |
| D4-R19      | Sequence `for` · Memory          | `sop-seqfor`, `sop-nested`, `mem-owning-elements`                                                                             |
| D4-R20      | Lambda · Value & order           | `sop-lambda`, `mem-closure`; IR `D4-R20 D4-R23` (two tests)                                                                   |
| D4-R21      | Lambda · Value & order           | `sop-lambda`, `sop-extra`; IR `D4-R21`                                                                                                     |
| D4-R22      | Lambda · Memory                  | `sop-lambda`, `mem-lambda-param`                                                                                              |
| D4-R23      | Lambda · Memory                  | `sop-lambda`, `mem-closure`; IR `D4-R20 D4-R23` (two tests)                                                                   |
| D4-R24      | Across constructs · Memory       | `mem-returned`, `mem-moved`, `mem-nested`, `mem-slice-copy`, `mem-unnamed`, `mem-owning-elements`, `mem-return-order`, `mem-lambda-param`, `mem-closure`, `sop-nested`, `sop-seq-equal`; IR `D4-R24` (three tests) |
| D4-R25      | Across constructs · Memory       | `mem-return-order`; IR `D4-R25`                                                                                               |
| D4-R26      | Across constructs · Value & order | every pre-existing `system/` test (`bin/runtests.sh`); IR `D4-R26`                                                           |
| D4-R27      | Across constructs · Non-goals    | `sopindex`, `sopslice`, `sopslicehi`, `sopstep`, `sopfail`, `mem-closure`                                                                |


---



# Considered and rejected

These are alternatives we looked at and dropped. They are not requirements.

**The binder holding the element itself.** The PDF's reference gives the binder the element's own type, so its programs pass the binder on as `rowsum(&r)` and `rd(&e)`. We kept D3-R16's rule that over owned elements the binder is a borrow `&T`. The binder then stores the address of the element's slot, which is cheaper than a copy and cannot make a second owner. The cost is that the PDF programs are written `rowsum(r)` and `rd(e)` here. Their output is the same (D4-R19).

**The length in a separate header, or a fat pointer `{len, ptr}`.** A header word or a pair would let a slice share storage, but a sequence value has to fit one `i64`, like every TOP value: it is stored in a variable, passed, returned, and held in another sequence with the code TOP already has. A single block with the length in word 0 keeps that. Its cost is that a slice must copy (D4-R11).

**Bounds checks at compile time.** Impossible in general: the index may be read from the command line (`main(i) { … s[i] … }`). The checks run when the program runs (D4-R6, D4-R10, D4-R14, D4-R27).

**Freeing closure records by reference counting.** A lambda is Copy: it can be copied, stored in a sequence, and called after the function that made it has returned, so no single place owns the record. Counting copies would add a count to every function value. The runtime releases the records when `main` returns (D4-R23). The cost is that a loop that makes many capturing lambdas keeps all of them until the end (D4-R27).

**Lifting capture-free lambdas into the function table.** A capture-free lambda could be a named function and need no record. We kept one call path for every function value: a call through a value checks whether the value is a named function index or a closure address (D4-R21). A capture-free lambda is a constant global record, so it allocates nothing (D4-R23).

**A per-iteration check of `hi`.** Re-reading `hi` each time would let the body change how long the loop runs, and `for (i : 0 .. n) { n = n + 1; }` would not end. Bounds and step are evaluated once, before the loop (D4-R13), which is what the PDF's `n = 3` run shows.
