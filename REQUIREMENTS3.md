| Deliverable 3                | CS 4620                     |
| ---------------------------- | --------------------------- |
| Semantics: Types & Ownership | Course Project · pillar (a) |


# SOP Semantic Requirements

These are the semantic requirements for SOP's new constructs. Every construct has up to five sections: the type it infers and what it requires of its operands, whether its values own a resource and what moves them, which borrows are legal and how long they last, what must be released and by whom, and what it leaves to later phases. A section a construct does not need is left out. Each requirement is one testable rule, followed by the tests that prove it.

This document builds on REQUIREMENTS2: every program it accepts is now also typed and checked for ownership, and every program it rejects is still rejected, with one exception: `for (e : &s)`, which D2-R32 rejected, is approved here (D3-R17).


| Construct                                                                   | Types   | Ownership | Borrows | Destruction | Non-goals |
| --------------------------------------------------------------------------- | ------- | --------- | ------- | ----------- | --------- |
| [Sequence literal](#sequence-literal)                                       | R1–R2   | R3–R4     | —       | R5          | —         |
| [Index](#index)                                                             | R6      | R7        | R8      | —           | —         |
| [Slice](#slice)                                                             | R9      | R10       | —       | —           | —         |
| [Length](#length)                                                           | R11     | R12       | —       | —           | —         |
| [Numeric-range `for`](#numeric-range-for)                                   | R13     | R14       | —       | —           | —         |
| [Sequence `for`](#sequence-for)                                             | R15–R16 | —         | R17–R18 | —           | —         |
| [Reading through a borrowed sequence](#reading-through-a-borrowed-sequence) | —       | R20       | R19     | —           | —         |
| [Passing a sequence](#passing-a-sequence)                                   | —       | R21–R22   | —       | —           | —         |
| [Lambda](#lambda)                                                           | R23–R26 | R27–R28   | —       | —           | R29       |
| [Across constructs](#across-constructs) (R30: control flow)                 | —       | R31–R32   | —       | —           | R33       |

[Conventions](#conventions) · [Invariant map](#invariant-map) · [Traceability matrix](#traceability-matrix) · [Considered and rejected](#considered-and-rejected)


---



# Conventions

These define terms used below. They are not requirements.

**Semantics.** The passes this deliverable owns: type inference (`--ptype`), ownership classification, function effect summaries, borrow checking (`--pborrow`), move analysis, and destruction (`--pownership`). A program is **accepted** when it passes all of them, which is what `topc --pownership` checks and `SemanticAnalysis::analyze` runs. Code generation is Deliverable 4.

**Examples.** Code is a statement inside `main` unless it shows a whole program. `main` declares every name the example assigns with `var` and ends with `return 0;`. Only `z` is never declared. Functions named in an example come from this prelude, and a test includes only the ones its example calls:

| Function   | Definition                                                                     |
| ---------- | ------------------------------------------------------------------------------ |
| `addone`   | `addone(x) { return x + 1; }`                                                  |
| `size`     | `size(q) { return #q; }`                                                       |
| `pass`     | `pass(q) { return q; }`                                                        |
| `take`     | `take(x, q) { return x; }`                                                     |
| `takeLast` | `takeLast(q, x) { return x; }`                                                 |
| `readElem` | `readElem(p) { return **p; }`                                                  |
| `mk`       | `mk() { return [4, 5, 6]; }`                                                   |
| `get`      | `get(s, i) { return s[i]; }`                                                   |
| `len`      | `len(s) { return #s; }`                                                        |
| `len2`     | `len2(p) { return #*p; }`                                                      |
| `first`    | `first(p) { return (*p)[0]; }`                                                 |
| `firstOf`  | `firstOf(q) { return readElem(&q[0]); }`                                       |
| `total`    | `total(q) { var e, acc; acc = 0; for (e : q) { acc = acc + e; } return acc; }` |
| `apply`    | `apply(f, v) { return f(v); }`                                                 |
| `apply2`   | `apply2(f, q) { return f(q); }`                                                |

**Types.** `Seq(T)` is the type of a sequence whose elements have type `T`. `α` is a type variable; `--ptype` decorates each one with the expression it came from (`α<s[i]@1:17>`), which this document leaves out.

**Locations.** Lines are 1-based and columns 0-based, as in TOP.

**Diagnostics.** Results use these short names. Each test asserts the quoted substring of the compiler's message.

| Short name         | Asserted substring                                                      | Raised by                    |
| ------------------ | ----------------------------------------------------------------------- | ---------------------------- |
| type mismatch      | `Cannot unify`                                                          | type inference (unchanged)   |
| undetermined       | `nothing determines the element type`                                   | type inference               |
| use after move     | `used after move`                                                       | move analysis (unchanged)    |
| assign-over-live   | `assigned while still owned`                                            | move analysis (unchanged)    |
| join disagreement  | `ownership state disagreement at control-flow join`                     | move analysis (unchanged)    |
| move in loop       | `move inside for-loop body`                                             | move analysis                |
| owned at iteration | `still owned at the end of a for-loop iteration`                        | move analysis                |
| call-held borrow   | `is moved while the call`                                               | move analysis                |
| loop-held borrow   | `is moved while the loop borrows it`                                    | move analysis                |
| owned element      | `an owned element may not be taken by value`                            | borrow checker               |
| out of the borrow  | `moves an owned value out of the borrow`                                | effect summaries (unchanged) |
| stored binder      | `a borrowed binder may not be stored`                                   | borrow checker               |
| copying slice      | `a copying slice would duplicate owned elements`                        | ownership type rules         |
| owned by value     | `owned sequence passed by value to formal 'q' of 'size'`                | effect summaries             |
| owned capture      | `may capture only Copy values`, and `captures 'n'` for the captured `n` | ownership type rules         |
| undeclared `n`     | `n undeclared in function main`                                         | symbol table (unchanged)     |

**Views.** `--ptype`, `--pownership`, `--pborrow`, and `--pcfg=ascii` results quote lines the view prints; `--constraint` adds the move and borrow traces.

**Tests.** Every requirement ends with a **Tests** line and a table.

- The **Tests** line names the test file and the requirement's one negative test.
- A ✓ row is a positive test: an input the semantics accepts and what it produces. **Case** is the test's name. A row with an empty **Case** continues the test above it.
- A ✗ row is one case of the negative test: a nearby input where the rule does not apply, and what the semantics does instead. **Case** is the Catch2 `SECTION` name.
- For a non-goal, ✓ rows are inputs the semantics accepts although a later phase may fail them, and ✗ rows are nearby errors the semantics still catches.
- The full test name is `SOP Semantics: D3-Rn <case>`, tagged `[D3-Rn]` and `[pos]` or `[neg]`. Run one requirement with `"[D3-Rn]"` and one case with `-c "<case>"`. The tests build into `sop_semantics_unit_tests`.
- `test/unit/check_traceability.py`, run by `ctest` as `sop3_traceability`, fails if this document and the tests disagree.


---



# Sequence literal

## Types

**D3-R1.** `[e1, …, en]` (n ≥ 1) has type `Seq(T)`, where every element has the same type `T`. A nested literal is an element like any other, so `[[1], [2]]` is `Seq(Seq(int))`. Elements of different types are a type mismatch.

**Tests** — `semantic/D3TypesTest.cpp` · ✗ `D3-R1 literal elements of different types are rejected`

|     | Case                                     | Input                     | Result              |
| --- | ---------------------------------------- | ------------------------- | ------------------- |
| ✓   | literal has type Seq of its element type | `s = [1, 2, 3];`          | `s : Seq(int)`      |
| ✓   |                                          | `t = [[1, 2], [3]];`      | `t : Seq(Seq(int))` |
| ✓   |                                          | `s = [alloc 1, alloc 2];` | `s : Seq(own&int)`  |
| ✗   | an int and a function                    | `s = [1, addone];`        | type mismatch       |
| ✗   | a sequence and an int                    | `s = [[1], 2];`           | type mismatch       |

**D3-R2.** `[]` has type `Seq(α)` for a fresh `α`. Its element type must be fixed by how the value is used, or occur in the type of the function it is in, which lets each call fix it. If neither holds, nothing contradicts the program but nothing decides it either: the program is rejected as undetermined. This check runs after the constraints are solved; it is not a mismatch.

**Tests** — `semantic/D3TypesTest.cpp` · ✗ `D3-R2 an undetermined empty literal is rejected`

|     | Case                                | Input                                                 | Result                               |
| --- | ----------------------------------- | ----------------------------------------------------- | ------------------------------------ |
| ✓   | empty literal typed by its context  | `t = [[], [1]];`                                      | `t : Seq(Seq(int))`                  |
| ✓   | empty literal in a generic function | `mk0() { return []; }` and `s = mk0(); x = s[0] + 1;` | `mk0 : () -> Seq(α)`, `s : Seq(int)` |
| ✗   | an empty literal nothing uses       | `s = [];`                                             | undetermined                         |
| ✗   | the length of an empty literal      | `n = #[];`                                            | undetermined                         |

## Ownership

**D3-R3.** A value of type `Seq(T)` is Own, whatever `T` is: a sequence is a heap allocation, and its owner releases it. This is the same rule TOP uses for a sum value's box. A value read out of a sequence is classified by its own type.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R3 values read from a sequence are classified by their own type`

|     | Case                                    | Input                     | Result                |
| --- | --------------------------------------- | ------------------------- | --------------------- |
| ✓   | a sequence is Own whatever its elements | `s = [1, 2, 3];`          | `local main.s : Own`  |
| ✓   |                                         | `s = [alloc 1, alloc 2];` | `local main.s : Own`  |
| ✓   |                                         | `t = [[1], [2]];`         | `local main.t : Own`  |
| ✗   | its length                              | `s = [1, 2]; n = #s;`     | `local main.n : Copy` |
| ✗   | an int element                          | `s = [1, 2]; x = s[0];`   | `local main.x : Copy` |

**D3-R4.** A sequence variable follows TOP's move rules unchanged: `t = s` moves `s`; a moved sequence may not be used; a sequence still owned may not be assigned over; and every path through an `if` must leave it in the same state. Move analysis needs no change for this, because the rules are written in terms of Own variables and D3-R3 makes a sequence one.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R4 TOP's move rules reject misuse of a sequence`

|     | Case                           | Input                                     | Result                   |
| --- | ------------------------------ | ----------------------------------------- | ------------------------ |
| ✓   | a sequence moves on assignment | `s = [1, 2]; t = s; x = t[0];`            | accepted; trace `move s` |
| ✗   | use after move                 | `s = [1, 2]; t = s; x = s[0];`            | use after move           |
| ✗   | assign over a live sequence    | `s = [1, 2]; s = [3, 4];`                 | assign-over-live         |
| ✗   | moved on one path              | `s = [1, 2]; if (n > 0) { x = size(s); }` | join disagreement        |

## Destruction

**D3-R5.** A named sequence still Owned where its function returns receives exactly one destroy there. That destroy releases the sequence and, by its type, every owned element in it, so a sequence of owners adds no destroys for its elements. A sequence that was moved or returned receives none in that function. An owner placed in a literal is moved into the sequence, as into a constructor payload, so only the sequence is destroyed: one owner, one destroy.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R5 a sequence that leaves its function is not destroyed there`

|     | Case                                       | Input                                 | Result                                  |
| --- | ------------------------------------------ | ------------------------------------- | --------------------------------------- |
| ✓   | a named sequence is destroyed once at exit | `s = [1, 2, 3]; x = s[0];`            | `main : 1 destroy`                      |
| ✓   |                                            | `s = [alloc 1, alloc 2];`             | `main : 1 destroy`                      |
| ✗   | moved into a callee                        | `s = [1, 2, 3]; n = size(s);`         | `main : 0 destroys`, `size : 1 destroy` |
| ✗   | returned                                   | `mk2() { var s; s = [1]; return s; }` | `mk2 : 0 destroys`                      |
| ✗   | an owner moved into a literal              | `p = alloc 1; t = [p];`               | `main : 1 destroy` (only `t`)           |


---



# Index

## Types

**D3-R6.** `e1[e2]` requires `e1 : Seq(T)` for some `T` and `e2 : int`, and has type `T`. Nothing else is required of `T`, so a function that indexes whatever it is given is generic in the element type.

**Tests** — `semantic/D3TypesTest.cpp` · ✗ `D3-R6 an index of the wrong shape is rejected`

|     | Case                             | Input                              | Result                    |
| --- | -------------------------------- | ---------------------------------- | ------------------------- |
| ✓   | indexing yields the element type | `s = [1, 2, 3]; x = s[0];`         | `x : int`                 |
| ✓   | a generic index                  | `get` called as `x = get([1], 0);` | `get : (Seq(α),int) -> α` |
| ✗   | a sequence as the index          | `s = [1]; x = s[s];`               | type mismatch             |
| ✗   | an int as the base               | `n = 5; x = n[0];`                 | type mismatch             |

## Ownership

**D3-R7.** Reading `s[i]` copies the element when its type is Copy. When the element is Own, `s[i]` may only be borrowed (`&s[i]`, D2-R10): taking it by value (assigning it, passing it, placing it in a literal or constructor) would leave two owners of one element. A generic body that takes an element of a by-value formal is judged at each call from the actual's element type.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R7 an owned element taken by value is rejected`

|     | Case                                         | Input                                                                          | Result        |
| --- | -------------------------------------------- | ------------------------------------------------------------------------------ | ------------- |
| ✓   | a Copy element is read by value              | `s = [1, 2]; x = s[0];`                                                        | accepted      |
| ✓   | an owned element is read through a borrow    | `s = [alloc 1, alloc 2]; x = readElem(&s[0]);`                                 | accepted      |
| ✗   | assigned                                     | `s = [alloc 1]; x = s[0];`                                                     | owned element |
| ✗   | passed by value                              | `s = [alloc 1]; x = pass(s[0]);`                                               | owned element |
| ✗   | placed in a literal                          | `s = [alloc 1]; t = [s[0]];`                                                   | owned element |
| ✗   | a generic element taken at an owned instance | `touch(q) { var t; t = [q[0]]; return q; }` and `s = [alloc 1]; t = touch(s);` | owned element |

## Borrows

**D3-R8.** `&s[i]` borrows the whole sequence `s`, for as long as the call it is an argument of. No argument of that call may move `s`, before or after the borrow. The borrow ends when the call returns.

**Tests** — `semantic/D3BorrowTest.cpp` · ✗ `D3-R8 a sequence moved while an element is borrowed is rejected`

|     | Case                                 | Input                                                 | Result           |
| --- | ------------------------------------ | ----------------------------------------------------- | ---------------- |
| ✓   | an element borrow ends with its call | `s = [alloc 1, alloc 2]; x = readElem(&s[0]); t = s;` | accepted         |
| ✗   | moved in a later argument            | `s = [1, 2]; t = take(s, &s[0]);`                     | call-held borrow |
| ✗   | moved in an earlier argument         | `s = [1, 2]; t = takeLast(&s[0], s);`                 | call-held borrow |


---



# Slice

## Types

**D3-R9.** `e[a:b]` requires `e : Seq(T)` and each present bound to be `int`, and has type `Seq(T)`, the type of `e`. An omitted bound requires nothing.

**Tests** — `semantic/D3TypesTest.cpp` · ✗ `D3-R9 a slice of the wrong shape is rejected`

|     | Case                                 | Input                        | Result         |
| --- | ------------------------------------ | ---------------------------- | -------------- |
| ✓   | a slice has the type of its sequence | `s = [1, 2, 3]; u = s[0:2];` | `u : Seq(int)` |
| ✓   |                                      | `s = [1, 2, 3]; u = s[:];`   | `u : Seq(int)` |
| ✗   | a sequence as a bound                | `s = [1]; u = s[s:1];`       | type mismatch  |
| ✗   | an int as the base                   | `n = 5; u = n[0:1];`         | type mismatch  |

## Ownership

**D3-R10.** A slice is a new sequence that owns copies of the selected elements; it shares nothing with the sequence it was taken from. It is therefore defined only when the element type is Copy. Slicing a sequence of owners, named or not, would duplicate owners and is rejected. A generic body that slices a by-value formal is judged at each call, the same way.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R10 a slice of owned elements is rejected`

|     | Case                                 | Input                                                                        | Result                                    |
| --- | ------------------------------------ | ---------------------------------------------------------------------------- | ----------------------------------------- |
| ✓   | a slice is a new owner               | `s = [1, 2, 3]; u = s[0:2]; x = s[0] + u[0];`                                | `local main.u : Own`, `main : 2 destroys` |
| ✗   | a named slice of owned elements      | `s = [alloc 1, alloc 2]; u = s[0:1];`                                        | copying slice                             |
| ✗   | an unnamed slice of owned elements   | `s = [alloc 1, alloc 2]; n = #s[0:1];`                                       | copying slice                             |
| ✗   | a generic slice at an owned instance | `touch(q) { var t; t = q[:]; return q; }` and `s = [alloc 1]; t = touch(s);` | copying slice                             |


---



# Length

## Types

**D3-R11.** `#e` requires `e : Seq(α)` for a fresh `α` and has type `int`. It requires nothing of the elements, so a function that only takes a length is generic in them.

**Tests** — `semantic/D3TypesTest.cpp` · ✗ `D3-R11 a length of a non-sequence is rejected`

|     | Case             | Input                           | Result                  |
| --- | ---------------- | ------------------------------- | ----------------------- |
| ✓   | length is an int | `s = [1, 2]; n = #s;`           | `n : int`               |
| ✓   | a generic length | `len` called as `n = len([1]);` | `len : (Seq(α)) -> int` |
| ✗   | an int           | `n = #5;`                       | type mismatch           |
| ✗   | a function       | `n = #addone;`                  | type mismatch           |

## Ownership

**D3-R12.** `#e` reads its operand and moves nothing. An operand that is never bound to a name (a literal, a call result, a slice) is released right after the length is taken; it adds no destroy, because the destruction summary counts only named owners.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R12 operations that move a sequence are not reads`

|     | Case                             | Input                                   | Result                                |
| --- | -------------------------------- | --------------------------------------- | ------------------------------------- |
| ✓   | length does not move its operand | `s = [1, 2]; n = #s; t = s;`            | accepted                              |
| ✓   | unnamed sequences add no destroy | `s = [1, 2, 3]; n = #mk() + #(s[1:3]);` | `mk : 0 destroys`, `main : 1 destroy` |
| ✗   | passed to a function             | `s = [1, 2]; n = size(s); x = #s;`      | use after move                        |
| ✗   | assigned                         | `s = [1, 2]; t = s; n = #s;`            | use after move                        |


---



# Numeric-range `for`

## Types

**D3-R13.** In `for (i : lo .. hi by step)`, the binder, `lo`, `hi`, and the step if present all have type `int`.

**Tests** — `semantic/D3TypesTest.cpp` · ✗ `D3-R13 a range with a non-int part is rejected`

|     | Case                 | Input                                         | Result        |
| --- | -------------------- | --------------------------------------------- | ------------- |
| ✓   | range parts are ints | `for (i : 0 .. 3) { acc = acc + i; }`         | `i : int`     |
| ✓   |                      | `for (i : 0 .. 9 by 2) { acc = acc + i; }`    | `i : int`     |
| ✗   | a sequence bound     | `s = [1]; for (i : 0 .. s) { acc = i; }`      | type mismatch |
| ✗   | a sequence step      | `s = [1]; for (i : 0 .. 3 by s) { acc = i; }` | type mismatch |
| ✗   | a sequence binder    | `s = [1]; for (s : 0 .. 3) { acc = 1; }`      | type mismatch |

## Ownership

**D3-R14.** Both `for` forms follow TOP's rule for `while`: an iteration may not change which Own variables are Owned. The body may not move an owner that is live before the loop, and an owner it creates must be moved on before the iteration ends. Move analysis applies the same check it applies to `while`. A loop body may run zero times, so a generic formal passed on only inside a `for` is not disposed of, as for `while`.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R14 a for body that changes ownership is rejected`

|     | Case                                          | Input                                                                                                   | Result                         |
| --- | --------------------------------------------- | ------------------------------------------------------------------------------------------------------- | ------------------------------ |
| ✓   | a for body that only reads                    | `s = [1, 2, 3]; for (i : 0 .. 3) { acc = acc + s[i]; }`                                                 | accepted; `main : 1 destroy`   |
| ✗   | a move in a range body                        | `s = [1]; for (i : 0 .. 3) { t = s; }`                                                                  | move in loop                   |
| ✗   | an owner left at the end of a range iteration | `for (i : 0 .. 3) { t = [i]; }`                                                                         | owned at iteration             |
| ✗   | a move in a sequence-for body                 | `s = [1]; u = [2]; for (e : &s) { t = u; }`                                                             | move in loop                   |
| ✗   | a generic formal passed on only inside a for  | `repeat(q) { var i, x; for (i : 1 .. 0) { x = pass(q); } return 0; }` and `p = alloc 1; n = repeat(p);` | generic formal not disposed of |


---



# Sequence `for`

## Types

**D3-R15.** In `for (e : it)`, the iterated expression must have type `borrow&Seq(T)`: either `&s` for a sequence `s`, or a variable that already holds such a borrow, such as a borrowed formal. Iterating an owned sequence directly is a type mismatch: an owned sequence is not a borrowed one.

**Tests** — `semantic/D3TypesTest.cpp` · ✗ `D3-R15 iterating anything but a borrowed sequence is rejected`

|     | Case                          | Input                                            | Result                             |
| --- | ----------------------------- | ------------------------------------------------ | ---------------------------------- |
| ✓   | iterating a borrowed sequence | `s = [1, 2, 3]; for (e : &s) { acc = acc + e; }` | `e : int`                          |
| ✓   | iterating a borrowed formal   | `total` called as `n = total(&s);`               | `total : (borrow&Seq(int)) -> int` |
| ✗   | an owned sequence             | `s = [1, 2]; for (e : s) { acc = e; }`           | type mismatch                      |
| ✗   | a borrowed int                | `n = 1; for (e : &n) { acc = e; }`               | type mismatch                      |

**D3-R16.** The binder's type is decided by the element type `T` after the enclosing function's constraints are solved. If `T` is Copy, the binder has type `T` and holds a copy of each element. If `T` is Own, the binder has type `borrow&T`: it is a borrow of each element in turn, and never the element itself. The two loops have the same shape; only the element type differs. Once the element's class is known it alone decides the binder. A generic body that makes the binder the element itself is judged at each call: the actual's elements must be Copy.

**Tests** — `semantic/D3TypesTest.cpp` · ✗ `D3-R16 a binder used as the wrong kind is rejected`

|     | Case                                       | Input                                                                                    | Result               |
| --- | ------------------------------------------ | ---------------------------------------------------------------------------------------- | -------------------- |
| ✓   | binder over Copy elements is the element   | `s = [1, 2]; for (e : &s) { acc = acc + e; }`                                            | `e : int`            |
| ✓   | binder over owned elements is a borrow     | `s = [alloc 1, alloc 2]; for (e : &s) { acc = acc + readElem(e); }`                      | `e : borrow&own&int` |
| ✓   | a generic binder kept at a Copy instance   | `pick(p) { var e, t; for (e : p) { t = e; } return t; }` and `s = [1, 2]; x = pick(&s);` | accepted             |
| ✗   | an owned-element binder used as an int     | `s = [alloc 1]; for (e : &s) { acc = acc + e; }`                                         | type mismatch        |
| ✗   | a Copy-element binder used as a borrow     | `s = [1]; for (e : &s) { acc = acc + readElem(e); }`                                     | type mismatch        |
| ✗   | a generic binder kept at an owned instance | `pick` above and `s = [alloc 1]; r = pick(&s);`                                          | out of the borrow    |
| ✗   | a Copy-element binder dereferenced         | `s = [1]; n = 0; for (e : &s) { n = n + *e; }`                                           | type mismatch        |

## Borrows

**D3-R17.** `&s` as the iterated expression of a sequence `for` is approved: it is the one borrow position besides a call argument (D2-R32). The borrow lasts for the whole loop, condition and body, so nothing in the loop may move `s`. It ends when the loop does, and `s` may be used again after it. `--pborrow --constraint` records it as a loop borrow, apart from a call argument's direct borrow.

**Tests** — `semantic/D3BorrowTest.cpp` · ✗ `D3-R17 a sequence moved while its loop borrows it is rejected`

|     | Case                                   | Input                                                    | Result                                                   |
| --- | -------------------------------------- | -------------------------------------------------------- | -------------------------------------------------------- |
| ✓   | a loop borrow is approved and recorded | the program below                                        | `[loop-borrow] 3:11 &s -> approved; for iterable at 3:2` |
| ✓   | the sequence survives the loop         | `s = [1, 2, 3]; for (e : &s) { acc = acc + e; } n = #s;` | accepted; `main : 1 destroy`                             |
| ✗   | moved by assignment in the body        | `s = [1, 2]; for (e : &s) { t = s; }`                    | loop-held borrow                                         |
| ✗   | moved by a call in the body            | `s = [1, 2]; for (e : &s) { n = size(s); }`              | loop-held borrow                                         |

```text
readElem(p) { return **p; }
main() { var s, e, acc; s = [alloc 1, alloc 2]; acc = 0;
  for (e : &s) { acc = acc + readElem(e); } return acc; }
```

**D3-R18.** A binder that is a borrow (D3-R16) may only be passed on as a call argument, like the binder of `case *e` in TOP. It may not be stored: not assigned, not placed in a literal or constructor, and not returned. A binder over Copy elements is an ordinary copy and may be kept. Passing a borrowed binder to a call that returns it, and storing the result, stores it too. A borrowed binder may not be used after its loop, since the element borrow ends with the loop; a lambda parameter of the same name is a different variable, and a branch in which an inner loop did not run leaves the outer binder valid. No borrow may be placed in a sequence literal: a sequence is heap storage, like a payload.

**Tests** — `semantic/D3BorrowTest.cpp` · ✗ `D3-R18 a borrowed binder that is kept is rejected`

|     | Case                                             | Input                                                                                | Result                     |
| --- | ------------------------------------------------ | ------------------------------------------------------------------------------------ | -------------------------- |
| ✓   | a borrowed binder passed on                      | `s = [alloc 1, alloc 2]; for (e : &s) { acc = acc + readElem(e); }`                  | accepted                   |
| ✓   | a Copy binder may be kept                        | `s = [1, 2]; for (e : &s) { keep = e; }`                                             | accepted                   |
| ✓   | a lambda parameter named like an ended binder    | `s = [alloc 1]; for (e : &s) { n = 0; } g = (e) => e + 1; n = g(1);`                 | accepted                   |
| ✓   | an outer binder on a path the inner loop skipped | `for (e : &s) { if (n > 0) { for (e : &t) { … } } else { n = n + readElem(e); } }`   | accepted                   |
| ✗   | stored in a variable                             | `s = [alloc 1]; for (e : &s) { keep = e; }`                                          | stored binder              |
| ✗   | placed in a literal                              | `s = [alloc 1]; for (e : &s) { t = [e]; }`                                           | stored binder              |
| ✗   | stored through a call                            | `s = [alloc 1]; for (e : &s) { t = pass(e); }`                                       | borrow escape              |
| ✗   | used after its loop                              | `s = [alloc 1]; acc = 0; for (e : &s) { acc = acc + readElem(e); } n = readElem(e);` | binder used after its loop |
| ✗   | a borrow placed in a literal                     | `p = alloc 1; s = [pass(&p)];`                                                       | borrow escape              |


---



# Reading through a borrowed sequence

## Borrows

**D3-R19.** Through a borrow `p` of a sequence, `#*p` and `(*p)[i]` read the sequence without taking it. `p` itself is a borrow, not a sequence: `#p` and `p[0]` are type mismatches.

**Tests** — `semantic/D3BorrowTest.cpp` · ✗ `D3-R19 a borrow used as a sequence is rejected`

|     | Case                              | Input                                        | Result                                    |
| --- | --------------------------------- | -------------------------------------------- | ----------------------------------------- |
| ✓   | length and index through a borrow | `s = [5, 6, 7]; n = len2(&s) + first(&s);`   | accepted; `len2 : (borrow&Seq(α)) -> int` |
| ✗   | the length of the borrow itself   | `bad(p) { return #p; }` and `n = bad(&s);`   | type mismatch                             |
| ✗   | an index of the borrow itself     | `bad(p) { return p[0]; }` and `n = bad(&s);` | type mismatch                             |

## Ownership

**D3-R20.** An owned element reached through a borrowed sequence takes one more borrow: `&(*p)[i]` passes it on, as in `firstOwn`. Taking `(*p)[i]` by value moves an owner out of a borrow. A generic body cannot decide that, so it is judged at each call from the actual element type, exactly as TOP judges `*p` (`own-alias-return-error.top`).

**Tests** — `semantic/D3BorrowTest.cpp` · ✗ `D3-R20 an owned element taken through a borrow is rejected`

|     | Case                                         | Input                                                                          | Result            |
| --- | -------------------------------------------- | ------------------------------------------------------------------------------ | ----------------- |
| ✓   | an owned element reborrowed through a borrow | the program below                                                              | accepted          |
| ✗   | returned through a borrow                    | `s = [alloc 1, alloc 2]; n = first(&s);`                                       | out of the borrow |
| ✗   | assigned through a borrow                    | `peek(p) { var x; x = (*p)[0]; return 0; }` and `s = [alloc 1]; n = peek(&s);` | out of the borrow |

```text
readOne(q) { return **q; }
firstOwn(p) { return readOne(&(*p)[0]); }
main() { var s; s = [alloc 1, alloc 2]; return firstOwn(&s) - 1; }
```


---



# Passing a sequence

## Ownership

**D3-R21.** Passing a sequence variable by value moves it to the callee, which owns it from then on: the caller may not use it again, and the callee releases it unless it returns or passes it on. Passing `&s` lends it instead, and the caller keeps it.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R21 a sequence used after it was passed is rejected`

|     | Case                                           | Input                                   | Result                                                                                          |
| --- | ---------------------------------------------- | --------------------------------------- | ----------------------------------------------------------------------------------------------- |
| ✓   | a sequence passed by value moves to the callee | `s = [1, 2, 3]; n = size(s);`           | trace `move s (ownership moved via function argument)`; `size : 1 destroy`, `main : 0 destroys` |
| ✓   | a sequence passed by borrow stays              | `s = [1, 2, 3]; n = len2(&s);`          | `len2 : 0 destroys`, `main : 1 destroy`                                                         |
| ✗   | used after it was passed                       | `s = [1, 2]; n = size(s); x = s[0];`    | use after move                                                                                  |
| ✗   | passed twice                                   | `s = [1, 2]; n = size(s); n = size(s);` | use after move                                                                                  |

**D3-R22.** A callee that receives a sequence by value must be able to release its elements. A callee whose formal has type `Seq(α)` does not know its element type, so its single destroy can release only the sequence. Passing it a sequence whose elements are Own, including a sequence of sequences, would leak them and is rejected at the call. Either repair is accepted: lend the sequence (`&s`), or have the callee return it, which makes the caller its owner again. A callee whose formal fixes an owned element type knows what to release and may take the sequence. Placing a generic formal in a literal hands it to the sequence, so a later use is a reuse; it disposes of the formal only if the literal, or a local holding it, is returned.

**Tests** — `semantic/D3OwnershipTest.cpp` · ✗ `D3-R22 a sequence of owners passed to a generic callee is rejected`

|     | Case                                                 | Input                                                                 | Result                                            |
| --- | ---------------------------------------------------- | --------------------------------------------------------------------- | ------------------------------------------------- |
| ✓   | a sequence of Copy elements to a generic callee      | `s = [1, 2]; n = size(s);`                                            | accepted                                          |
| ✓   | a sequence of owners lent instead                    | `s = [alloc 1, alloc 2]; n = len2(&s);`                               | accepted; `main : 1 destroy`                      |
| ✓   | a sequence of owners handed back                     | `s = [alloc 1, alloc 2]; t = pass(s); n = #t;`                        | accepted; `pass : 0 destroys`, `main : 1 destroy` |
| ✓   | a callee that knows its elements own                 | `s = [alloc 1, alloc 2]; n = firstOf(s);`                             | accepted; `firstOf : 1 destroy`                   |
| ✓   | a generic callee returns the literal it built        | `wrap(q) { return [q]; }` and `s = wrap(alloc 1); n = #s;`            | accepted                                          |
| ✓   | a generic callee returns a local holding its literal | `box(q) { var s; s = [q]; return s; }` and `p = alloc 1; s = box(p);` | accepted                                          |
| ✗   | owned elements                                       | `s = [alloc 1, alloc 2]; n = size(s);`                                | owned by value                                    |
| ✗   | nested sequences                                     | `t = [[1, 2], [3]]; n = size(t);`                                     | owned by value                                    |
| ✗   | a generic callee reuses what it placed in a literal  | `box(q) { var s; s = [q]; return q; }` and `p = alloc 1; r = box(p);` | generic formal reused                             |


---



# Lambda

## Types

**D3-R23.** `(x1, …, xn) => e` has the function type `([[x1]], …, [[xn]]) -> [[e]]`. Its formals and result are inferred, never written. A call to a lambda value is checked like any call: the argument count and types must match. `--ptype` lists each lambda under `Lambdas`, by its normalized text and position as `--psym` designates it (D2-R40), with its type, and lists its parameters under `Params for lambda`.

**Tests** — `semantic/D3LambdaTest.cpp` · ✗ `D3-R23 a lambda called against its type is rejected`

|     | Case                         | Input                            | Result                                                                                                       |
| --- | ---------------------------- | -------------------------------- | ------------------------------------------------------------------------------------------------------------ |
| ✓   | a lambda has a function type | the program below                | `(x) => (x + 1) @4:6 : (int) -> int`; `Params for lambda (x) => (x + 1) @4:6`; `x : int`; `g : (int) -> int` |
| ✗   | called with two arguments    | `g = (x) => x + 1; n = g(1, 2);` | type mismatch                                                                                                |
| ✗   | called with a sequence       | `g = (x) => x + 1; n = g([1]);`  | type mismatch                                                                                                |

```text
apply(f, v) { return f(v); }
main() { var g, i, acc; acc = 0;
  for (i : 0 .. 3) { acc = acc + i; }
  g = (x) => x + 1; return apply(g, 41) + acc; }
```

**D3-R24.** A lambda value has one type. Unlike a named function, which is instantiated afresh at each call, every call of a lambda value shares the lambda's type, so one lambda cannot be used at two different types.

**Tests** — `semantic/D3LambdaTest.cpp` · ✗ `D3-R24 a lambda used at two types is rejected`

|     | Case                               | Input                                     | Result        |
| --- | ---------------------------------- | ----------------------------------------- | ------------- |
| ✓   | a lambda used at one type          | `h = (x) => x; a = h(1); b = h(2);`       | accepted      |
| ✓   | a named function used at two types | `a = pass(1); t = pass([1]);`             | accepted      |
| ✗   | an int and a sequence              | `h = (x) => x; a = h(1); t = h([1]);`     | type mismatch |
| ✗   | an int and an owner                | `h = (x) => x; a = h(1); r = h(alloc 1);` | type mismatch |

**D3-R25.** Each use of a name in a lambda body is typed by the declaration it resolves to (D2-R37, D2-R39). A parameter that shadows a local of the enclosing function has its own type; the local keeps its type outside the lambda.

**Tests** — `semantic/D3LambdaTest.cpp` · ✗ `D3-R25 a lambda body that uses the outer name is typed by it`

|     | Case                                        | Input                                                                                                     | Result                                            |
| --- | ------------------------------------------- | --------------------------------------------------------------------------------------------------------- | ------------------------------------------------- |
| ✓   | a parameter shadows a local of another type | `x = [1]; g = (x) => x + 1; n = g(2);`                                                                    | accepted; `x : Seq(int)`, the parameter `x : int` |
| ✓   | a lambda parameter shadows a formal         | `keep2(p) { var g, n; g = (p) => pass(p); n = g(1); return p; }` and `p = alloc 1; r = keep2(p); x = *r;` | accepted                                          |
| ✗   | the outer name in the body                  | `x = [1]; g = (y) => x + 1;`                                                                              | type mismatch                                     |
| ✗   | the lambda's result in the outer name       | `x = [1]; g = (x) => x + 1; x = g(2);`                                                                    | type mismatch                                     |

**D3-R26.** A lambda is a function value: it may be passed wherever a function of its type is expected, including to a generic higher-order function such as `apply`, which accepts it with no change to its own definition.

**Tests** — `semantic/D3LambdaTest.cpp` · ✗ `D3-R26 a function argument of the wrong type is rejected`

|     | Case                                               | Input                                  | Result        |
| --- | -------------------------------------------------- | -------------------------------------- | ------------- |
| ✓   | a lambda passed to a higher-order function         | `g = (x) => x + 1; n = apply(g, 41);`  | accepted      |
| ✓   | a named function passed to a higher-order function | `n = apply(addone, 41);`               | accepted      |
| ✗   | a lambda with a sequence argument                  | `g = (x) => x + 1; n = apply(g, [1]);` | type mismatch |
| ✗   | an int as the function                             | `n = apply(5, 1);`                     | type mismatch |

## Ownership

**D3-R27.** A lambda value is Copy: it owns nothing, so assigning or passing it moves nothing. Its parameters are classified like a function's formals. Passing an owner to a lambda moves it to the lambda, which releases it when it returns unless it returns it. A lambda's body is checked on its own, as a function's is: an owned parameter may be moved at most once, a lambda may not return a borrow, as a function may not, and a lambda parameter that shadows a formal of the enclosing function is not that formal. A parameter whose type is still generic where the lambda is made (a lambda returned by a generic factory) may be an owner at some call that nothing judges later, so the body may use it at most once.

**Tests** — `semantic/D3LambdaTest.cpp` · ✗ `D3-R27 a sequence used after a lambda took it is rejected`

|     | Case                                               | Input                                                                               | Result                          |
| --- | -------------------------------------------------- | ----------------------------------------------------------------------------------- | ------------------------------- |
| ✓   | a lambda value is Copy                             | `g = (x) => x + 1; h = g; n = g(1) + h(2);`                                         | accepted; `local main.g : Copy` |
| ✓   | a lambda takes an owned argument                   | `g = (q) => #q; s = [1, 2]; n = g(s);`                                              | accepted; `main : 0 destroys`   |
| ✓   | a generic lambda parameter used once               | `make() { return (x) => [x]; }` and `g = make(); s = g(alloc 1); n = #s;`           | accepted                        |
| ✗   | used after the call                                | `g = (q) => #q; s = [1, 2]; n = g(s); x = s[0];`                                    | use after move                  |
| ✗   | passed twice                                       | `g = (q) => #q; s = [1, 2]; n = g(s); n = g(s);`                                    | use after move                  |
| ✗   | an owned parameter used twice                      | `g = (q) => [q, q]; p = alloc 1; s = g(p);`                                         | moved twice                     |
| ✗   | its borrowed argument kept                         | `deref(p) { return *p; }` and `p = alloc 1; g = (x) => x; r = g(&p); n = deref(p);` | returns a borrow                |
| ✗   | a shadowing parameter does not dispose of a formal | `ignore(p) { return (p) => pass(p); }` and `p = alloc 1; g = ignore(p);`            | generic formal not disposed of  |
| ✗   | a generic lambda parameter used twice              | `make() { return (x) => [x, x]; }` and `g = make(); p = alloc 1; s = g(p);`         | generic parameter reused        |
| ✗   | its borrowed argument kept through apply           | `deref(p) { return *p; }` and `g = (x) => x; r = apply(g, &p); n = deref(p);`       | returns a borrow                |

**D3-R28.** A lambda may capture a name of its enclosing function only if the captured value is Copy and contains no borrow. A lambda value is Copy and may be stored, copied, and called after the function that made it has moved or released an owner, so it cannot hold an owner or a borrow. A captured value is copied into the lambda when the lambda expression is evaluated, so the lambda never reads a local of a function that has already returned. A name that is captured is still an ordinary local of its function and may be reassigned afterwards; the lambda keeps the copy it took. A capture of a generic formal is judged at each call: the actual must be Copy and hold no borrow. A capture of an enclosing lambda's generic parameter has no call to judge it and is rejected.

**Tests** — `semantic/D3LambdaTest.cpp` · ✗ `D3-R28 a lambda that captures an owner or a borrow is rejected`

|     | Case                                                 | Input                                                                                | Result               |
| --- | ---------------------------------------------------- | ------------------------------------------------------------------------------------ | -------------------- |
| ✓   | a lambda captures a Copy local                       | `t = 1; g = (x) => x + t; n = g(1);`                                                 | accepted             |
| ✓   |                                                      | `s = [1, 2]; n = #s; g = (x) => x + n; m = g(1);`                                    | accepted             |
| ✓   | a generic capture of a Copy value                    | `make(x) { return (y) => x + y; }` and `g = make(5); n = g(1);`                      | accepted             |
| ✓   | curried lambdas capture Copy values                  | `make(p) { return (a) => (b) => a + b + p; }` and `g = make(1); h = g(2); n = h(3);` | accepted             |
| ✗   | an owned sequence                                    | `s = [1, 2]; g = (x) => x + #s;`                                                     | owned capture of `s` |
| ✗   | an owning reference                                  | `p = alloc 1; g = (x) => x + *p;`                                                    | owned capture of `p` |
| ✗   | a borrowed binder                                    | `s = [alloc 1]; for (e : &s) { g = (x) => x + readElem(e); }`                        | owned capture of `e` |
| ✗   | a generic capture of a borrow                        | `make(x) { return (y) => x; }` and `p = alloc 1; g = make(&p);`                      | owned capture        |
| ✗   | a capture of an enclosing lambda's generic parameter | `make(p) { return (p) => (x) => p; }` and `g = make(0); p = alloc 1; h = g(p);`      | owned capture        |

## Non-goals (deferred to later phases)

**D3-R29.** Whether a name in a lambda body is in scope is not a type question. It is decided by the symbol table, unchanged from Deliverable 2, before any type is inferred. How a lambda is laid out and called at run time is Deliverable 4.

**Tests** — `semantic/D3LambdaTest.cpp` · ✗ `D3-R29 a name not in scope inside a lambda is rejected`

|     | Case                              | Input                             | Result         |
| --- | --------------------------------- | --------------------------------- | -------------- |
| ✓   | a declared outer name is in scope | `t = 1; g = (x) => x + t;`        | accepted       |
| ✗   | an undeclared name                | `g = (x) => x + z;`               | undeclared `z` |
| ✗   | another lambda's parameter        | `f = (y) => y; g = (x) => x + y;` | undeclared `y` |


---



# Across constructs

## Control flow

**D3-R30.** Both `for` forms build a loop in the control-flow graph, as `while` does: a block whose terminator is the loop, with a true edge into the body and a false edge to the statement after the loop. `--pcfg=ascii` shows the loop's block with both edges. Nothing else in this deliverable reads the control-flow graph.

**Tests** — `semantic/D3AcrossTest.cpp` · ✗ `D3-R30 other statements do not build a for loop block`

|     | Case                                | Input                                 | Result                                                   |
| --- | ----------------------------------- | ------------------------------------- | -------------------------------------------------------- |
| ✓   | a range for is a loop in the CFG    | `for (i : 0 .. 3) { acc = acc + i; }` | a `for (i : 0 .. 3)` block with `true ->` and `false ->` |
| ✓   | a sequence for is a loop in the CFG | `for (e : &s) { acc = acc + e; }`     | a `for (e : &s)` block with `true ->` and `false ->`     |
| ✗   | a while loop                        | `while (acc > 3) { acc = acc - 1; }`  | a `while` block, no `for` block                          |
| ✗   | straight-line statements            | `acc = 1; acc = 2;`                   | no `for` block and no `true ->` edge                     |

## Ownership

**D3-R31.** A call through a function value is decided from the functions and lambdas that can flow to it. The call graph has a target for a lambda passed as an argument, and the lambda has an effect summary, so a sequence passed through `apply2` to a lambda moves exactly as it would to a named function.

**Tests** — `semantic/D3AcrossTest.cpp` · ✗ `D3-R31 a sequence used after a function value took it is rejected`

|     | Case                                                    | Input                                                    | Result                        |
| --- | ------------------------------------------------------- | -------------------------------------------------------- | ----------------------------- |
| ✓   | a lambda reached through a parameter takes its argument | `g = (q) => #q; s = [1, 2]; n = apply2(g, s);`           | accepted; `main : 0 destroys` |
| ✗   | a lambda target                                         | `g = (q) => #q; s = [1, 2]; n = apply2(g, s); x = s[0];` | use after move                |
| ✗   | a named function target                                 | `s = [1, 2]; n = apply2(size, s); x = s[0];`             | use after move                |

**D3-R32.** TOP programs keep their results. Every ownership rule above extends TOP's analyses; none replaces them, so a program without SOP constructs is typed, classified, moved, borrowed, and destroyed as before.

**Tests** — `semantic/D3AcrossTest.cpp` · ✗ `D3-R32 TOP ownership errors are still rejected`

|     | Case                                  | Input                         | Result                                                                                                                   |
| --- | ------------------------------------- | ----------------------------- | ------------------------------------------------------------------------------------------------------------------------ |
| ✓   | TOP programs keep their results       | the program below             | `local main.a : Own`; `size : 1 destroy`; `main : 0 destroys`; `[borrow] 8:11 &b -> approved; direct argument 0 of peek` |
| ✗   | use after move of an owning reference | `p = alloc 1; r = p; x = *p;` | use after move                                                                                                           |
| ✗   | an owned alloc payload                | `p = alloc 1; r = alloc p;`   | `alloc payload must not be an owned value`                                                                               |

```text
keep(p) { return p; }
size(q) { var v; v = *q; return v; }
peek(r) { return **r; }
main() {
  var a, b, n, m;
  a = alloc 5;
  b = keep(a);
  m = peek(&b);
  n = size(b);
  return n + m;
}
```

## Non-goals (deferred to later phases)

**D3-R33.** The semantics checks types and ownership only. It does not check that an index is within bounds, that a slice's bounds are ordered, or that a range's step is non-zero: those are run-time properties, checked or not by Deliverable 4.

**Tests** — `semantic/D3AcrossTest.cpp` · ✗ `D3-R33 type errors in the same positions are still rejected`

|     | Case                                | Input                                | Result        |
| --- | ----------------------------------- | ------------------------------------ | ------------- |
| ✓   | run-time properties are not checked | `s = [1, 2, 3]; x = s[5];`           | accepted      |
| ✓   |                                     | `s = [1, 2, 3]; u = s[2:1];`         | accepted      |
| ✓   |                                     | `for (i : 0 .. 3 by 0) { acc = i; }` | accepted      |
| ✗   | a sequence index                    | `s = [1]; x = s[[0]];`               | type mismatch |
| ✗   | a sequence bound                    | `s = [1]; u = s[0:[1]];`             | type mismatch |


---



# Invariant map

Each invariant SOP's semantics guarantees, and the pass that enforces it. **Changed** says whether this deliverable modifies that pass. An unchanged pass enforces a new construct's invariant because the invariant is stated over something the pass already understands: an Own variable, a call, a type, or a name.

| Invariant                                                                              | Enforced by                                                                                                                                                                                    | Changed                                                        | Requirements                       |
| -------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------- | ---------------------------------- |
| Every name resolves to one declaration in scope                                        | symbol table (`LocalNameCollector`)                                                                                                                                                            | no                                                             | R29                                |
| Every expression has one type; operands have the types their operators need            | type inference: the `Seq` type and new constraint rules; unchanged unifier                                                                                                                     | rules and one type                                             | R1, R6, R9, R11, R13, R15, R23–R26 |
| Every sequence value's element type is decided                                         | ownership type rules (`checkEmptyLiterals`), right after inference                                                                                                                             | yes                                                            | R2                                 |
| A loop binder is the element or a borrow of it, by the element's class                 | type inference: binder decision after each function's round; a generic binder kept by value judged at each call (borrow checker, effect summaries)                                             | yes                                                            | R16                                |
| Every loop is a cycle in the control-flow graph                                        | CFG builder                                                                                                                                                                                    | yes                                                            | R30                                |
| Every sequence is an owner                                                             | ownership classifier                                                                                                                                                                           | yes                                                            | R3                                 |
| No owner is used after it moved, assigned over while live, or left differing at a join | move analysis (each lambda body checked on its own; a generic lambda parameter used at most once); call effects from the effect summaries                                                      | yes (literal elements move; lambda bodies analysed separately) | R4, R12, R21, R27                  |
| A loop iteration leaves every owner as it found it                                     | move analysis: loop invariant, extended to `for`                                                                                                                                               | yes                                                            | R14                                |
| A borrowed owner outlives its borrow (call or loop)                                    | move analysis: held borrows, loop borrows, `&s[i]` borrows `s`                                                                                                                                 | yes                                                            | R8, R17                            |
| A borrow appears only as a call argument or a `for` iterable                           | borrow checker (`check`, `checkPositions`)                                                                                                                                                     | yes                                                            | R17                                |
| No owner is taken out of a sequence or a borrow by value                               | borrow checker (`checkPositions`); effect summaries judge a generic element at each call                                                                                                       | yes                                                            | R7, R20                            |
| A borrowed binder is never stored                                                      | borrow checker (`checkPositions`): not stored, not returned through a call, not used after its loop                                                                                            | yes                                                            | R18                                |
| No slice duplicates an owner                                                           | borrow checker (`checkPositions`); effect summaries for a generic element                                                                                                                      | yes                                                            | R10                                |
| A lambda holds no owner and no borrow                                                  | ownership type rules (`checkCaptures`); a generic capture judged at each call (effect summaries)                                                                                               | yes                                                            | R28                                |
| No function or lambda returns a borrow                                                 | ownership type rules (`checkBorrowComponents`), extended to lambda results                                                                                                                     | yes                                                            | R27                                |
| Every callee that receives an owner can release all of it                              | effect summaries: per-call requirement; the body walk treats `for` as a loop and a literal as a hand-off (disposed of when it, or a local holding it, is returned), and stops at lambda bodies | yes                                                            | R22                                |
| A call through a function value consumes what its targets consume                      | effect summaries: call effects (a call with no named target reaches a lambda, which takes every owned actual)                                                                                  | yes                                                            | R27, R31                           |
| Every named owner is released exactly once, where it goes out of scope                 | move analysis (plan) + destruction pass                                                                                                                                                        | move analysis only                                             | R5, R12                            |
| A recursive function type never reaches the ownership analyses                         | ownership type rules                                                                                                                                                                           | no                                                             | —                                  |


---



# Traceability matrix

One row per requirement: where its tests live, how many positive tests it has, and how many cases its negative test covers. The checker keeps this table in step with the requirements and the test sources.

| Req    | Construct · section                             | File (`test/unit/`)            | ✓ tests | ✗ cases |
| ------ | ----------------------------------------------- | ------------------------------ | ------- | ------- |
| D3-R1  | Sequence literal · Types                        | `semantic/D3TypesTest.cpp`     | 1       | 2       |
| D3-R2  | Sequence literal · Types                        | `semantic/D3TypesTest.cpp`     | 2       | 2       |
| D3-R3  | Sequence literal · Ownership                    | `semantic/D3OwnershipTest.cpp` | 1       | 2       |
| D3-R4  | Sequence literal · Ownership                    | `semantic/D3OwnershipTest.cpp` | 1       | 3       |
| D3-R5  | Sequence literal · Destruction                  | `semantic/D3OwnershipTest.cpp` | 1       | 3       |
| D3-R6  | Index · Types                                   | `semantic/D3TypesTest.cpp`     | 2       | 2       |
| D3-R7  | Index · Ownership                               | `semantic/D3OwnershipTest.cpp` | 2       | 4       |
| D3-R8  | Index · Borrows                                 | `semantic/D3BorrowTest.cpp`    | 1       | 2       |
| D3-R9  | Slice · Types                                   | `semantic/D3TypesTest.cpp`     | 1       | 2       |
| D3-R10 | Slice · Ownership                               | `semantic/D3OwnershipTest.cpp` | 1       | 3       |
| D3-R11 | Length · Types                                  | `semantic/D3TypesTest.cpp`     | 2       | 2       |
| D3-R12 | Length · Ownership                              | `semantic/D3OwnershipTest.cpp` | 2       | 2       |
| D3-R13 | Numeric-range `for` · Types                     | `semantic/D3TypesTest.cpp`     | 1       | 3       |
| D3-R14 | Numeric-range `for` · Ownership                 | `semantic/D3OwnershipTest.cpp` | 1       | 4       |
| D3-R15 | Sequence `for` · Types                          | `semantic/D3TypesTest.cpp`     | 2       | 2       |
| D3-R16 | Sequence `for` · Types                          | `semantic/D3TypesTest.cpp`     | 3       | 4       |
| D3-R17 | Sequence `for` · Borrows                        | `semantic/D3BorrowTest.cpp`    | 2       | 2       |
| D3-R18 | Sequence `for` · Borrows                        | `semantic/D3BorrowTest.cpp`    | 4       | 5       |
| D3-R19 | Reading through a borrowed sequence · Borrows   | `semantic/D3BorrowTest.cpp`    | 1       | 2       |
| D3-R20 | Reading through a borrowed sequence · Ownership | `semantic/D3BorrowTest.cpp`    | 1       | 2       |
| D3-R21 | Passing a sequence · Ownership                  | `semantic/D3OwnershipTest.cpp` | 2       | 2       |
| D3-R22 | Passing a sequence · Ownership                  | `semantic/D3OwnershipTest.cpp` | 6       | 3       |
| D3-R23 | Lambda · Types                                  | `semantic/D3LambdaTest.cpp`    | 1       | 2       |
| D3-R24 | Lambda · Types                                  | `semantic/D3LambdaTest.cpp`    | 2       | 2       |
| D3-R25 | Lambda · Types                                  | `semantic/D3LambdaTest.cpp`    | 2       | 2       |
| D3-R26 | Lambda · Types                                  | `semantic/D3LambdaTest.cpp`    | 2       | 2       |
| D3-R27 | Lambda · Ownership                              | `semantic/D3LambdaTest.cpp`    | 3       | 7       |
| D3-R28 | Lambda · Ownership                              | `semantic/D3LambdaTest.cpp`    | 3       | 5       |
| D3-R29 | Lambda · Non-goals                              | `semantic/D3LambdaTest.cpp`    | 1       | 2       |
| D3-R30 | Across constructs · Control flow                | `semantic/D3AcrossTest.cpp`    | 2       | 2       |
| D3-R31 | Across constructs · Ownership                   | `semantic/D3AcrossTest.cpp`    | 1       | 2       |
| D3-R32 | Across constructs · Ownership                   | `semantic/D3AcrossTest.cpp`    | 1       | 2       |
| D3-R33 | Across constructs · Non-goals                   | `semantic/D3AcrossTest.cpp`    | 1       | 2       |


---



# Considered and rejected

These are alternatives we looked at and dropped. They are not requirements.

**A slice as a borrowed view of its sequence.** Cheap, since nothing is copied. But a slice is stored in variables (`u = s[0:2]`), and a borrow may only be a call argument or a `for` iterable, so a view could not be named at all. A view would also observe changes made through `&s[i]`. A slice is a new owner of copied elements (D3-R10), which is why it gets its own destroy and why it is undefined for owned elements.

**Sequences as Copy when their elements are Copy.** Mirrors the intuition that `[1, 2, 3]` is "just ints". But every sequence is a heap allocation that someone must release, whatever it holds, exactly as a sum value's box is. Classifying by element would leak every `Seq(int)` (D3-R3).

**An element type of `Seq(α)` that stays a variable.** Accepting `s = []` in `main` with an undecided element type would leave code generation unable to lay out or release the elements. A variable is accepted only where a call decides it (D3-R2).

**Iterating an owned sequence directly.** `for (e : s)` could move `s` into the loop and release it afterwards. It would make `s` unusable after the loop for no gain over `for (e : &s)`, and moving each owned element into `e` would need the loop to release `e` every iteration. Iteration requires a borrow (D3-R15).

**The element itself as the binder over owned elements.** Simpler types, but each iteration would then hold a second owner of an element the sequence still owns. A borrow of the element keeps one owner (D3-R16).

**Lambdas lifted to top-level functions.** Gives every lambda a node in the call graph and a summary for free. Rejected in Deliverable 2 because lifting must decide what each capture becomes; D3-R28 now settles that, but `--ptype` and `--psym` must still designate a lambda by its source rather than a synthesized name, and the call graph and summaries can be taught about lambdas directly (D3-R31).

**Captures of owners, moved or borrowed into the lambda.** See the design note, SOLUTION-D3.md. Rejected in favor of Copy-only captures (D3-R28).

**Generic lambdas.** Instantiating a lambda's type at each call, as a named function's is, would need the lambda to be generalized where it is defined and its uses tracked through variables. A lambda value has one type (D3-R24).
