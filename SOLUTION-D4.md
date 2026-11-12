# Deliverable 4 code generation design

All SOP code generation is in one file, [src/codegen/CodeGenSOP.cpp](src/codegen/CodeGenSOP.cpp). The changes elsewhere are small:

- [CodeGenVisitor.cpp](src/codegen/CodeGenVisitor.cpp) gained dispatch cases for the SOP nodes, calls through lambda values, and a sequence case in `emitDestroyValue`.
- [MoveAnalysis](src/semantic/ownership/MoveAnalysis.cpp) now records the owned parameters each lambda must release.
- [top_rtlib.c](rtlib/top_rtlib.c) gained the closure allocator.
- [RuleToggles.cpp](src/error/RuleToggles.cpp) gained three toggles.

## Representing a sequence

A sequence value is one `i64`, like every TOP value. It holds the address of one heap block of `n + 1` eight-byte words. Word 0 is the length, and words 1..n are the elements:

```
[[1, 2], [3]]

 t ──► ┌───┬──────┬──────┐
       │ 2 │ row0 │ row1 │        outer block: length 2, two row addresses
       └───┴──┬───┴──┬───┘
              │      └──► ┌───┬───┐
              │           │ 1 │ 3 │         row1: length 1, element 3
              │           └───┴───┘
              └─────────► ┌───┬───┬───┐
                          │ 2 │ 1 │ 2 │     row0: length 2, elements 1, 2
                          └───┴───┴───┘
```

- **The length.** `#s` is one load of word 0. Each row is its own block and carries its own length, which is how rows of different lengths work.
- **The elements.** Element `i` is at word `i + 1`, so its address is one `getelementptr` from the block.
- **Owned elements.** An element that owns something, such as a row or an `alloc` box, is stored as its address.
- **Allocation.** A literal evaluates its elements left to right, then calls `calloc(n + 1, 8)`, stores `n` in word 0, and stores the elements.
- **Why the layout is shared.** The code generator writes this layout and the generated destroy functions read it, so both must agree on it.

We considered two alternatives:

- **A fat pointer `{length, address}`.** Rejected because every TOP value is one `i64`: variables, arguments, results, payloads and elements are all one word. A two-word value would need a new calling convention and a new variable size everywhere.
- **A length-free block ending in a sentinel.** Rejected because finding the length would mean walking the block, which makes both the bounds check and `#s` O(n).

## Run-time checks

A failed check calls `_top_error(-1)`, the same runtime function as the `error` statement. It prints `[error] Error: Execution error, code: -1` and calls `exit(-1)`, so the status is 255. The failing block then ends with `unreachable`. The shape is the TOP division check:

```
  %index.inbounds = icmp ult i64 %i, %len      ; 0 <= i < n in ONE unsigned compare
  br i1 %index.inbounds, label %index.ok, label %index.fail
index.fail:
  call i64 @_top_error(i64 -1)
  unreachable
index.ok:
  ...the read continues here
```

- **The unsigned trick.** Read as unsigned, a negative `i` is a number above 2^63, which is bigger than any length. So one `ult` compare rejects both `i < 0` and `i >= n`.
- **Slice.** `0 ≤ lo ≤ hi ≤ n` becomes `hi ≤u n` and `lo ≤u hi`.
- **Zero step.** `step ≠ 0` is checked only when a `by` clause is written.

These checks run at run time because the operands can come from `input` or the command line, and the semantic analyses run before any of those values exist.

## How a range loop decides to continue

`lo`, `hi` and `step` (default 1) are each evaluated once, in that order, before the loop. A hidden counter drives the loop:

```
range.head:  more = step > 0 ? c < hi : c > hi        (select)
             br more, range.body, range.exit
range.body:  binder = c ; body
range.next:  {c', overflow} = llvm.sadd.with.overflow(c, step)
             br overflow, range.exit, range.head
```

| Behaviour | Why it happens |
| --- | --- |
| **Both directions** | `select` picks `<` or `>` from the sign of the step. |
| **Direction mismatch** (`5 .. 0`) | The first test is false, so the loop runs zero times. This is not an error. |
| **Past the largest integer** | Adding the step would wrap, so the overflow flag leaves the loop instead. |
| **Body assigns the binder** | The next value comes from the counter, so it doesn't change. |
| **Body changes `n`** | `hi` was read once, before the loop. |
| **Binder after the loop** | It holds the last value it was given, or its old value if the loop ran zero times. |

## How a sequence for walks a borrowed sequence

The operand is a `borrow&Seq(T)` (D3-R15): the address of the place that holds the sequence. It is loaded once, its length is read once, and the elements are visited in order. What the binder holds depends on the element type:

- **Copy elements** (`int`, functions): the binder holds a copy of the element.
- **Owned elements:** D3-R16 typed the binder `borrow&T`, so it holds the **address of the element's slot**. A function such as `rd(p) { return **p; }` reads the element through it.

Nothing frees the binder, because it owns nothing. The sequence still owns its elements and releases each one exactly once, when it is destroyed.

