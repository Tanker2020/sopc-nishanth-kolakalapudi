
| Deliverable 2           | CS 4620                     |
| ----------------------- | --------------------------- |
| AST, Symbols & Printing | Course Project · pillar (a) |


# SOP Front-End Requirements

These are the front-end requirements for SOP's new constructs. Every construct has the same five sections: the AST it builds, how it prints, the names it declares or uses, what weeding decides, and what it leaves to later phases. Each requirement is one testable rule, followed by the tests that prove it.

This document replaces REQUIREMENTS1 **R38**: every program REQUIREMENTS1 accepts must now also build an AST.


| Construct                                 | AST     | Printing | Symbols | Weeding | Non-goals |
| ----------------------------------------- | ------- | -------- | ------- | ------- | --------- |
| [Sequence literal](#sequence-literal)     | R1      | R2       | R3      | R4      | R5        |
| [Index](#index)                           | R6      | R7       | R8      | R9–R10  | R11       |
| [Slice](#slice)                           | R12     | R13      | R14     | R15     | R16       |
| [Length](#length)                         | R17     | R18      | R19     | R20     | R21       |
| [Numeric-range `for`](#numeric-range-for) | R22     | R23      | R24–R25 | R26     | R27       |
| [Sequence `for`](#sequence-for)           | R28     | R29      | R30–R31 | R32     | R33       |
| [Lambda](#lambda)                         | R34     | R35–R36  | R37–R40 | R41     | R42       |
| [Across constructs](#across-constructs)   | R43–R45 | R46–R47  | R48     | —       | R49–R51   |

[Conventions](#conventions) · [Traceability matrix](#traceability-matrix) · [Considered and rejected](#considered-and-rejected)


---



# Conventions

These define terms used below. They are not requirements.

**Front end.** The phases this deliverable owns: AST construction, `--psource`, `--past`, symbol processing (`--psym`), and weeding (assignability, borrow positions, and TOP's existing sum-type checks). Parsing is Deliverable 1's. Its only change here is two labels on the slice bounds (`lo=expr? ':' hi=expr?`), which name the bounds for the AST builder without changing what parses or the shape of the parse tree; see [Considered and rejected](#considered-and-rejected). A program **passes the front end** when all of these phases complete without an error.

**Examples.** Code is a statement inside `main` unless it shows a whole program. Every name it uses is declared (`f` and `read` are functions, the rest are `main`'s `var` locals) except `z`, which is never declared.

**Locations.** Lines are 1-based and columns 0-based, as in TOP.

**Diagnostics.** Results use these short names for TOP's existing messages. `<expr>` is printed as `--psource` prints it.

| Short name       | Full message                                                                         |
| ---------------- | ------------------------------------------------------------------------------------ |
| Assignment error | `Assignment error on line L: <target> not an l-value`                                |
| Address-of error | `Address of error on line L: <borrowed expr> not an l-value`                         |
| Borrow error     | `Borrow error on line L: borrow expression must be an immediate function argument …` |
| undeclared `n`   | `Symbol error line L in column C: n undeclared in function main`, at `n`'s token     |

**Tests.** Every requirement ends with a **Tests** line and a table.

- The **Tests** line names the test file and the requirement's one negative test.
- A ✓ row is a positive test: an input the front end accepts and what it produces. **Case** is the test's name. A row with an empty **Case** continues the test above it.
- A ✗ row is one case of the negative test: a nearby input where the rule does not apply, and what the front end does instead. **Case** is the Catch2 `SECTION` name.
- For a non-goal, ✓ rows are inputs a later phase will reject, and ✗ rows are nearby errors the front end still catches.
- The full test name is `SOP Front End: D2-Rn <case>`, tagged `[D2-Rn]` and `[pos]` or `[neg]`. Run one requirement with `"[D2-Rn]"` and one case with `-c "<case>"`.
- `test/unit/check_traceability.py`, run by `ctest`, fails if this document and the tests disagree.


---



# Sequence literal

## AST structure

**D2-R1.** `[e1, …, en]` (n ≥ 0) builds one sequence-literal node that owns its n elements in source order. `[]` is a literal with zero elements. A nested literal is an element; it is not flattened. The node can be built directly and read back.

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R1 no literal is built for its neighbors`

|     | Case                                      | Input                   | Result                        |
| --- | ----------------------------------------- | ----------------------- | ----------------------------- |
| ✓   | literal owns its elements in source order | `s = [1, 2*2, 3];`      | elements `1`, `2 * 2`, `3`    |
| ✓   |                                           | `s = [];`               | zero elements, no children    |
| ✓   |                                           | `t = [[1, 42], [3]];`   | two elements, both literals   |
| ✓   | literal constructed directly reads back   | built from two elements | returns the same two elements |
| ✗   | a parenthesized expression                | `s = (1);`              | a number, not a literal       |
| ✗   | an index                                  | `s = t[0];`             | an index, not a literal       |

## Printing

**D2-R2.** A literal prints `[`, its elements separated by `, `, then `]`. `[]` prints `[]`. Each element prints by its own rule.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R2 literal does not print like its neighbors`

|     | Case                       | Input                 | Result                           |
| --- | -------------------------- | --------------------- | -------------------------------- |
| ✓   | literal prints normalized  | `s = [1, 2*2, 3];`    | `s = [1, (2 * 2), 3];`           |
| ✓   |                            | `s = [];`             | `s = [];`                        |
| ✓   |                            | `t = [[1, 42], [3]];` | `t = [[1, 42], [3]];`            |
| ✗   | a parenthesized expression | `s = (1);`            | `s = 1;`, not `s = [1];`         |
| ✗   | an index                   | `s = t[0];`           | `s = t[0];`, no literal brackets |

## Symbols

**D2-R3.** A literal declares no names and opens no scope. Every name in its elements resolves as in TOP.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R3 undeclared name in a literal is rejected`

|     | Case                                | Input                  | Result                                                          |
| --- | ----------------------------------- | ---------------------- | --------------------------------------------------------------- |
| ✓   | literal element names resolve       | `x = [a, [b], i + c];` | `a`, `b`, `c`, `i` resolve to `main`'s locals; locals unchanged |
| ✗   | an undeclared element               | `x = [z];`             | undeclared `z`                                                  |
| ✗   | an undeclared nested element        | `x = [[z]];`           | undeclared `z`                                                  |
| ✗   | an undeclared name in a sum element | `x = [1, a + z];`      | undeclared `z`                                                  |

## Weeding

**D2-R4.** A literal is neither an assignment target nor a borrow target. It may appear in any read position.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R4 literal as a target is rejected`

|     | Case                                        | Input                         | Result           |
| --- | ------------------------------------------- | ----------------------------- | ---------------- |
| ✓   | literal in read positions accepted          | `s = [1, 2, 3];`              | passes           |
| ✓   |                                             | `r = read([1, 2, 3]);`        | passes           |
| ✓   |                                             | `x = [1, 2][0];`              | passes           |
| ✓   |                                             | `for (e : [1, 2]) { x = e; }` | passes           |
| ✗   | an assigned literal                         | `[1] = x;`                    | Assignment error |
| ✗   | an assigned empty literal                   | `[] = x;`                     | Assignment error |
| ✗   | a borrowed literal                          | `r = read(&[1, 2, 3]);`       | Address-of error |
| ✗   | a borrowed empty literal                    | `r = read(&[]);`              | Address-of error |
| ✗   | a borrowed literal as the iterated sequence | `for (e : &[1]) { x = e; }`   | Address-of error |

## Non-goals (deferred to later phases)

**D2-R5.** The front end accepts literals whose elements have mixed or non-sequence types. Element typing is Deliverable 3.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R5 mixed literal is still weeded`

|     | Case                                | Input                | Result                     |
| --- | ----------------------------------- | -------------------- | -------------------------- |
| ✓   | mixed-type literal passes front end | `s = [1, f, [2]];`   | passes (`f` is a function) |
| ✓   |                                     | `s = [s, 1];`        | passes                     |
| ✗   | a borrow as an element              | `s = [&x];`          | Borrow error               |
| ✗   | an assigned mixed literal           | `[1, f] = x;`        | Assignment error           |
| ✗   | a borrowed mixed literal            | `r = read(&[1, f]);` | Address-of error           |


---



# Index

## AST structure

**D2-R6.** `e1[e2]` builds one index node with two required children: base, then index. Chains nest left: the base of `s[0][1]` is the index `s[0]`. An index is a different node kind from a slice. The node can be built directly and read back.

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R6 no index is built for its neighbors`

|     | Case                                  | Input               | Result                             |
| --- | ------------------------------------- | ------------------- | ---------------------------------- |
| ✓   | index owns base and index             | `x = s[i + 1];`     | base `s`, index `i + 1`            |
| ✓   |                                       | `x = s[0][1];`      | the outer base is the index `s[0]` |
| ✓   | index constructed directly reads back | built from `s`, `0` | returns `s` and `0`                |
| ✗   | a slice with both bounds              | `s[0:1]`            | a slice                            |
| ✗   | a slice with no bounds                | `s[:]`              | a slice                            |
| ✗   | a sequence literal                    | `[0]`               | a literal                          |
| ✗   | a call                                | `s(0)`              | a call                             |

## Printing

**D2-R7.** An index prints its base, `[`, its index, then `]`.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R7 index does not print like its neighbors`

|     | Case                          | Input           | Result                             |
| --- | ----------------------------- | --------------- | ---------------------------------- |
| ✓   | index prints normalized       | `x = s[i + 1];` | `x = s[(i + 1)];`                  |
| ✓   |                               | `x = s[0][1];`  | `x = s[0][1];`                     |
| ✓   |                               | `x = f(s)[1];`  | `x = f(s)[1];`                     |
| ✗   | a call with an index argument | `x = f(s[1]);`  | `x = f(s[1]);`, not `x = f(s)[1];` |
| ✗   | a slice with a missing end    | `x = s[0:];`    | not `x = s[0];`                    |

## Symbols

**D2-R8.** An index declares no names and opens no scope. Every name in its base and index resolves as in TOP.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R8 undeclared name in an index is rejected`

|     | Case                      | Input              | Result                                                          |
| --- | ------------------------- | ------------------ | --------------------------------------------------------------- |
| ✓   | index names resolve       | `x = s[i][a + b];` | `s`, `i`, `a`, `b` resolve to `main`'s locals; locals unchanged |
| ✗   | an undeclared base        | `x = z[0];`        | undeclared `z`                                                  |
| ✗   | an undeclared index       | `x = s[z];`        | undeclared `z`                                                  |
| ✗   | an undeclared inner index | `x = s[0][z];`     | undeclared `z`                                                  |

## Weeding

**D2-R9.** An index is never an assignment target. Assignment targets stay TOP's: a variable or a dereference.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R9 index as assignment target is rejected`

|     | Case                                | Input          | Result           |
| --- | ----------------------------------- | -------------- | ---------------- |
| ✓   | index as assignment source accepted | `x = s[0];`    | passes           |
| ✓   |                                     | `*p = s[0];`   | passes           |
| ✓   |                                     | `x = s[0][1];` | passes           |
| ✗   | an element                          | `s[0] = x;`    | Assignment error |
| ✗   | an element of an element            | `s[0][1] = x;` | Assignment error |
| ✗   | an element at a variable index      | `s[i] = x;`    | Assignment error |
| ✗   | an element through a pointer        | `(*p)[0] = x;` | Assignment error |
| ✗   | an element of a call result         | `f(s)[0] = x;` | Assignment error |

**D2-R10.** An index is a borrow target exactly when its base is a *place*: a variable, a dereference, or an index that is itself a borrow target. An index of a call result, literal, slice, length, or lambda is a slot in a temporary value, so it is not a borrow target.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R10 borrow of an element of a temporary is rejected`

|     | Case                                      | Input                       | Result           |
| --- | ----------------------------------------- | --------------------------- | ---------------- |
| ✓   | borrow of an element of a place accepted  | `r = read(&s[0]);`          | passes           |
| ✓   |                                           | `r = read(&s[0][1]);`       | passes           |
| ✓   |                                           | `r = read(&(*p)[0]);`       | passes           |
| ✓   |                                           | `r = read(&s[i]);`          | passes           |
| ✗   | an element of a call result               | `r = read(&f(s)[0]);`       | Address-of error |
| ✗   | an element of a literal                   | `r = read(&[1, 2][0]);`     | Address-of error |
| ✗   | an element of a slice                     | `r = read(&s[1:3][0]);`     | Address-of error |
| ✗   | an element of a length                    | `r = read(&(#s)[0]);`       | Address-of error |
| ✗   | an element of a lambda                    | `r = read(&((y) => y)[0]);` | Address-of error |
| ✗   | an element of an element of a call result | `r = read(&f(s)[0][1]);`    | Address-of error |

## Non-goals (deferred to later phases)

**D2-R11.** Weeding decides borrowability from shape alone. Whether the base owns its sequence or is itself a borrow is Deliverable 3, because ownership is known only after type inference. The index's type and bounds are not checked either.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R11 index is still checked for shape`

|     | Case                                      | Input                                        | Result                             |
| --- | ----------------------------------------- | -------------------------------------------- | ---------------------------------- |
| ✓   | ownership and typing of index not checked | `g(s) { var r; r = read(&s[0]); return r; }` | passes, though `s` may be a borrow |
| ✓   |                                           | `x = 5[0];`                                  | passes                             |
| ✓   |                                           | `x = s[f];`                                  | passes                             |
| ✗   | an element of a number assigned to        | `5[0] = x;`                                  | Assignment error                   |
| ✗   | an element of a number borrowed           | `r = read(&5[0]);`                           | Address-of error                   |


---



# Slice

## AST structure

**D2-R12.** `e[start?:end?]` builds one slice node with a required base and an optional start and end. An omitted bound is absent (null), never a placeholder expression. `s[:]` has neither bound and is still a slice, not an index. The node can be built directly with any combination of bounds.

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R12 no slice is built for its neighbors`

|     | Case                                  | Input                   | Result                                  |
| --- | ------------------------------------- | ----------------------- | --------------------------------------- |
| ✓   | slice owns base and optional bounds   | `s[lo:hi]`              | start and end present                   |
| ✓   |                                       | `s[i+1:]`               | end null                                |
| ✓   |                                       | `s[:hi]`                | start null                              |
| ✓   |                                       | `s[:]`                  | both null                               |
| ✓   | slice constructed directly reads back | built with a null start | returns a null start, the base, the end |
| ✗   | an index                              | `s[0]`                  | an index                                |
| ✗   | the bare base                         | `s`                     | a variable                              |

## Printing

**D2-R13.** A slice prints its base, `[`, the start or nothing, `:`, the end or nothing, then `]`. The colon always prints.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R13 slice does not print like its neighbors`

|     | Case                             | Input      | Result             |
| --- | -------------------------------- | ---------- | ------------------ |
| ✓   | slice prints with missing bounds | `s[lo:hi]` | `s[lo:hi]`         |
| ✓   |                                  | `s[i+1:]`  | `s[(i + 1):]`      |
| ✓   |                                  | `s[:hi]`   | `s[:hi]`           |
| ✓   |                                  | `s[:]`     | `s[:]`             |
| ✗   | an index                         | `s[0]`     | not `s[0:]`        |
| ✗   | a sequence literal               | `x = [0];` | `x = [0];`, no `:` |

## Symbols

**D2-R14.** A slice declares no names and opens no scope. Every name in its base and present bounds resolves as in TOP.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R14 undeclared name in a slice is rejected`

|     | Case                | Input         | Result                                                     |
| --- | ------------------- | ------------- | ---------------------------------------------------------- |
| ✓   | slice names resolve | `x = s[a:b];` | `s`, `a`, `b` resolve to `main`'s locals; locals unchanged |
| ✓   |                     | `x = s[i:];`  | `i` resolves to `main`'s local                             |
| ✓   |                     | `x = s[:c];`  | `c` resolves to `main`'s local                             |
| ✗   | an undeclared base  | `x = z[1:];`  | undeclared `z`                                             |
| ✗   | an undeclared start | `x = s[z:];`  | undeclared `z`                                             |
| ✗   | an undeclared end   | `x = s[:z];`  | undeclared `z`                                             |

## Weeding

**D2-R15.** A slice is neither an assignment target nor a borrow target. It makes a new sequence; it does not name existing storage.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R15 slice as a target is rejected`

|     | Case                                      | Input                         | Result           |
| --- | ----------------------------------------- | ----------------------------- | ---------------- |
| ✓   | slice in read positions accepted          | `x = s[1:3];`                 | passes           |
| ✓   |                                           | `r = read(s[1:3]);`           | passes           |
| ✓   |                                           | `for (e : s[1:]) { x = e; }`  | passes           |
| ✗   | an assigned slice                         | `s[1:3] = x;`                 | Assignment error |
| ✗   | an assigned slice with no bounds          | `s[:] = x;`                   | Assignment error |
| ✗   | a borrowed slice                          | `r = read(&s[1:3]);`          | Address-of error |
| ✗   | a borrowed slice with a missing bound     | `r = read(&s[1:]);`           | Address-of error |
| ✗   | a borrowed slice as the iterated sequence | `for (e : &s[1:]) { x = e; }` | Address-of error |

## Non-goals (deferred to later phases)

**D2-R16.** The front end does not check that bounds are integers, in range, or ordered, and gives no meaning to whether a slice copies or shares its elements.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R16 slice is still checked for shape`

|     | Case                         | Input                | Result           |
| --- | ---------------------------- | -------------------- | ---------------- |
| ✓   | slice bounds not checked     | `x = s[5:1];`        | passes           |
| ✓   |                              | `x = s[f:g];`        | passes           |
| ✓   |                              | `x = 5[1:2];`        | passes           |
| ✗   | a reversed slice borrowed    | `r = read(&s[5:1]);` | Address-of error |
| ✗   | a reversed slice assigned to | `s[5:1] = x;`        | Assignment error |


---



# Length

## AST structure

**D2-R17.** `#e` builds one length node with one required operand. The node can be built directly and read back.

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R17 no length is built for its neighbors`

|     | Case                                   | Input          | Result                          |
| --- | -------------------------------------- | -------------- | ------------------------------- |
| ✓   | length owns its operand                | `#s`           | operand `s`                     |
| ✓   |                                        | `#s[0]`        | operand is the index `s[0]`     |
| ✓   |                                        | `#(s[1:3])`    | operand is the slice `s[1:3]`   |
| ✓   | length constructed directly reads back | built from `s` | returns `s`                     |
| ✗   | a parenthesized length under an index  | `(#s)[0]`      | an index whose base is a length |
| ✗   | a dereference                          | `*s`           | a dereference                   |
| ✗   | a borrow                               | `&s`           | a borrow                        |

## Printing

**D2-R18.** A length prints `#` followed by its operand.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R18 length does not print like its neighbors`

|     | Case                     | Input       | Result                     |
| --- | ------------------------ | ----------- | -------------------------- |
| ✓   | length prints normalized | `#s`        | `#s`                       |
| ✓   |                          | `#(s[1:3])` | `#s[1:3]`                  |
| ✓   |                          | `##s`       | `##s`                      |
| ✗   | a length added to one    | `#s + 1`    | `(#s + 1)`, not `#(s + 1)` |
| ✗   | a dereference            | `*s`        | not `#s`                   |

## Symbols

**D2-R19.** A length declares no names and opens no scope. Every name in its operand resolves as in TOP.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R19 undeclared name in a length is rejected`

|     | Case                                     | Input             | Result                                                     |
| --- | ---------------------------------------- | ----------------- | ---------------------------------------------------------- |
| ✓   | length operand names resolve             | `x = #s + #a[i];` | `s`, `a`, `i` resolve to `main`'s locals; locals unchanged |
| ✗   | an undeclared operand                    | `x = #z;`         | undeclared `z`                                             |
| ✗   | an undeclared operand of a nested length | `x = ##z;`        | undeclared `z`                                             |
| ✗   | an undeclared operand in a sum           | `x = #a + #z;`    | undeclared `z`                                             |

## Weeding

**D2-R20.** A length is neither an assignment target nor a borrow target. It is a new integer, not storage.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R20 length as a target is rejected`

|     | Case                                       | Input                      | Result           |
| --- | ------------------------------------------ | -------------------------- | ---------------- |
| ✓   | length in read positions accepted          | `x = #s;`                  | passes           |
| ✓   |                                            | `r = read(#s);`            | passes           |
| ✓   |                                            | `x = #s + 1;`              | passes           |
| ✗   | an assigned length                         | `#s = x;`                  | Assignment error |
| ✗   | an assigned length of an element           | `#s[0] = x;`               | Assignment error |
| ✗   | a borrowed length                          | `r = read(&#s);`           | Address-of error |
| ✗   | a borrowed length of a length              | `r = read(&##s);`          | Address-of error |
| ✗   | a borrowed length as the iterated sequence | `for (e : &#s) { x = e; }` | Address-of error |

## Non-goals (deferred to later phases)

**D2-R21.** The front end accepts a length of any expression, including non-sequences. Operand typing is Deliverable 3.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R21 length is still checked for shape`

|     | Case                             | Input            | Result           |
| --- | -------------------------------- | ---------------- | ---------------- |
| ✓   | length operand type not checked  | `x = #1;`        | passes           |
| ✓   |                                  | `x = #f;`        | passes           |
| ✓   |                                  | `x = ##s;`       | passes           |
| ✗   | a length of a number assigned to | `#1 = x;`        | Assignment error |
| ✗   | a length of a function borrowed  | `r = read(&#f);` | Address-of error |


---



# Numeric-range `for`

## AST structure

**D2-R22.** `for (i : lo .. hi by step) body` builds one range-for node; it is not rewritten into `while`. Its children, in order: binder, low, high, optional step, body. The binder is a variable expression (a use, not a declaration). A missing `by` gives a null step. The node can be built directly and read back.

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R22 no range-for is built for its neighbors`

|     | Case                                       | Input                                    | Result                                                      |
| --- | ------------------------------------------ | ---------------------------------------- | ----------------------------------------------------------- |
| ✓   | range-for owns binder bounds step and body | `for (i : lo .. hi by 2*f()) { x = i; }` | binder `i`, low `lo`, high `hi`, step `2 * f()`, block body |
| ✓   |                                            | `for (i : lo .. hi) { x = i; }`          | step null                                                   |
| ✓   |                                            | `for (i : 1 .. 5) x = i;`                | body is an assignment                                       |
| ✓   | range-for constructed directly reads back  | built from its five parts                | returns them                                                |
| ✗   | a sequence for                             | `for (e : s) { x = e; }`                 | a sequence-for                                              |
| ✗   | a while loop                               | `while (x > 0) { x = x - 1; }`           | a while statement                                           |

## Printing

**D2-R23.** A range-for prints `for (`, binder, ` : `, low, ` .. `, high, then ` by ` and the step only when there is a step, then `)`. The body follows on the next line, one level deeper, laid out as a `while` body.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R23 range-for does not print like its neighbors`

|     | Case                     | Input                                    | Result                                 |
| --- | ------------------------ | ---------------------------------------- | -------------------------------------- |
| ✓   | range-for prints with by | `for (i : lo .. hi by 2*f()) { x = i; }` | the listing below                      |
| ✗   | a range-for without by   | `for (i : lo .. hi) { x = i; }`          | header `for (i : lo .. hi)`, no ` by ` |
| ✗   | a sequence for           | `for (e : s) { x = e; }`                 | no ` .. `                              |

```text
for (i : lo .. hi by (2 * f()))
  {
    x = i;
  }
```

## Symbols

**D2-R24.** The binder declares no name and opens no scope. It must name a `var` local or a parameter of the enclosing function, and it resolves to that declaration. The function's `--psym` locals are the same with or without the loop. A binder that names a function is rejected with `Symbol error line L in column C: <name> is a function, not a loop binder`, at the binder.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R24 range binder that is not a local of its function is rejected`

|     | Case                                 | Input                                                        | Result                                      |
| --- | ------------------------------------ | ------------------------------------------------------------ | ------------------------------------------- |
| ✓   | range binder resolves to a var local | `main() { var i, x; for (i : 1 .. 3) { x = i; } return x; }` | binder resolves to `var i`; locals `{i, x}` |
| ✓   | range binder resolves to a parameter | `h(k) { var x; for (k : 1 .. 3) { x = k; } return x; }`      | binder resolves to parameter `k`            |
| ✗   | an undeclared binder                 | `for (i : 1 .. 3) { x = i; }` with no `var i`                | undeclared `i`                              |
| ✗   | a function name                      | `for (main : 1 .. 3) { x = 1; }`                             | `main is a function, not a loop binder`     |
| ✗   | a local of another function          | `i` declared by `var` only in another function               | undeclared `i`                              |
| ✗   | a lambda parameter                   | `f = (i) => i; for (i : 1 .. 3) { x = i; }`                  | undeclared `i`                              |

**D2-R25.** Every name in the low, high, and step expressions and in the body resolves as in TOP.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R25 undeclared name in a range-for is rejected`

|     | Case                                | Input                                 | Result                                                                    |
| --- | ----------------------------------- | ------------------------------------- | ------------------------------------------------------------------------- |
| ✓   | range header and body names resolve | `for (i : a .. b by c) { x = s[i]; }` | `a`, `b`, `c`, `x`, `s`, `i` resolve to `main`'s locals; locals unchanged |
| ✗   | an undeclared low bound             | `for (i : z .. b) { x = i; }`         | undeclared `z`                                                            |
| ✗   | an undeclared high bound            | `for (i : a .. z) { x = i; }`         | undeclared `z`                                                            |
| ✗   | an undeclared step                  | `for (i : a .. b by z) { x = i; }`    | undeclared `z`                                                            |
| ✗   | an undeclared name in the body      | `for (i : a .. b) { x = z; }`         | undeclared `z`                                                            |

## Weeding

**D2-R26.** No position in a range-for header is a borrow position. A bare borrow as the low, high, or step expression is a Borrow error, as in an assignment's right-hand side. A borrow that is a call argument inside the header is allowed.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R26 bare borrow in a range header is rejected`

|     | Case                                             | Input                                       | Result       |
| --- | ------------------------------------------------ | ------------------------------------------- | ------------ |
| ✓   | borrow as call argument in range header accepted | `for (i : f(&s) .. hi) { x = i; }`          | passes       |
| ✓   |                                                  | `for (i : lo .. f(&s) by f(&k)) { x = i; }` | passes       |
| ✗   | a borrowed low bound                             | `for (i : &lo .. hi) { x = i; }`            | Borrow error |
| ✗   | a borrowed high bound                            | `for (i : lo .. &hi) { x = i; }`            | Borrow error |
| ✗   | a borrowed step                                  | `for (i : lo .. hi by &k) { x = i; }`       | Borrow error |
| ✗   | a borrow inside a literal bound                  | `for (i : [&lo] .. hi) { x = i; }`          | Borrow error |

## Non-goals (deferred to later phases)

**D2-R27.** The front end does not check that the endpoints and step are integers, that the step is non-zero, or that the body leaves the binder alone. How a range lowers to a loop is Deliverable 4.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R27 range is still checked for shape`

|     | Case                                 | Input                                     | Result           |
| --- | ------------------------------------ | ----------------------------------------- | ---------------- |
| ✓   | range endpoints and step not checked | `for (i : s .. [1] by 0) { i = 7; }`      | passes           |
| ✓   |                                      | `for (i : f .. f by f) { x = i; }`        | passes           |
| ✗   | a borrowed endpoint                  | `for (i : &s .. 1) { x = i; }`            | Borrow error     |
| ✗   | a borrowed length passed as the step | `for (i : lo .. hi by f(&#s)) { x = i; }` | Address-of error |


---



# Sequence `for`

## AST structure

**D2-R28.** `for (e : seq) body` builds one sequence-for node; it is not rewritten into another statement. Its children, in order: binder (a variable expression, as in D2-R22), iterated expression, body. A borrowed `&s` stays a borrow in the iterated position. The node can be built directly and read back.

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R28 no sequence-for is built for its neighbors`

|     | Case                                         | Input                          | Result                               |
| --- | -------------------------------------------- | ------------------------------ | ------------------------------------ |
| ✓   | sequence-for owns binder sequence and body   | `for (e : s) { x = e; }`       | binder `e`, iterated `s`, block body |
| ✓   |                                              | `for (e : &s) { x = e; }`      | iterated is the borrow `&s`          |
| ✓   | sequence-for constructed directly reads back | built from its three parts     | returns them                         |
| ✗   | a range for                                  | `for (i : 1 .. 5) { x = i; }`  | a range-for                          |
| ✗   | a while loop                                 | `while (x > 0) { x = x - 1; }` | a while statement                    |

## Printing

**D2-R29.** A sequence-for prints `for (`, binder, ` : `, iterated expression, then `)`. The body follows as in D2-R23.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R29 sequence-for does not print like its neighbors`

|     | Case                | Input                              | Result                                     |
| --- | ------------------- | ---------------------------------- | ------------------------------------------ |
| ✓   | sequence-for prints | `for (e : s) { x = e; }`           | the listing below                          |
| ✓   |                     | `for (e : &s) { x = e; }`          | the listing below                          |
| ✗   | a range for         | `for (e : s .. t) { x = e; }`      | `for (e : s .. t)`, not `for (e : s)`      |
| ✗   | a range for with by | `for (e : s .. t by 2) { x = e; }` | `for (e : s .. t by 2)`, not `for (e : s)` |

```text
for (e : s)
  {
    x = e;
  }
for (e : &s)
  {
    x = e;
  }
```

## Symbols

**D2-R30.** The binder follows the same rule as a range-for binder (D2-R24): it declares nothing, opens no scope, and must resolve to a `var` local or a parameter of the enclosing function.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R30 sequence binder that is not a local of its function is rejected`

|     | Case                                    | Input                                              | Result                                                           |
| --- | --------------------------------------- | -------------------------------------------------- | ---------------------------------------------------------------- |
| ✓   | sequence binder resolves to a var local | the handout program                                | `e` resolves to `var e`; locals `{add, e, r, s, x}`              |
| ✓   | sequence binder resolves to a parameter | `g(k) { var s; for (k : s) { s = s; } return 0; }` | binder resolves to parameter `k`                                 |
| ✗   | an undeclared binder                    | the handout program without `e` in its `var` list  | `Symbol error line 6 in column 7: e undeclared in function main` |
| ✗   | a function name                         | `for (main : s) { s = s; }`                        | `main is a function, not a loop binder`                          |
| ✗   | a local of another function             | `e` declared by `var` only in another function     | undeclared `e`                                                   |
| ✗   | a lambda parameter                      | `f = (e) => e; for (e : s) { x = e; }`             | undeclared `e`                                                   |

**D2-R31.** Every name in the iterated expression and in the body resolves as in TOP.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R31 undeclared name in a sequence-for is rejected`

|     | Case                            | Input                            | Result                                                               |
| --- | ------------------------------- | -------------------------------- | -------------------------------------------------------------------- |
| ✓   | sequence and body names resolve | `for (i : s[a:]) { x = i + b; }` | `s`, `a`, `x`, `i`, `b` resolve to `main`'s locals; locals unchanged |
| ✗   | an undeclared sequence          | `for (i : z) { x = i; }`         | undeclared `z`                                                       |
| ✗   | an undeclared borrowed sequence | `for (i : &z) { x = i; }`        | undeclared `z`                                                       |
| ✗   | an undeclared name in the body  | `for (i : s) { x = z; }`         | undeclared `z`                                                       |

## Weeding

**D2-R32.** A sequence-for does not create a new permitted borrow position. A direct borrow such as `for (e : &s)` remains an AST borrow node and prints faithfully, but TOP's existing borrow-position check rejects it. A borrow used as an immediate call argument inside the iterated expression is permitted. Borrow-target shapes are checked independently by D2-R4, D2-R10, D2-R15, and D2-R20. Deliverable 3 makes one exception: `&x` of a plain variable as the iterated expression is an approved borrow position (D3-R17), so `for (e : &s)` now passes; `for (e : &s[0])` is still rejected.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R32 invalid borrows in a sequence-for are rejected`

|     | Case                                          | Input                           | Result           |
| --- | --------------------------------------------- | ------------------------------- | ---------------- |
| ✓   | call argument in iterated expression accepted | `for (e : read(&s)) { x = e; }` | passes           |
| ✓   | a direct borrow of a variable since D3        | `for (e : &s) { x = e; }`       | passes (D3-R17)  |
| ✗   | a direct borrow of an indexed variable         | `for (e : &s[0]) { x = e; }`    | Borrow error     |
| ✗   | a borrowed length                             | `for (e : &#s) { x = e; }`      | Address-of error |
| ✗   | a borrowed slice                              | `for (e : &s[1:]) { x = e; }`   | Address-of error |
| ✗   | a borrowed literal                            | `for (e : &[1, 2]) { x = e; }`  | Address-of error |
| ✗   | a borrow nested in a literal                  | `for (e : [&s]) { x = e; }`     | Borrow error     |
| ✗   | a borrow in the body                          | `for (e : s) { x = &e; }`       | Borrow error     |

## Non-goals (deferred to later phases)

**D2-R33.** The front end does not check that the iterated expression is a sequence or decide ownership mode. Both are Deliverable 3 concerns. It still applies TOP's existing borrow-position rule.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R33 sequence-for is still checked for shape`

|     | Case                               | Input                       | Result           |
| --- | ---------------------------------- | --------------------------- | ---------------- |
| ✓   | iterated type and mode not checked | `for (e : 1) { x = e; }`    | passes           |
| ✓   |                                    | `for (e : s) { x = e; }`    | passes           |
| ✓   |                                    | `for (e : f) { x = e; }`    | passes           |
| ✗   | a borrowed number                  | `for (e : &1) { x = e; }`   | Address-of error |
| ✗   | an assigned element in the body    | `for (e : 1) { e[0] = x; }` | Assignment error |


---



# Lambda

## AST structure

**D2-R34.** `(x1, …, xn) => body` (n ≥ 1) builds one lambda node; it is not rewritten into a function. It owns its n parameters in order, as declaration nodes, and its body expression. The node can be built directly and read back.

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R34 no lambda is built for its neighbors`

|     | Case                                   | Input                            | Result                             |
| --- | -------------------------------------- | -------------------------------- | ---------------------------------- |
| ✓   | lambda owns parameters and body        | `g = (x, y) => f(x) + y;`        | parameters `x`, `y`; body is a sum |
| ✓   |                                        | `h = (x) => (y) => x + y;`       | body is a lambda                   |
| ✓   | lambda constructed directly reads back | built from parameters and a body | returns them                       |
| ✗   | a parenthesized name                   | `x = (a);`                       | a variable                         |
| ✗   | a parenthesized lambda that is called  | `x = ((y) => y + 1)(5);`         | a call whose callee is a lambda    |

## Printing

**D2-R35.** A lambda prints `(`, its parameter names separated by `, `, `) => `, then its body.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R35 lambda does not print like its neighbors`

|     | Case                     | Input                      | Result                       |
| --- | ------------------------ | -------------------------- | ---------------------------- |
| ✓   | lambda prints normalized | `f = (x) => x + 1;`        | `f = (x) => (x + 1);`        |
| ✓   |                          | `g = (x, y) => f(x) + y;`  | `g = (x, y) => (f(x) + y);`  |
| ✓   |                          | `h = (x) => (y) => x + y;` | `h = (x) => (y) => (x + y);` |
| ✗   | a parenthesized name     | `x = (a);`                 | `x = a;`, with no `=>`       |
| ✗   | a call                   | `x = g(a, b);`             | `x = g(a, b);`, with no `=>` |

**D2-R36.** A lambda prints in parentheses when it is the left operand of a binary operator or the target of a call, index, or slice. Without them the lambda's body would extend over the operator or the postfix, and the printed text would parse to a different tree (D2-R47). No other lambda gets parentheses.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R36 no other lambda is parenthesized`

|     | Case                                 | Input                    | Result                                              |
| --- | ------------------------------------ | ------------------------ | --------------------------------------------------- |
| ✓   | lambda left operand is parenthesized | `x = ((y) => y) + 1;`    | `x = (((y) => y) + 1);`, and prints the same again  |
| ✓   |                                      | `x = ((y) => y) == f;`   | `x = (((y) => y) == f);`, and prints the same again |
| ✓   | lambda call target is parenthesized  | `x = ((y) => y)(1);`     | `x = ((y) => y)(1);`, and prints the same again     |
| ✗   | a lambda right of an operator        | `x = 1 + (y) => y;`      | `x = (1 + (y) => y);`                               |
| ✗   | an assigned lambda                   | `f = ((y) => y);`        | `f = (y) => y;`                                     |
| ✗   | a lambda argument                    | `x = g((y) => y);`       | `x = g((y) => y);`                                  |
| ✗   | a lambda body                        | `h = (x) => ((y) => y);` | `h = (x) => (y) => y;`                              |

## Symbols

**D2-R37.** A lambda's parameters are visible only in its body, including nested lambdas, and are never locals of the enclosing function. A name in a body resolves to the first match in: the lambda's parameters; enclosing lambdas' parameters, innermost first; the function's locals and parameters; the functions. A lambda is never added to the functions.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R37 name not in scope is rejected`

|     | Case                                              | Input                                                   | Result                                                                                                   |
| --- | ------------------------------------------------- | ------------------------------------------------------- | -------------------------------------------------------------------------------------------------------- |
| ✓   | lambda parameters scoped to the lambda            | the handout program                                     | `a`, `b` resolve to the lambda's parameters; `main` has no local `a` or `b`; `main` is the only function |
| ✓   | inner lambda sees outer parameter                 | `h = (x) => (y) => x + y;`                              | the inner `x` resolves to the outer parameter                                                            |
| ✓   | nested lambdas in a while use active scopes       | `while (x > 0) { f = (x) => (y) => x + y; x = x - 1; }` | the body uses the lambda parameters; the condition, later assignment, and return use the function's `x`  |
| ✓   | unshadowed function name resolves to the function | `inc(n) { … }` and `f = (a) => inc(a);`                 | `inc` in the body resolves to the function `inc`                                                         |
| ✗   | after the lambda                                  | `add = (a, b) => a + b; x = a;`                         | undeclared `a`                                                                                           |
| ✗   | before the lambda                                 | `x = a; add = (a) => a;`                                | undeclared `a`                                                                                           |
| ✗   | in a sibling lambda                               | `f = (a) => a; g = (b) => a;`                           | undeclared `a`                                                                                           |
| ✗   | an undeclared name in the body                    | `add = (a) => a + z;`                                   | undeclared `z`                                                                                           |
| ✗   | an undeclared name in a nested body               | `add = (a) => (b) => z;`                                | undeclared `z`                                                                                           |

**D2-R38.** The names in one parameter list are distinct. A repeat is rejected with `Symbol error line L in column C: <name> duplicated in lambda parameter list`, at the first repeat. The rule covers one list only: the same name in two lambdas, or as a lambda parameter in one function and a local in another, is legal.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R38 repeated name in one parameter list is rejected`

|     | Case                                  | Input                                                                          | Result                                 |
| --- | ------------------------------------- | ------------------------------------------------------------------------------ | -------------------------------------- |
| ✓   | same name in sibling lambdas accepted | `f = (a) => a; g = (a) => a + 1;`                                              | passes                                 |
| ✓   | same name across functions accepted   | `m() { var f; f = (a) => a; return 0; }` and `n() { var a; a = 1; return a; }` | passes                                 |
| ✗   | two equal parameters                  | `main() { var f; f = (a, a) => a; return 0; }`                                 | duplicated `a` at line 1, column 24    |
| ✗   | a repeat after another parameter      | `f = (a, b, a) => a;`                                                          | duplicated `a` at the third parameter  |
| ✗   | a repeat in an inner lambda           | `f = (x) => (a, a) => a;`                                                      | duplicated `a` in the inner list       |
| ✗   | three equal parameters                | `f = (a, a, a) => a;`                                                          | duplicated `a` at the second parameter |

**D2-R39.** A lambda parameter may reuse any name visible where the lambda appears: a local, a function parameter, an enclosing lambda's parameter, or a function. Inside the body the parameter wins (D2-R37); outside, the outer name is unaffected. This is SOP's only shadowing. Everything else keeps TOP's flat, no-redeclaration rule.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R39 shadowing does not reach outside the lambda`

|     | Case                                | Input                                     | Result                                            |
| --- | ----------------------------------- | ----------------------------------------- | ------------------------------------------------- |
| ✓   | lambda parameter shadows outer name | `var x; f = (x) => x;`                    | the body's `x` resolves to the parameter          |
| ✓   |                                     | `g = (x) => (x) => x;`                    | the body's `x` resolves to the inner parameter    |
| ✓   |                                     | `g(x) { var f; f = (x) => x; return 0; }` | the body's `x` resolves to the lambda's parameter |
| ✓   |                                     | `f = (main) => main;`                     | the body's `main` resolves to the parameter       |
| ✗   | the outer local after the lambda    | `var x; f = (x) => x; y = x;`             | `x` in `y = x` resolves to `var x`                |
| ✗   | the outer local before the lambda   | `var x; y = x; f = (x) => x;`             | `x` in `y = x` resolves to `var x`                |
| ✗   | a redeclared var                    | `var x, x;`                               | `x redeclared in function main`                   |
| ✗   | a var named like a function         | `main() { var main; return 0; }`          | `main already declared as function`               |

**D2-R40.** `--psym` adds two kinds of line, both omitted when the program has no lambda:

- `Lambdas : {D1, D2, …}`, right after the `Functions` line;
- `Params for lambda D : {p1, p2, …}`, one per lambda, after all `Locals for function` lines.

`D` designates a lambda: its `--psource` text, ` @`, and its location `L:C`. Lambdas are listed in source order and parameters in declaration order. Nested lambdas are listed too.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R40 psym reports nothing that is not a lambda`

|     | Case                                      | Input                                                  | Result                                                                   |
| --- | ----------------------------------------- | ------------------------------------------------------ | ------------------------------------------------------------------------ |
| ✓   | psym reports lambda and parameters        | the handout program                                    | exactly the listing below                                                |
| ✓   | psym lists nested lambdas in source order | `main() { var h; h = (x) => (y) => x + y; return 0; }` | the outer lambda `@1:20` before the inner `@1:27`, in both kinds of line |
| ✗   | a program with no lambda                  | `main() { var x; x = 1; return x; }`                   | only the `Functions` and `Locals` lines                                  |
| ✗   | loops and sequences without a lambda      | a literal and a sequence-for, no lambda                | no `Lambdas` or `Params` line                                            |

```text
Functions : {main}
Lambdas : {(a, b) => (a + b) @3:8}
Locals for function main : {add, e, r, s, x}
Params for lambda (a, b) => (a + b) @3:8 : {a, b}
```

## Weeding

**D2-R41.** A lambda is neither an assignment target nor a borrow target. It may appear in any read position.

**Tests** — `semantic/SOPWeedingTest.cpp` · ✗ `D2-R41 lambda as a target is rejected`

|     | Case                                       | Input                              | Result           |
| --- | ------------------------------------------ | ---------------------------------- | ---------------- |
| ✓   | lambda in read positions accepted          | `x = (a) => a;`                    | passes           |
| ✓   |                                            | `r = read((a) => a);`              | passes           |
| ✓   |                                            | `x = ((a) => a)(1);`               | passes           |
| ✗   | an assigned lambda                         | `((a) => a) = x;`                  | Assignment error |
| ✗   | a borrowed lambda                          | `r = read(&((a) => a));`           | Address-of error |
| ✗   | a borrowed lambda as the iterated sequence | `for (e : &((a) => a)) { x = e; }` | Address-of error |

## Non-goals (deferred to later phases)

**D2-R42.** The front end accepts a lambda body that uses the enclosing function's locals (a capture). Whether the capture is legal, what it moves or borrows, whether a call has the right number of arguments, the lambda's type, and how it becomes a top-level function are later phases.

**Tests** — `semantic/SOPSymbolTest.cpp` · ✗ `D2-R42 capturing lambda is still checked`

|     | Case                                   | Input                                                     | Result                                              |
| --- | -------------------------------------- | --------------------------------------------------------- | --------------------------------------------------- |
| ✓   | capture and arity not checked          | `y = 1; add = (a) => a + y; x = add(1, 2); x = add(add);` | passes; the captured `y` resolves to `main`'s local |
| ✗   | a borrow as the body                   | `add = (a) => &a;`                                        | Borrow error                                        |
| ✗   | a duplicate parameter beside a capture | `add = (a, a) => a + y;`                                  | `a duplicated in lambda parameter list`             |


---



# Across constructs

## Traversal

**D2-R43.** For every new node, traversal calls `visit` on the node; only if `visit` returns true, it accepts each present child in the order below; then it calls `endVisit`. The node's child list has the same children in the same order and leaves out absent optional children. Traversing the same AST twice gives the same sequence.

| Node             | Children, in order                         |
| ---------------- | ------------------------------------------ |
| sequence literal | elements, left to right                    |
| index            | base, index                                |
| slice            | base, start (if present), end (if present) |
| length           | operand                                    |
| range-for        | binder, low, high, step (if present), body |
| sequence-for     | binder, iterated expression, body          |
| lambda           | parameters in order, body                  |

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R43 traversal skips what it must skip`

|     | Case                                   | Input                                    | Result                                                                    |
| --- | -------------------------------------- | ---------------------------------------- | ------------------------------------------------------------------------- |
| ✓   | traversal visits children in order     | a program nesting every new construct    | exactly the expected visit/endVisit sequence; child lists match the table |
| ✓   | traversal is deterministic             | the same AST, traversed twice            | the same sequence                                                         |
| ✗   | the children of a skipped range-for    | `visit` returns false for a range-for    | its `endVisit` follows at once                                            |
| ✗   | the children of a skipped sequence-for | `visit` returns false for a sequence-for | its `endVisit` follows at once                                            |
| ✗   | the children of a skipped literal      | `visit` returns false for a literal      | its `endVisit` follows at once                                            |
| ✗   | the children of a skipped index        | `visit` returns false for an index       | its `endVisit` follows at once                                            |
| ✗   | the children of a skipped slice        | `visit` returns false for a slice        | its `endVisit` follows at once                                            |
| ✗   | the children of a skipped length       | `visit` returns false for a length       | its `endVisit` follows at once                                            |
| ✗   | the children of a skipped lambda       | `visit` returns false for a lambda       | its `endVisit` follows at once                                            |
| ✗   | a slice's missing bounds               | `s[:]`                                   | one child                                                                 |
| ✗   | a range-for's missing step             | `for (i : lo .. hi) { x = i; }`          | four children, not five                                                   |

## Visualization

**D2-R44.** `--past` shows each new node with the label and child roles below. An absent optional child has no role line in ascii output and no edge in dot output. Dot output has one vertex per node and one edge per parent–child pair.

| Node             | Label             | Child roles                               |
| ---------------- | ----------------- | ----------------------------------------- |
| sequence literal | `SequenceLiteral` | `element[0]`, `element[1]`, …             |
| index            | `IndexExpr`       | `base`, `index`                           |
| slice            | `SliceExpr`       | `base`, `start`, `end`                    |
| length           | `LengthExpr`      | `operand`                                 |
| range-for        | `RangeForStmt`    | `binder`, `low`, `high`, `step`, `body`   |
| sequence-for     | `SeqForStmt`      | `binder`, `sequence`, `body`              |
| lambda           | `LambdaExpr`      | `parameter[0]`, `parameter[1]`, …, `body` |

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R44 visualization shows no role for a missing child`

|     | Case                                         | Input                                              | Result                                      |
| --- | -------------------------------------------- | -------------------------------------------------- | ------------------------------------------- |
| ✓   | ascii visualization of nested SOP constructs | every new construct nested inside a range-for body | every label and role line in the table      |
| ✓   | dot visualization counts                     | the same program                                   | 37 vertices, 36 edges                       |
| ✗   | a slice's missing start                      | `x = s[:hi];`                                      | `end:` but no `start:`                      |
| ✗   | a slice's missing end                        | `x = s[lo:];`                                      | `start:` but no `end:`                      |
| ✗   | a range-for's missing step                   | `for (i : lo .. hi) { x = i; }`                    | no `step:`                                  |
| ✗   | an empty literal's elements                  | `x = [];`                                          | a `SequenceLiteral` with no `element[` line |

## Source locations

**D2-R45.** Every new node records the line and column of its first token: `[` for a literal, the base's first token for an index or slice, `#` for a length, `for` for a loop, `(` for a lambda. A loop binder and each lambda parameter record their own identifier token. Symbol errors about a binder or a parameter (D2-R24, D2-R30, D2-R38) and `--psym` designations (D2-R40) use these locations.

**Tests** — `frontend/SOPASTTest.cpp` · ✗ `D2-R45 location skips tokens outside the node`

|     | Case                                   | Input                                   | Result                                                               |
| --- | -------------------------------------- | --------------------------------------- | -------------------------------------------------------------------- |
| ✓   | new nodes record first-token locations | `x = [1,` on line L, then `  s[0]];`    | literal at L:4, the index at (L+1):2                                 |
| ✓   |                                        | a slice, a length, both loops, a lambda | each at its first token; binders and parameters at their identifiers |
| ✓   |                                        | the handout program                     | the lambda at `3:8`                                                  |
| ✗   | a parenthesized literal                | `x = ([1]);`                            | the literal is at `[`, not at `(`                                    |
| ✗   | an index under a length                | `x = #s[0];`                            | the length is at `#`; the index is at `s`, not at `#`                |

## Printing: round trip and parentheses

**D2-R46.** Printing is idempotent: `--psource` on printed output gives the same text again, for every SOP program the front end accepts.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R46 round trip does not echo its input`

|     | Case                                 | Input                                           | Result                                                                                    |
| --- | ------------------------------------ | ----------------------------------------------- | ----------------------------------------------------------------------------------------- |
| ✓   | round trip on mixed SOP programs     | three programs mixing sequences, `for`, lambdas | the second print equals the first                                                         |
| ✗   | the sequence and range-for program   | its raw source, not printed output              | does not print as itself: `t = s[i+1:];` becomes `t = s[(i + 1):];`                       |
| ✗   | the lambda and borrowed-for program  | its raw source, not printed output              | does not print as itself: `f = (a) => (b) => a + b;` becomes `f = (a) => (b) => (a + b);` |
| ✗   | the lambda-operand and slice program | its raw source, not printed output              | does not print as itself: `h = ((y) => y) + 1;` becomes `h = (((y) => y) + 1);`           |

**D2-R47.** Printed text parses back to a tree of the same shape. The AST does not record source parentheses, so the printer adds a pair exactly where the grammar would otherwise parse a different tree, and drops the rest. A prefix form's operand, `alloc`'s operand, and a lambda's body extend over every operator printed after them that binds at least as tightly as the form itself. From tightest to loosest, following the order of `expr`'s alternatives in TOP.g4, the levels are: call, index, slice; `#`, `*`, `&`; `*` `/`; `+` `-`; `>`; `==` `!=`; `alloc`; lambda. So:

- a call, index, or slice target is parenthesized when it is a `#`, `*`, `&`, `alloc`, or lambda expression;
- a binary operator's left operand is parenthesized when it ends in an `alloc` or lambda, directly or under `#`, `*`, or `&`;
- binary operators keep TOP's own parentheses, and nothing else is parenthesized.

The decision uses the child's node type, never its printed text.

**Tests** — `frontend/SOPPrinterTest.cpp` · ✗ `D2-R47 unneeded parentheses are dropped`

|     | Case                           | Input                               | Result                                                            |
| --- | ------------------------------ | ----------------------------------- | ----------------------------------------------------------------- |
| ✓   | printed text rebuilds the tree | `result = (*p)(1);`                 | `result = (*p)(1);`, the same tree, and prints the same again     |
| ✓   |                                | `x = (#s)[0];`                      | `x = (#s)[0];`, the same tree, and prints the same again          |
| ✓   |                                | `x = (*p)[1:];`                     | `x = (*p)[1:];`, the same tree, and prints the same again         |
| ✓   |                                | `x = ((y) => y)(1);`                | `x = ((y) => y)(1);`, the same tree, and prints the same again    |
| ✓   |                                | `x = (alloc 1) + 2;`                | `x = ((alloc 1) + 2);`, the same tree, and prints the same again  |
| ✓   |                                | `x = (*alloc 1) + 2;`               | `x = ((*alloc 1) + 2);`, the same tree, and prints the same again |
| ✓   |                                | `x = #(s[0] + 1);`                  | `x = #(s[0] + 1);`, the same tree, and prints the same again      |
| ✗   | a slice under a length         | `x = #(s[1:3]);`                    | `x = #s[1:3];`, the same tree                                     |
| ✗   | a call under a dereference     | `x = *(p(1));`                      | `x = *p(1);`, the same tree                                       |
| ✗   | chained postfix                | `x = (s[0])[1];` · `x = (f(1))(2);` | `x = s[0][1];` · `x = f(1)(2);`, the same trees                   |
| ✗   | an alloc as a right operand    | `x = 1 + (alloc 2);`                | `x = (1 + alloc 2);`, the same tree                               |
| ✗   | a grouped variable             | `x = (s);`                          | `x = s;`, the same tree                                           |

## The `--psym` pipeline

**D2-R48.** `topc --psym` completes on every SOP program that passes the front end. The phases `topc` runs before printing symbols (the structural checks and control-flow-graph construction) accept every new node.

**Tests** — `semantic/SOPProgramsTest.cpp` · ✗ `D2-R48 psym still reports front-end errors`

|     | Case                           | Input                                                | Result                                            |
| --- | ------------------------------ | ---------------------------------------------------- | ------------------------------------------------- |
| ✓   | psym completes on SOP programs | each program in `programs/`                          | exits 0 and prints a symbol table                 |
| ✗   | an assignment to an element    | `s[0] = x;`                                          | Assignment error, no table                        |
| ✗   | an undeclared binder           | `for (e : s) { x = e; }` with no `var e`             | undeclared `e`, no table                          |
| ✗   | a duplicate lambda parameter   | `f = (a, a) => a;`                                   | `a duplicated in lambda parameter list`, no table |
| ✗   | a borrow in a range header     | `for (i : &s .. 3) { x = i; }`                       | Borrow error, no table                            |
| ✗   | a borrow in a sequence header  | `for (e : &s[0]) { x = e; }`                         | Borrow error, no table                            |

## No regression

**D2-R49.** Adding the new constructs changes nothing the front end does for TOP programs, except where TOP's printer produced text that re-parsed to a different tree; those now print per D2-R47 (for example, `(*p)(1)` no longer prints as `*p(1)`, and `(alloc 1) + 2` no longer prints as `(alloc 1 + 2)`). Every existing front-end and semantic unit test passes unchanged.

**Tests** — `semantic/SOPProgramsTest.cpp` · ✗ `D2-R49 TOP rejections are unchanged`

|     | Case                          | Input                                                                                                    | Result                                              |
| --- | ----------------------------- | -------------------------------------------------------------------------------------------------------- | --------------------------------------------------- |
| ✓   | TOP program prints as before  | a TOP program with a sum type, `case`, `alloc`, `*`, `while`, `if`/`else`, `input`, `output`, and a call | exactly the text `topc` printed at commit `abc76c9` |
| ✗   | a number assigned to          | `5 = x;`                                                                                                 | Assignment error                                    |
| ✗   | a sum assigned to             | `x + 1 = x;`                                                                                             | Assignment error (`(x+1)`)                          |
| ✗   | a number borrowed             | `r = read(&5);`                                                                                          | Address-of error                                    |
| ✗   | a borrow stored in a variable | `x = &s;`                                                                                                | Borrow error                                        |
| ✗   | an undeclared variable        | `x = y;`                                                                                                 | undeclared `y`                                      |
| ✗   | a redeclared local            | `var …, x, …, x;`                                                                                        | `x redeclared in function main`                     |

The `.pppt` snapshots in `test/system` are not evidence for this requirement. Most of them already disagreed with `topc --psource --ptype` before this deliverable (checked against the printer at commit `abc76c9`), and no unit test runs the system suite.

## Programs

**D2-R50.** `programs/` holds the SOP programs below. Each builds an AST and prints idempotently (D2-R46). All of them pass weeding and complete `--psym` (D2-R48). The borrowed-iteration example `for (e : &s)` was rejected during weeding in Deliverable 2; Deliverable 3 approves it (D3-R17).

`borrow-seq.top`, `range-loop.top`, and `semantic-later.top` from Deliverable 1 gain a `var` for their loop binder, because D2-R24 and D2-R30 now reject an undeclared binder.

| Program              | Exercises                                                                 |
| -------------------- | ------------------------------------------------------------------------- |
| `seq-index.top`      | sequence literal, indexing, and length                                    |
| `seq-slice.top`      | all four slice forms and a length of a slice                              |
| `range-loop.top`     | range-for with and without `by`                                           |
| `borrow-seq.top`     | sequence-for over `&s`, and `&s[i]` as a call argument                    |
| `lambda-value.top`   | lambda values, a nested lambda, a parenthesized lambda callee             |
| `seq-and-lambda.top` | sequences and lambdas together, with a lambda parameter shadowing a local |
| `semantic-later.top` | passes the front end but is meant to fail Deliverable 3 (D2-R51)          |

**Tests** — `semantic/SOPProgramsTest.cpp` · ✗ `D2-R50 Deliverable 1 programs without a binder declaration are rejected`

|     | Case                               | Input                  | Result                                                          |
| --- | ---------------------------------- | ---------------------- | --------------------------------------------------------------- |
| ✓   | every program builds and prints    | each program above     | prints idempotently and completes `--psym`                     |
| ✗   | borrow-seq.top without var e       | its `for (e : &s)`     | undeclared `e`                                                  |
| ✗   | range-loop.top without var i       | its `for (i : 1 .. 5)` | undeclared `i`                                                  |
| ✗   | semantic-later.top without var e   | its `for (e : 1)`      | undeclared `e`                                                  |

## Non-goals (deferred to later phases)

**D2-R51.** A program passes the front end when its only errors are type, ownership, or runtime errors. The front end guarantees later phases a well-formed AST: every name resolved, every lambda's parameters recorded, and every assignment and borrow target of legal shape. It guarantees nothing about types or ownership.

**Tests** — `semantic/SOPProgramsTest.cpp` · ✗ `D2-R51 same program with a front-end error is rejected`

|     | Case                                                  | Input                                                                                | Result           |
| --- | ----------------------------------------------------- | ------------------------------------------------------------------------------------ | ---------------- |
| ✓   | program with only later-phase errors passes front end | `semantic-later.top`: `x = #1;`, `for (e : 1)`, a lambda called with the wrong arity | passes           |
| ✗   | plus an assignment to a length                        | `semantic-later.top` plus `#1 = x;`                                                  | Assignment error |
| ✗   | plus an undeclared name                               | `semantic-later.top` plus `x = z;`                                                   | undeclared `z`   |
| ✗   | plus a borrowed length                                | `semantic-later.top` plus `x = &#x;`                                                 | Address-of error |


---



# Traceability matrix

One row per requirement: where its tests live, how many positive tests it has, and how many cases its negative test covers. The checker keeps this table in step with the requirements and the test sources.

| Req    | Construct · section                       | File (`test/unit/`)            | ✓ tests | ✗ cases |
| ------ | ----------------------------------------- | ------------------------------ | ------- | ------- |
| D2-R1  | Sequence literal · AST structure          | `frontend/SOPASTTest.cpp`      | 2       | 2       |
| D2-R2  | Sequence literal · Printing               | `frontend/SOPPrinterTest.cpp`  | 1       | 2       |
| D2-R3  | Sequence literal · Symbols                | `semantic/SOPSymbolTest.cpp`   | 1       | 3       |
| D2-R4  | Sequence literal · Weeding                | `semantic/SOPWeedingTest.cpp`  | 1       | 5       |
| D2-R5  | Sequence literal · Non-goals              | `semantic/SOPWeedingTest.cpp`  | 1       | 3       |
| D2-R6  | Index · AST structure                     | `frontend/SOPASTTest.cpp`      | 2       | 4       |
| D2-R7  | Index · Printing                          | `frontend/SOPPrinterTest.cpp`  | 1       | 2       |
| D2-R8  | Index · Symbols                           | `semantic/SOPSymbolTest.cpp`   | 1       | 3       |
| D2-R9  | Index · Weeding                           | `semantic/SOPWeedingTest.cpp`  | 1       | 5       |
| D2-R10 | Index · Weeding                           | `semantic/SOPWeedingTest.cpp`  | 1       | 6       |
| D2-R11 | Index · Non-goals                         | `semantic/SOPWeedingTest.cpp`  | 1       | 2       |
| D2-R12 | Slice · AST structure                     | `frontend/SOPASTTest.cpp`      | 2       | 2       |
| D2-R13 | Slice · Printing                          | `frontend/SOPPrinterTest.cpp`  | 1       | 2       |
| D2-R14 | Slice · Symbols                           | `semantic/SOPSymbolTest.cpp`   | 1       | 3       |
| D2-R15 | Slice · Weeding                           | `semantic/SOPWeedingTest.cpp`  | 1       | 5       |
| D2-R16 | Slice · Non-goals                         | `semantic/SOPWeedingTest.cpp`  | 1       | 2       |
| D2-R17 | Length · AST structure                    | `frontend/SOPASTTest.cpp`      | 2       | 3       |
| D2-R18 | Length · Printing                         | `frontend/SOPPrinterTest.cpp`  | 1       | 2       |
| D2-R19 | Length · Symbols                          | `semantic/SOPSymbolTest.cpp`   | 1       | 3       |
| D2-R20 | Length · Weeding                          | `semantic/SOPWeedingTest.cpp`  | 1       | 5       |
| D2-R21 | Length · Non-goals                        | `semantic/SOPWeedingTest.cpp`  | 1       | 2       |
| D2-R22 | Numeric-range `for` · AST structure       | `frontend/SOPASTTest.cpp`      | 2       | 2       |
| D2-R23 | Numeric-range `for` · Printing            | `frontend/SOPPrinterTest.cpp`  | 1       | 2       |
| D2-R24 | Numeric-range `for` · Symbols             | `semantic/SOPSymbolTest.cpp`   | 2       | 4       |
| D2-R25 | Numeric-range `for` · Symbols             | `semantic/SOPSymbolTest.cpp`   | 1       | 4       |
| D2-R26 | Numeric-range `for` · Weeding             | `semantic/SOPWeedingTest.cpp`  | 1       | 4       |
| D2-R27 | Numeric-range `for` · Non-goals           | `semantic/SOPWeedingTest.cpp`  | 1       | 2       |
| D2-R28 | Sequence `for` · AST structure            | `frontend/SOPASTTest.cpp`      | 2       | 2       |
| D2-R29 | Sequence `for` · Printing                 | `frontend/SOPPrinterTest.cpp`  | 1       | 2       |
| D2-R30 | Sequence `for` · Symbols                  | `semantic/SOPSymbolTest.cpp`   | 2       | 4       |
| D2-R31 | Sequence `for` · Symbols                  | `semantic/SOPSymbolTest.cpp`   | 1       | 3       |
| D2-R32 | Sequence `for` · Weeding                  | `semantic/SOPWeedingTest.cpp`  | 2       | 6       |
| D2-R33 | Sequence `for` · Non-goals                | `semantic/SOPWeedingTest.cpp`  | 1       | 2       |
| D2-R34 | Lambda · AST structure                    | `frontend/SOPASTTest.cpp`      | 2       | 2       |
| D2-R35 | Lambda · Printing                         | `frontend/SOPPrinterTest.cpp`  | 1       | 2       |
| D2-R36 | Lambda · Printing                         | `frontend/SOPPrinterTest.cpp`  | 2       | 4       |
| D2-R37 | Lambda · Symbols                          | `semantic/SOPSymbolTest.cpp`   | 4       | 5       |
| D2-R38 | Lambda · Symbols                          | `semantic/SOPSymbolTest.cpp`   | 2       | 4       |
| D2-R39 | Lambda · Symbols                          | `semantic/SOPSymbolTest.cpp`   | 1       | 4       |
| D2-R40 | Lambda · Symbols                          | `semantic/SOPSymbolTest.cpp`   | 2       | 2       |
| D2-R41 | Lambda · Weeding                          | `semantic/SOPWeedingTest.cpp`  | 1       | 3       |
| D2-R42 | Lambda · Non-goals                        | `semantic/SOPSymbolTest.cpp`   | 1       | 2       |
| D2-R43 | Across constructs · Traversal             | `frontend/SOPASTTest.cpp`      | 2       | 9       |
| D2-R44 | Across constructs · Visualization         | `frontend/SOPPrinterTest.cpp`  | 2       | 4       |
| D2-R45 | Across constructs · Source locations      | `frontend/SOPASTTest.cpp`      | 1       | 2       |
| D2-R46 | Across constructs · Printing              | `frontend/SOPPrinterTest.cpp`  | 1       | 3       |
| D2-R47 | Across constructs · Printing              | `frontend/SOPPrinterTest.cpp`  | 1       | 5       |
| D2-R48 | Across constructs · The `--psym` pipeline | `semantic/SOPProgramsTest.cpp` | 1       | 5       |
| D2-R49 | Across constructs · No regression         | `semantic/SOPProgramsTest.cpp` | 1       | 6       |
| D2-R50 | Across constructs · Programs              | `semantic/SOPProgramsTest.cpp` | 1       | 3       |
| D2-R51 | Across constructs · Non-goals             | `semantic/SOPProgramsTest.cpp` | 1       | 3       |


---



# Considered and rejected

These are alternatives we looked at and dropped. They are not requirements.

**Rewriting `for` into `while`.** A range-for rewrite needs fresh temporaries so `hi` and `step` are evaluated once, and `--psource` would print a `while` nobody wrote. A sequence-for rewrite must choose between moving each element and borrowing it, which depends on ownership, known only after Deliverable 3. Both loops are represented directly (D2-R22, D2-R28).

**Lambdas as synthesized top-level functions.** TOP has no nested functions: a function body sees only its parameters, its `var` locals, and function names. Moved to top level, `(a) => a + y` could no longer see its captured `y`, so each capture would have to become an extra parameter or part of an environment record. That requires deciding whether each capture is moved, borrowed, or copied, which is ownership information from Deliverable 3. It also changes the lambda's arity, and calls through a variable (`add(x, 1)`) cannot all be found and rewritten in the front end. `--psym` must also list lambdas apart from functions (D2-R40). Lambdas are represented directly (D2-R34).

**Any index is a borrow target.** Simpler than D2-R10, but `&[1, 2][0]` would pass while `&[1, 2]` fails, and `&f(s)[0]` would borrow into a temporary. Requiring a place as the base keeps the rule to one sentence.

**Deciding ownership in weeding.** Owner, borrower, and undetermined states come from type inference and the ownership classifier, which run after weeding. Weeding decides shape only (D2-R11).

**Rejecting lambda parameters that shadow outer names.** Most consistent with TOP's flat, no-redeclaration model. Dropped in favor of D2-R39.

**A loop binder that must be a `var`, not a parameter.** The handout's literal wording. Dropped because parameters are already in the function's flat scope and `--psym` lists them as locals (D2-R24).

**Always printing a `Lambdas` line.** A `Lambdas : {}` in every program would change the `--psym` output of every TOP program. Omitted when empty (D2-R40).

**Stable text without the same tree.** An earlier draft promised only idempotent text and printed `(*p)(1)` as `*p(1)`, which parses as `*(p(1))`. The printed program must mean what the source meant, so the printer follows precedence (D2-R47).

**Parenthesizing every non-atomic child.** Simpler than D2-R47, but it rewrites text that already parses correctly, such as `#s[1:3]` and `*p(1)`. Only the positions where the grammar would regroup are parenthesized.

**Deciding parentheses from the child's printed text.** A child that prints starting with `(` may be a binary, a lambda, or already wrapped, and one ending in `)` may be a call or a group. The printer asks the child's node type instead (D2-R47).

**Telling slice bounds apart by position.** The grammar's slice rule was `expr '[' expr? ':' expr? ']'`, so a context lists only the bounds that are present: `s[lo:]` and `s[:hi]` both give `[s, bound]`, and taking the second entry as the start would build `s[:hi]` as `s[hi:]` (D2-R12). Finding the `:` token among the children works but hides the rule in a loop over tokens. Labeling the bounds (`lo=expr? ':' hi=expr?`) gives the builder a field for each bound that is null when the bound is omitted. The labels change neither the accepted language nor the parse tree, so every Deliverable 1 parser test passes unchanged (D2-R49). They are named `lo` and `hi` because every ANTLR context already has a `start` field.

**Slice bounds as placeholder expressions.** Filling an omitted bound with `0` or `#s` erases the difference between `s[:hi]` and `s[0:hi]` and decides semantics in the front end. Omitted bounds are null (D2-R12).

**One symbols requirement for all constructs.** A single rule for names inside every new construct is shorter, but it cannot be found by construct. Each construct has its own Symbols section instead.
