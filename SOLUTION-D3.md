# Deliverable 3 semantics design

## Representing a sequence type

A sequence type is a new type constructor, `TopSeq`, with one argument: the element type. It prints as `Seq(T)`, its functor is `Seq`, and its arity is 1. It implements the same `TopType` interface as `own&T` (`getChildTypes`, `withChildTypes`, `getFunctor`, `arity`, `==`, `accept`), so the unifier, the term adapter, `TypeVars`, and the closure that builds `μ` types handle it without change. Only the code that switches on type kinds needs a case for it: `TopTypeVisitor`, the `Substituter` that rebuilds types (and so `Copier` and `FreshAlphaCopier`, which instantiate generic functions), and the ownership classifier.

We considered two alternatives:

- **A built-in sum type.** Sum types in TOP are nominal and declared, with a fixed set of constructors and payload slots. A sequence has no declaration, any number of elements, and is generic in its element type, so it would need a family of anonymous sum types. A one-argument constructor is what the element type actually needs.
- **Reusing `own&T`.** A sequence is a heap allocation, like an owning reference. But `*p` reads an owning reference's single payload, and `alloc` requires that payload to be Copy (`own&own` does not exist). A sequence's elements may be owners, and it is read by index, not by `*`. Sharing the constructor would make `*s` and `s[i]` both type-check on the same values.

The constraint rules each introduce at most one fresh variable, keyed to the syntax that needs it, so `--ptype` names it after that syntax:

| Form           | Constraints                                                            |
| -------------- | ---------------------------------------------------------------------- |
| `[e1, …, en]`  | `[[lit]] = Seq([[e1]])`, `[[e1]] = … = [[en]]`                         |
| `[]`           | `[[lit]] = Seq(α<[]>)`                                                 |
| `s[i]`         | `[[s]] = Seq([[s[i]]])`, `[[i]] = int`                                 |
| `s[a:b]`       | `[[s]] = Seq(α<s[a:b]>)`, `[[s[a:b]]] = [[s]]`, present bounds `= int` |
| `#s`           | `[[s]] = Seq(α<#s>)`, `[[#s]] = int`                                   |
| range `for`    | binder, `lo`, `hi`, step `= int`                                       |
| sequence `for` | `[[it]] = borrow&Seq(α<it>)`; binder decided after solving (below)     |
| `(x) => e`     | `[[lambda]] = ([[x]]) -> [[e]]`                                        |

Indexing reuses the index expression's own variable as the element type, which is why `get` prints as `(Seq(α<s[i]>), int) -> α<s[i]>`. Length cannot, because `[[#s]]` is already `int`, so its element variable is a separate alpha decorated with the same expression. Variable uses are typed through `SymbolTable::resolve(use)` instead of looking up the name in the function, so a lambda parameter that shadows a local gets its own variable (D3-R25).

Two decisions cannot be made while constraints are generated, because they depend on solved types:

- **Undetermined element types (D3-R2).** For each `[]`, if its element type is still a variable and that variable does not occur in the enclosing function's type, nothing will ever decide it, and the literal is rejected. This reuses `OwnershipTypeRules::instantiableBy`, which already answers "can a call instantiate this variable?". It runs once, right after inference: a call instantiates a copy of the callee's type, so later rounds never decide a callee's own variables, and checking at the end gives the same answer as checking after each round.
- **The loop binder (D3-R16).** This one does need the round. For each sequence `for`, after the enclosing function's constraints are solved and before its callers are processed, let `T` be the solved element type and `E` the binder's type. If `T` is Own, or `E` is already a borrow, unify `E` with `borrow&T`; otherwise unify `E` with `T`. Once `T`'s class is known it alone decides: a known Copy `T` gives `E = T` even if the body treats `E` as a reference, which is then a type error. While `T` is still a variable the body decides: a body that only passes the binder on (`readElem(e)`) fixes `T` from the binder, and a body that adds the binder (`acc + e`) fixes `T` from it, as in the generic `total`. A generic body that keeps `E = T` by value would copy an owner at an owned instance, so the borrow checker records a requirement on the walked formal's elements, judged at each call.

## Where a sequence's class is decided

`OwnershipClassifier::classifyType` returns Own for every `TopSeq`, reading only the constructor and never the element type. The reason is the one TOP gives for a sum value: the value is a heap allocation, and its owner must release it whatever it holds. So `[1, 2, 3]` is Own even though every element is Copy (D3-R3).

The element type is read elsewhere, by the checks whose answer depends on it: whether `s[i]` may be taken by value (D3-R7), whether a slice is defined (D3-R10), what a loop binder is (D3-R16), and whether a generic callee may take the sequence (D3-R22). Each of these calls `classifyType` on the element type, so the classifier remains the single place that decides what owns. In a generic body the element type may still be a variable. Then the decision moves to each call, as TOP already does for `*p`: an element or slice taken through a borrowed formal (`(*p)[i]`), or a `Seq(α)` formal that the callee releases, records a requirement on that formal, marked as being about its elements. The requirement is judged against each actual's element type, and is inherited by an enclosing generic function that passes its own formal on.

## Destroying a sequence of owners

