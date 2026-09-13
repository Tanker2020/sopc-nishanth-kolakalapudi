
| Deliverable 1     | CS 4620                     |
| ----------------- | --------------------------- |
| Parser & Programs | Course Project · pillar (a) |


# SOP Parser Requirements

These are the parser requirements for SOP’s new surface syntax: sequences (literals, indexing, length, slices), ranges and iteration, and lambdas. Each is one testable behavior; the last group of each section states what the parser deliberately leaves to later phases.

The parser’s job is to recognize the forms and preserve enough parse-tree structure for later phases. It does not type-check, lower, or execute them.


| Feature                                                                               | Requirements |
| ------------------------------------------------------------------------------------- | ------------ |
| [Sequences](#sequences-literals-indexing-length-slices)                               | R1–R15       |
| [Literals](#literals) · [Indexing](#indexing) · [Length](#length) · [Slices](#slices) | R4–R7        |
| [Ranges and iteration](#ranges-and-iteration)                                         | R16–R28      |
| [Numeric-range](#numeric-range-for) `for` · [Sequence](#sequence-for) `for`           | R19–R20      |
| [Lambdas](#lambdas)                                                                   | R29–R38      |
| [Across features](#across-features)                                                   | R39–R40      |


---



# Sequences: literals, indexing, length, slices



## Syntax



### Tokens

**R1.** `[` and `]` are each a single lexical token. They are not part of any other token.

**R2.** `#` is a single lexical token. It is not part of any other token, so `##` lexes as two `#` tokens.

**R3.** `:` is a single lexical token. It is not part of any other token.

### Literals

**R4.** A sequence literal is an expression of the form `[e1, e2, …, en]` for *n* ≥ 0. Elements are comma-separated expressions. There is no trailing-comma form; `[1, 2, ]` is a parse error. The empty literal `[]` is accepted. Either element may be any expression, including calls, arithmetic, nested sequence literals, indexing, slices, length, and parenthesized expressions.

Consequently these are accepted:

```text
s = [1, 2*2, 3];
s = [];
s = [a, f(b), x + 1];
t = [[1, 42], [3]];
```



### Indexing

**R5.** `e1[e2]` is a postfix index expression with exactly two operand expressions and no colon inside the brackets. The index operand may be any expression, so `s[0]` and `s[i + 1]` are accepted. Chained indexing `s[0][1]` is accepted and is nested postfix application.

### Length

**R6.** `#e` is a prefix length expression with exactly one operand expression. `#` has no postfix form; `s#` is a parse error. The operand may be any expression, including a parenthesized slice, so `#s` and `#(s[1:3])` are accepted even `#(1+3)` is accepted due to this being a type error not parse error.

### Slices

**R7.** A slice is a postfix expression `e[start?:end?]` with exactly one colon inside the brackets. Either bound may be omitted. Either present bound may be any expression. There is no three-component form; `s[1:2:3]` is a parse error. s[s[1:2]:s[3:4]] is accepted as its a type error.

Consequently these are accepted:

```text
x = s[lo:hi];
x = s[i+1:];
x = s[:#s];
x = s[:];
x = s[:][:]...
```



## Precedence and associativity

**R8.** Indexing and slicing are postfix forms. They bind as tightly as function application and tighter than every prefix form (`#`, `*` dereference, `&`, and the negative literal `-NUMBER`) and every binary operator (`*`, `/`, `+`, `-`, `>`, `==`, `!=`).


| Input         | Parses as         |
| ------------- | ----------------- |
| `f(s)[1]`     | `(f(s))[1]`       |
| `s[0][1]`     | `(s[0])[1]`       |
| `s[0] + s[1]` | `(s[0]) + (s[1])` |


**R9.** `#` is prefix. Because postfix binds tighter than prefix, `#s[0]` parses as `#(s[0])`, not `(#s)[0]`. This is the same rule as existing TOP `*p()`, which parses as `*(p())`. Explicit parentheses override this: `(#s)[0]` parses as an index whose base is a length.

## Parse structure



### Literal nodes

**R10.** Each sequence literal yields one sequence-literal node whose children are, in order, the element expressions. Nested literals yield nested nodes. The empty literal `[]` yields a sequence-literal node with no children.

### Index vs slice nodes

**R11.** Each index expression yields one index node whose two children are, in order, the base and the index. Each slice expression yields one slice node whose children are the base and the optional start and end bounds. An index node is distinguishable from a slice node: the colon is not lost in the structure.

> `s[0]` is an index. `s[0:1]` is a slice.



### Length nodes

**R12.** Each length expression yields one length node whose child is the operand. Nested postfix and prefix forms yield nested nodes according to R8 and R9.

## Non-goals (deferred to later phases)

**R13.** The parser accepts sequence literals, indexes, slices, and length with operands of any syntactic form, including ones that cannot be sequences or integers (`#f` where `f` is a function, `[1][true]`). Operand typing is a type-checking concern.

**R14.** The parser assigns no meaning to `#`, indexing, or slicing. Whether an index is in bounds, whether a slice copies, or how a literal is allocated is a semantic or runtime question.

**R15.** Adding sequence syntax changes the parse of no existing TOP program. Every program in the inherited TOP parser test suite parses as before.

---



# Ranges and iteration



## Syntax



### Tokens

**R16.** `for` is a single lexical token (a keyword). It is not an `IDENTIFIER`.

**R17.** `..` is a single lexical token. It is not two `.` tokens.

**R18.** `by` is a single lexical token (a keyword). It is not an `IDENTIFIER`.

### Numeric-range `for`

**R19.** `for (i : e1 .. e2) s` is a statement. `i` is an identifier; `e1` and `e2` are expressions (the range endpoints); `s` is a statement (the body). An optional stride clause `by e3` may appear once after the high endpoint. There is no second `by`; `for (i : 1 .. 5 by 2 by 3) { x = i; }` is a parse error. Either endpoint or the stride may be any expression.

Consequently these are accepted:

```text
for (i : min() .. hi) { x = i; }
for (i : lo .. hi by 2*f()) { x = i; }
```



### Sequence `for`

**R20.** `for (e : e1) s` is a statement (sequence iteration). `e` is an identifier; `e1` is any expression, including a borrow. This form contains no `..` token.

Consequently these are accepted:

```text
for (e : s) { x = e; }
for (e : &s) { x = e; }
```



### `..` is not an expression

**R21.** `..` has no expression form. `x = 1 .. 5;` is a parse error. The neighboring accepted form is a range `for` header, e.g. `for (i : 1 .. 5) { x = i; }`.

### Loop body

**R22.** The loop body is any statement, matching existing `while` and `if`. A block is accepted; a single assignment is also accepted. `return` remains only a function’s final statement, as in TOP, so a nested `return` inside `for` is a parse error.

## Precedence and associativity

**R23.** `for` is a statement, not an expression, and does not participate in the expression-precedence ladder. Expressions inside the header (endpoints, stride, iterated expression) use the ordinary expression grammar, including sequence, call, and borrow forms.

## Parse structure



### Range-for node

**R24.** Each numeric-range `for` yields one range-for node whose children are, in order, the loop variable, the low expression, the high expression, the optional stride expression, and the body. Nested nodes follow R19.

### Sequence-for node

**R25.** Each sequence `for` yields one sequence-for node whose children are, in order, the loop variable, the iterated expression, and the body. A range-for node is distinguishable from a sequence-for node: the presence of `..` is not lost in the structure.

## Non-goals (deferred to later phases)

**R26.** The parser accepts `for (e : &s)` regardless of whether `s` denotes a sequence, and accepts range endpoints of any syntactic form. Whether those expressions have the right type is a type-checking concern.

**R27.** The parser assigns no meaning to `for` or `..`. Whether the loop variable is in scope, how a range desugars to `while`, or whether iteration moves or borrows the sequence is a later-phase question.

**R28.** Adding `for` and `..` changes the parse of no existing TOP program. Every program in the inherited TOP parser test suite parses as before.

---



# Lambdas



## Syntax

**R29.** `=>` is a single lexical token. It is not part of any other token, so it does not lex as `=` followed by `>`. It is distinct from existing case `->`.

**R30.** `(x1, …, xn) => e` is an expression with *n* ≥ 1 identifiers as parameters and a single expression `e` as the body. There is no empty-parameter form; `() => 5` is a parse error. There is no block or `return` body; `(x) => { return x; }` is a parse error.

Consequently these are accepted:

```text
f = (x) => x + 1;
g = (x, y) => f(x) + y;
h = (x) => (y) => x + y;
```

**R31.** A lambda used as the callee of a call must be parenthesized, so `((x) => x + 1)(5)` is accepted as a call. A lambda is not a parenthesized expression followed by `=>` in some other sense: the `=>` token is required.

## Precedence and associativity

**R32.** `=>` binds looser than every existing TOP operator and looser than indexing, slicing, length, call, dereference, and borrow. Explicit parentheses around a lambda override this so that the lambda can be an operand of a tighter form, as in R31.


| Input                | Parses as                |
| -------------------- | ------------------------ |
| `(x) => x + 1`       | `(x) => (x + 1)`         |
| `(x, y) => f(x) + y` | `(x, y) => ((f(x)) + y)` |


**R33.** `=>` is right-associative: `(x) => (y) => x + y` parses as `(x) => ((y) => (x + y))`. Explicit parentheses override this: `((x) => x) => y` is a parse error unless the left-hand side is a legal parameter list, which it is not.

## Parse structure

**R34.** Each lambda yields one lambda node whose children are, in order, the parameter identifiers and the body expression. Nested lambdas yield nested nodes according to R33.

**R35.** A lambda node is distinguishable from a parenthesized expression and from a call. The `=>` token is not lost in the structure.

> `(x) => x + 1` is a lambda.  
> `((x) => x + 1)(5)` is a call whose callee is a parenthesized lambda.



## Non-goals (deferred to later phases)

**R36.** The parser accepts lambda bodies and parameters of any syntactic form. Whether a lambda’s type is well-formed, what it captures, or how it desugars to a top-level function is a later-phase question.

**R37.** The parser assigns no meaning to `=>`. Whether the body is evaluated now or when the lambda is applied is a semantic question.

**R38.** Adding lambdas changes the parse of no existing TOP program. Every program in the inherited TOP parser test suite parses as before.

---



# Across features



## Non-goals (deferred to later phases)

**R39.** Programs that use the new SOP syntax are required only to parse. Failure in AST construction, name resolution, type checking, ownership, or code generation is expected in this deliverable.

**R40.** Combining sequence syntax with lambdas and `for` is accepted whenever each subform is accepted, e.g. a lambda whose body is a sequence literal, or a `for` whose iterated expression is a slice. No extra restriction is imposed at parse time.