The PDF's reference typed this binder as the element itself (`r : Seq(int)`). Its programs therefore pass `&r`, and ours pass `r` (`rowsum(r)`, `rd(e)`). The output is the same. We kept the Deliverable 3 typing and its tests rather than change the type system late.

## Releasing sequences

| How the sequence ends its life | Where generated code releases it |
| --- | --- |
| Named local or formal | A `destroy` the D3 destruction pass inserts before `return`. Code generation emits it *after* the return value is computed (`return s[0] + #s` reads `s` first). |
| Moved (`t = s`, passed by value, returned) | Only by the new owner. Move analysis plans no destroy for the old name. |
| Copy elements | One `free` of the block. |
| Owned elements, or nested | `_top_destroy_seqN`, a generated function per sequence type. It loops over the elements, destroys each one by its type (recursively for rows), then frees the block. |
| Never named (`#mk()`, `[7,8,9][0]`, `s[1:3]` as an operand) | Right after `#`, `[i]` or `[lo:hi]` has read it. D3-R12 plans no destroy for these, so code generation recognizes the operand itself: a literal, a slice, or a call. |
| Owned lambda parameter | When the lambda returns, after its result is computed. Move analysis records these in `plan.lambdaAtExit` (D3-R27). |

## Lambdas as values

Each lambda becomes an internal function, `i64 _top_lambdaN(i64 env, i64 x1, …)`. Its value is the address of a **closure record**: word 0 holds the code, and words 1..k hold the captured values.

- **No captures.** The record is a constant global (`@_top_lambda1.closure`), so nothing is allocated.
- **With captures.** The record comes from `_top_closure_alloc(1 + k)` in the runtime. The captured values are copied in when the lambda expression is evaluated (D3-R28 makes them Copy).
- **Releasing records.** A lambda value is Copy and may be stored anywhere, so no single variable owns it. The runtime keeps every record on a list and frees them all when `_top_main` returns.

A named function used as a value is still its index in `_top_ftable`, as in TOP. A call through a value `v` checks `v <u (number of named functions)`:

- **True:** an indexed table call, as before.
- **False:** `v` is a record, so the code loads word 0 and calls it with `v` as the hidden `env` argument.

Calls by a function's name keep TOP's exact code, because the index is a constant.

## A walkthrough of the IR

```
sum(p) { var e, a; a = 0; for (e : p) { a = a + e; } return a; }
main(i) { var s; s = [10, 20, 30]; return s[i] + sum(&s) + #s; }
```

`./walk 1` prints 83. The IR of `main` (`topc --do --asm`) is:

| Block | IR | Source |
| --- | --- | --- |
| `entry` | `%seq.alloc = call ptr @calloc(i64 4, i64 8)`, `store i64 3, ptr %seq.alloc`, three `getelementptr` + `store` | `[10, 20, 30]`: 4 words, length 3 |
| `entry` | `%seq.len = load i64, ptr %seq.ptr`, `icmp ult i64 %i4, %seq.len`, `br … %index.ok, %index.fail` | the bounds check of `s[i]` |
| `index.fail` | `call i64 @_top_error(i64 -1)`, `unreachable` | `i` out of range |
| `index.ok` | `getelementptr … %seq.word`, `load` | the value of `s[i]` |
| `index.ok` | `ptrtoint ptr %s to i64`, `call … %function.ptr(i64 %addrOfPtr)` | `sum(&s)`: the address of `s`'s slot |
| `index.ok` | `load i64, ptr %seq.ptr7` | `#s` |
| `index.ok` | `inttoptr`, `call void @free(ptr %destroyPtr)`, then `ret i64 %add9` | `s` is released after the return value is computed |

In `sum`, `entry` loads the sequence through the borrow and reads its length once. `seqfor.head1` tests `k < len`. `seqfor.body1` copies element `k` into `e` and adds it to `a`. `seqfor.next1` adds 1 to `k`.

## Semantic fixes that running programs exposed

- **`plan.lambdaAtExit`.** It records the owned lambda parameters to release (D3-R27).
- **`sEq`.** `(*p)[i] == …` on a formal `p` is judged at each call (the elements behind `p` must be Copy), so the PDF's generic `sEq` is accepted.
- **Compile time.** The join of two paths in the function-effect summary concatenated a list that both paths share, doubling it at every `if`. It now takes the union, so a function with 20 conditionals compiles in a fraction of a second instead of minutes.

## How we established that TOP did not regress

- **The existing suites.** Every unit test and system test that existed before this deliverable (855 unit, 244 system: TOP selftests, iotests, polytests, driver views) still passes, as do the new ones (870 and 287 in all). The system tests compile with ASan and run with leak detection.
- **Direct calls are unchanged.** A call by a function's name emits TOP's exact code (constant index, one table call). The IR unit test `D4-R26` checks this.
- **Only new constructs changed.** The SOP code runs only for SOP nodes, and the only change to an existing TOP path is calls through function values. The TOP higher-order selftests (`apply.top`, `fold-scalar.top`, `hof-own-arg.top`) cover that path.