Every named owner still Owned when its function returns receives one destroy, and nothing else does. That is TOP's rule, and move analysis and the destruction pass apply it to sequences unchanged. A destroy releases a value by its type: for `Seq(T)` it releases each element by `T`, then the sequence itself. So `s = [alloc 1, alloc 2]` gets one destroy, and that destroy frees three allocations (D3-R5). The recursion is a Deliverable 4 concern, but this deliverable must guarantee it is always possible, which takes three rules:

1. **No element has a second owner.** An owned element may only be borrowed, never taken by value (D3-R7, D3-R20), and a loop binder over owned elements is a borrow of each one (D3-R16) that may not be stored (D3-R18). The sequence remains the only owner of its elements.
2. **No slice of owners.** A slice copies its elements. Copying an owner would create a second owner, so a slice is defined only over Copy elements (D3-R10).
3. **No owner reaches a body that cannot release it.** A destroy compiled for `Seq(α)` cannot release elements it knows nothing about. Passing a sequence of owners by value to such a callee is rejected at the call (D3-R22), the same way TOP judges a generic formal that is not disposed of.

Sequences that are never named (a literal, a call result, or a slice used once, as in `#mk()`) are not destroys. They are released right after the expression that uses them, as TOP already does for an unbound owning reference under `*`. The destruction summary counts named owners only, so `mk` and `main` in D3-R12 report 0 and 1.

## Lambdas

A lambda is represented directly, as it was in Deliverable 2. It is typed in the round of the function it appears in, and it is not generalized: a lambda value has one type (D3-R24). It is a function value and Copy (D3-R27). `--ptype` lists it under `Lambdas`, designated by its source text and position as `--psym` designates it. The call graph is unchanged and holds named functions only, so a call through a function value that may reach a lambda can have no named target. The effect summaries then let the call consume every owned actual, because a lambda takes each owned argument: it releases it or returns it. This is also what every named callee decides for an owned actual, whatever the formal's mode, so a call that may reach both a lambda and a named function gets one answer (D3-R31). Releasing an owned parameter when the lambda returns belongs to how the lambda is compiled, which is Deliverable 4. Move analysis does not walk a lambda's body when the lambda expression is evaluated, because the body runs later, on its own parameters, and anything it captures is Copy. It checks each lambda body separately instead, the way it checks a function body: an owned parameter starts Owned and may be moved at most once. The effect summaries' body walk likewise stops at a lambda, so a lambda parameter that shadows a formal is never mistaken for it. A lambda may not return a borrow, exactly as a TOP function may not (the borrow-component rule, extended to lambda results). That is what stops a borrow from escaping through a call of a lambda value, directly or through a wrapper like `apply`, without tracking which argument a lambda returns. A lambda parameter whose type is still generic when the enclosing function is solved (a lambda returned by a generic factory) is instantiated at calls nothing judges later, so the body may use it at most once, which is all an owner allows.

## The ambiguous question: what may a lambda capture?

Deliverable 2 accepts a lambda body that uses a local of its enclosing function (D2-R42) and leaves the rest to this deliverable. The handout does not decide it either: its one capture-shaped rejection, `g = (x) => x + t`, rejects a name that was never declared, which is a symbol error, not a capture rule (D3-R29). Types are not the difficulty, since a captured name resolves to the enclosing function's declaration and shares its type variable. Ownership is. A lambda is a value: it can be stored, copied, passed to another function, and called after the function that made it has moved or released the captured local.

These are the options we saw:

1. **No captures at all.** A lambda sees only its parameters and function names, so it is a closed function. This is the simplest to check and to compile, and lifting lambdas to top-level functions becomes trivial. But it rejects harmless programs like `n = #s; g = (x) => x + n;`, and it contradicts the Deliverable 2 front end, which already accepts them.
2. **Owners moved into the lambda.** `g = (x) => x + #s` would move `s` into `g`. Then `g` owns something, so a lambda would have to be Own, and copying `g`, or passing it to `apply` twice, would become a move. Every function value would no longer be Copy, an assumption the classifier, the effect summaries, and every higher-order call in TOP rely on. A lambda would also have to be destroyed, along with what it holds.
3. **Owners borrowed into the lambda.** `g` would hold a borrow of `s`. That borrow is stored in `g`, so it breaks the rule that a borrow lives only for a call or a loop. Proving that `g` is never called after `s` moves needs a lifetime analysis: tracking which values every function value may borrow from, through assignments and calls. TOP has nothing like it.
4. **Copy values only.** A lambda may capture a value only if it is Copy and contains no borrow. The captured value is copied into the lambda when the lambda expression is evaluated.

We chose option 4 (D3-R28). It keeps every lambda Copy, so no existing ownership rule changes; it needs no lifetime reasoning, because the lambda holds copies, not references; and it accepts what lambdas are typically used for here, which is closing over a count, an index, or another function. Copying at creation, rather than reading the local when the lambda runs, matters too: a lambda returned from a function would otherwise read a local whose frame is gone. The check reads only solved types, the captured declaration's class and whether its type contains a borrow, so it is an ownership type rule that runs after inference, in the same place as the other read-off rules. When the captured declaration is a generic formal, its class is decided by each call, so the capture becomes a requirement on that formal: the actual must be Copy and hold no borrow. A capture of a generic local that is not a formal, or of an enclosing lambda's generic parameter, cannot be judged by anyone later and is rejected. A program that needs an owner inside a lambda can pass it as an argument instead, where D3-R27 already gives it a clear owner.
