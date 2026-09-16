
| Deliverable 1     | CS 4620                     |
| ----------------- | --------------------------- |
| Parser & Programs | Course Project · pillar (a) |


# SOP Parser Requirements

These are the parser requirements for SOP’s new surface syntax: sequences (literals, indexing, length, slices), ranges and iteration, and lambdas. Each is one testable behavior; the last group of each section states what the parser deliberately leaves to later phases.

The parser’s job is to recognize the forms and produce a **concrete parse tree (CST)**: rule nodes plus token children (`[`, `]`, `,`, `:`, `=`, `;`, and so on). Dropping punctuation and building the compiler AST is a later deliverable. The parser does not type-check, lower, or execute the forms.


| Feature                                                                               | Requirements |
| ------------------------------------------------------------------------------------- | ------------ |
| [Sequences](#sequences-literals-indexing-length-slices)                               | R1–R15       |
| [Literals](#literals) · [Indexing](#indexing) · [Length](#length) · [Slices](#slices) | R4–R7        |
| [Ranges and iteration](#ranges-and-iteration)                                         | R16–R27      |
| [Numeric-range](#numeric-range-for) `for` · [Sequence](#sequence-for) `for`           | R19–R20      |
| [Lambdas](#lambdas)                                                                   | R28–R37      |
| [Across features](#across-features)                                                   | R38–R39      |
| [Considered and rejected](#considered-and-rejected)                                   | —            |


---



# Sequences: literals, indexing, length, slices



## Syntax



### Tokens

**R1.** `[` and `]` are each a single lexical token. They are not part of any other token.

**R2.** `#` is a single lexical token. It is not part of any other token, so `##` lexes as two `#` tokens.

**R3.** `:` is a single lexical token. It is not part of any other token.

### Literals

**R4.** A sequence literal is an expression of the form `[e1, e2, …, en]` for *n* ≥ 0. Elements are comma-separated expressions. There is no trailing-comma form; `[1, 2, ]` is a parse error. The empty literal `[]` is accepted. Each element may be any expression, including calls, arithmetic, nested sequence literals, indexing, slices, length, and parenthesized expressions. Whether those elements have sequence-element types is a type-checking concern.

Consequently these are accepted:

```text
s = [1, 2*2, 3];
s = [];
s = [a, f(b), x + 1];
t = [[1, 42], [3]];
```



### Indexing

**R5.** `e1[e2]` is a postfix index expression with exactly two operand expressions and no colon inside the brackets. The index operand may be any expression, so `s[0]` and `s[i + 1]` are accepted. Chained indexing `s[0][1]` is accepted and is nested postfix application. Whether the base denotes a sequence, or the index an integer, is a type-checking concern.

### Length

**R6.** `#e` is a prefix length expression with exactly one operand expression. `#` has no postfix form; `s#` is a parse error. The operand may be any expression, including a parenthesized slice, so `#s` and `#(s[1:3])` are accepted. `#(1+3)` is also accepted: that is a type error, not a parse error.

### Slices

**R7.** A slice is a postfix expression `e[start?:end?]` with exactly one colon inside the brackets. Either bound may be omitted. Either present bound may be any expression. There is no three-component form; `s[1:2:3]` is a parse error. Nested slices as bounds, e.g. `s[s[1:2]:s[3:4]]`, are accepted: that is a type error, not a parse error.

Consequently these are accepted:

```text
x = s[lo:hi];
x = s[i+1:];
x = s[:#s];
x = s[:];
x = s[:][:];
```



## Precedence and associativity

**R8.** Indexing and slicing are postfix forms at the **same tightness** as function application and **as each other**. They are not ranked above or below calls, and they are not ranked against each other the way `*` is ranked above `+`. A mixed postfix chain associates left to right. A single `[…]` is an index or a slice by structure: no colon → index (R5), one colon → slice (R7). Lookahead on that colon picks the form; precedence does not. They bind tighter than the general prefix forms (`#`, `*` dereference, and `&`) and every binary operator (`*`, `/`, `+`, `-`, `>`, `==`, `!=`). TOP's existing `-NUMBER` form is an atomic negative-number expression rather than a general prefix operator, so postfix syntax may apply to that completed expression: `-1[0]` parses as `(-1)[0]`. That prefix/binary split is the one grammar order must enforce.


| Input          | Parses as          |
| -------------- | ------------------ |
| `f(s)[1]`      | `(f(s))[1]`        |
| `s[0][1]`      | `(s[0])[1]`        |
| `s[0:1][2]`    | `(s[0:1])[2]`      |
| `s[0][1:2]`    | `(s[0])[1:2]`      |
| `s[0:1][2:3]`  | `(s[0:1])[2:3]`    |
| `s[s[0]:s[1]]` | `s[(s[0]):(s[1])]` |
| `*s[0]`        | `*(s[0])`          |
| `&s[0][1]`     | `&((s[0])[1])`     |
| `*f(s)[0]`     | `*((f(s))[0])`     |
| `-1[0]`        | `(-1)[0]`          |
| `s[0] + s[1]`  | `(s[0]) + (s[1])`  |
| `2 * s[0]`     | `2 * (s[0])`       |
| `s[i + 1]`     | `s[(i + 1)]`       |


**R9.** `#` is prefix. Because postfix binds tighter than prefix, `#s[0]` parses as `#(s[0])`, not `(#s)[0]`. This is the same rule as existing TOP `*p()`, which parses as `*(p())`. Explicit parentheses override this: `(#s)[0]` parses as an index whose base is a length.

## Parse structure

These are CSTs. `=` is a token child of `assignStmt`, not the root. The left `expr` is the target; the right `expr` is the literal, index, slice, or length.

### Literal CST

**R10.** A sequence literal is one `expr` alternative whose children are the `'['` token, then zero or more element `expr`s separated by `','` tokens, then the `']'` token. Nested literals are nested `expr`s. Empty `[]` still has the two bracket tokens; it is not a node with no children. Assignment wrapping the literal is `assignStmt`, not `=`.

`x = [1, 2];`

```text
assignStmt
├── expr                  (variable)
│   └── IDENTIFIER "x"
├── '='
├── expr                  (sequence literal)
│   ├── '['
│   ├── expr              (number)
│   │   └── NUMBER "1"
│   ├── ','
│   ├── expr              (number)
│   │   └── NUMBER "2"
│   └── ']'
└── ';'
```

`x = [];` is the same `assignStmt` shape with the right `expr` equal to `'['` then `']'` and no element `expr`s.

### Index vs slice CST

**R11.** An index is one postfix `expr` whose children are, in order: the base `expr`, `'['`, the index `expr`, `']'`. A slice is a different postfix `expr` whose children are the base `expr`, `'['`, an optional start `expr`, a required `':'` token, an optional end `expr`, and `']'`. The two are distinguishable in the CST because the colon token is a child of the slice and is not a child of the index. Chained postfix forms nest left-associatively (R8): the left child of the outer `expr` is another postfix `expr`.

`s[0]` (index):

```text
expr                      (index)
├── expr                  (variable)
│   └── IDENTIFIER "s"
├── '['
├── expr                  (number)
│   └── NUMBER "0"
└── ']'
```

`s[0:1]` (slice):

```text
expr                      (slice)
├── expr                  (variable)
│   └── IDENTIFIER "s"
├── '['
├── expr                  (number)
│   └── NUMBER "0"
├── ':'
├── expr                  (number)
│   └── NUMBER "1"
└── ']'
```

`s[:]` is a slice whose children are the base `expr`, `'['`, `':'`, `']'` (no start or end `expr`).

### Length CST

**R12.** A length is one prefix `expr` whose children are the `'#'` token and then the operand `expr`. Nested postfix and prefix forms nest according to R8 and R9, so `#s[0]` is a length whose operand is an index, not an index of a length.

`#s[0]`:

```text
expr                      (length)
├── '#'
└── expr                  (index)
    ├── expr              (variable)
    │   └── IDENTIFIER "s"
    ├── '['
    ├── expr              (number)
    │   └── NUMBER "0"
    └── ']'
```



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

**R19.** `for (i : e1 .. e2) b` is a statement. `i` is an identifier; `e1` and `e2` are expressions (the range endpoints); `b` is a **statement** (the body), the same class as a `while` or `if` body: a block, a bare assignment, `output`, a nested `for`, and so on. An optional stride clause `by e3` may appear once after the high endpoint. There is no second `by`; `for (i : 1 .. 5 by 2 by 3) { x = i; }` is a parse error. Either endpoint or the stride may be any expression. Whether those expressions are integers is a type-checking concern.

Consequently these are accepted:

```text
for (i : min() .. hi) { x = i; }
for (i : lo .. hi by 2*f()) { x = i; }
```



### Sequence `for`

**R20.** `for (e : e1) b` is a statement (sequence iteration). `e` is an identifier; `e1` is any expression, including a borrow; `b` is a **statement**, as in R19. This form contains no `..` token. Whether `e1` denotes a sequence is a type-checking concern (R26).

Consequently these are accepted:

```text
for (e : s) { x = e; }
for (e : &s) { x = e; }
```



### `..` is not an expression

**R21.** `..` has no expression form, and cannot stand alone by itself. `x = 1 .. 5;` is a parse error. The neighboring accepted form is a range `for` header, e.g. `for (i : 1 .. 5) { x = i; }`.

### Loop body

**R22.** The loop body is a `statement`, matching `while` and `if`. The catalog’s `{ x = i; }` is one legal body (a `blockStmt` is a `statement`); it is not a requirement that the body be braced. Consequently `for (i : 1 .. 5) { x = i; }`, `for (i : 1 .. 5) x = i;`, and `for (i : 1 .. 5) output i;` are all accepted, as is the same choice for sequence `for` (R20). `return` remains only a function’s final statement, as in TOP, so `for (i : 1 .. 5) { return i; }` is still a parse error.

## Precedence and associativity

**R23.** `for` is a statement, not an expression, and does not participate in the expression-precedence ladder. Expressions inside the header (endpoints, stride, iterated expression) use the ordinary expression grammar, including sequence, call, and borrow forms.

## Parse structure

These are CSTs. A `statement` contains a `rangeForStmt` or `seqForStmt`; that loop-rule node contains the header tokens and expressions plus a nested body `statement`. The body `statement` contains a `blockStmt` when the source uses braces.

### Range-for CST

**R24.** A numeric-range `for` appears beneath `statement` as a `rangeForStmt` child. The `rangeForStmt` children include, in order: `'for'`, `'('`, the loop-variable `IDENTIFIER`, `':'`, the low `expr`, `'..'`, the high `expr`, an optional `'by'` plus stride `expr`, `')'`, and the body `statement`. Nested expressions and the body keep their own CSTs (R19). When the body is a block, the body `statement` contains a `blockStmt`; when it is a bare assignment, the body `statement` contains an `assignStmt`.

`for (i : 1 .. 5 by 2) { x = i; }`:

```text
statement
└── rangeForStmt
    ├── 'for'
    ├── '('
    ├── IDENTIFIER "i"
    ├── ':'
    ├── expr              (number)
    │   └── NUMBER "1"
    ├── '..'
    ├── expr              (number)
    │   └── NUMBER "5"
    ├── 'by'
    ├── expr              (number)
    │   └── NUMBER "2"
    ├── ')'
    └── statement
        └── blockStmt     (block)
```

Without `by`, the `'by'` token and stride `expr` are absent; `'..'` is still present.

### Sequence-for CST

**R25.** A sequence `for` appears beneath `statement` as a `seqForStmt` child. The `seqForStmt` children include, in order: `'for'`, `'('`, the loop-variable `IDENTIFIER`, `':'`, the iterated `expr`, `')'`, and the body `statement`. It is distinguishable from a range-for in the CST because `'..'` is not a child. `for (e : &s)` has the iterated `expr` as a borrow (`'&'` plus `expr`), not a range.

`for (e : s) { x = e; }`:

```text
statement
└── seqForStmt
    ├── 'for'
    ├── '('
    ├── IDENTIFIER "e"
    ├── ':'
    ├── expr              (variable)
    │   └── IDENTIFIER "s"
    ├── ')'
    └── statement
        └── blockStmt     (block)
```



## Non-goals (deferred to later phases)

**R26.** The parser accepts `for (e : &s)` regardless of whether `s` denotes a sequence, and accepts range endpoints and iterated expressions of any syntactic form — including `for (e : 1) { x = e; }`. Whether those expressions have the right type is a type-checking concern.

**R27.** The parser assigns no meaning to `for` or `..`. Whether the loop variable is in scope, how a range desugars to `while`, or whether iteration moves or borrows the sequence is a later-phase question.

---



# Lambdas



## Syntax

**R28.** `=>` is a single lexical token. It is not part of any other token, so it does not lex as `=` followed by `>`. It is distinct from existing case `->`.

**R29.** `(x1, …, xn) => e` is an expression with *n* ≥ 1 identifiers as parameters and a single expression `e` as the body. There is no empty-parameter form; `() => 5` is a parse error. There is no block or `return` body; `(x) => { return x; }` is a parse error. Whether the body’s type is well-formed, what the lambda captures, or how it desugars is a later-phase question (R35).

Consequently these are accepted:

```text
f = (x) => x + 1;
g = (x, y) => f(x) + y;
h = (x) => (y) => x + y;
```

**R30.** A lambda used as the callee of a call must be parenthesized, so `((x) => x + 1)(5)` is accepted as a call. A lambda is not a parenthesized expression followed by `=>` in some other sense: the `=>` token is required.

## Precedence and associativity

**R31.** `=>` binds looser than every existing TOP operator and looser than indexing, slicing, length, call, dereference, and borrow. Explicit parentheses around a lambda override this so that the lambda can be an operand of a tighter form, as in R30.


| Input                | Parses as                |
| -------------------- | ------------------------ |
| `(x) => x + 1`       | `(x) => (x + 1)`         |
| `(x, y) => f(x) + y` | `(x, y) => ((f(x)) + y)` |
| `(x) => x(5)`        | `(x) => ((x)(5))`        |


**R32.** `=>` is right-associative: `(x) => (y) => x + y` parses as `(x) => ((y) => (x + y))`. Explicit parentheses override this: `((x) => x) => y` is a parse error unless the left-hand side is a legal parameter list, which it is not.

## Parse structure

These are CSTs. `'('`, `','`, `')'`, and `'=>'` are token children of the lambda `expr`.

**R33.** A lambda is one `expr` alternative whose children are, in order: `'('`, one or more `IDENTIFIER` parameters separated by `','` tokens, `')'`, `'=>'`, and the body `expr`. Nested lambdas nest according to R32: the body `expr` of the outer lambda is itself a lambda.

`(x) => x + 1`:

```text
expr                      (lambda)
├── '('
├── IDENTIFIER "x"
├── ')'
├── '=>'
└── expr                  (additive)
    ├── expr              (variable)
    │   └── IDENTIFIER "x"
    ├── '+'
    └── expr              (number)
        └── NUMBER "1"
```

**R34.** A lambda is distinguishable from a parenthesized expression and from a call because `'=>'` is a token child of the lambda `expr`. A parenthesized expression is `'('` `expr` `')'` with no `'=>'`. A call is a postfix `expr` with `'('` … `')'` after a callee `expr`.

`(x) => x + 1` is a lambda (R33).

`(x) => x(5)` is a lambda whose body is a call (postfix application binds tighter than `=>`):

```text
expr                      (lambda)
├── '('
├── IDENTIFIER "x"
├── ')'
├── '=>'
└── expr                  (call)
    ├── expr              (variable)
    │   └── IDENTIFIER "x"
    ├── '('
    ├── expr              (number)
    │   └── NUMBER "5"
    └── ')'
```

`((x) => x + 1)(5)` is a call whose callee is a parenthesized lambda:

```text
expr                      (call)
├── expr                  (paren)
│   ├── '('
│   ├── expr              (lambda)
│   │   ├── '('
│   │   ├── IDENTIFIER "x"
│   │   ├── ')'
│   │   ├── '=>'
│   │   └── expr          (additive …)
│   └── ')'
├── '('
├── expr                  (number)
│   └── NUMBER "5"
└── ')'
```



## Non-goals (deferred to later phases)

**R35.** The parser accepts lambda *bodies* of any expression form. Parameter lists remain identifiers (R29). Whether a lambda’s type is well-formed, what it captures, or how it desugars to a top-level function is a later-phase question.

**R36.** The parser assigns no meaning to `=>`. Whether the body is evaluated now or when the lambda is applied is a semantic question.

**R37.** Adding lambdas changes the parse of no existing TOP program. Every program in the inherited TOP parser test suite parses as before.

---



# Across features



## Non-goals (deferred to later phases)

**R38.** Programs that use the new SOP syntax are required only to parse. Failure in AST construction, name resolution, type checking, ownership, or code generation is expected in this deliverable.

**R39.** Combining sequence syntax with lambdas and `for` is accepted whenever each subform is accepted, e.g. a lambda whose body is a sequence literal, or a `for` whose iterated expression is a slice. No extra restriction is imposed at parse time.

---



# Considered and rejected

These are design alternatives looked at and dropped. They are not requirements.

## Sequences

**One rule for index and slice.** We considered `expr '[' expr? ':'? expr? ']'` so both `s[0]` and `s[lo:hi]` shared a single alternative. That rule also matches `s[0 1]` (two expressions, colon skipped) and yields one node type, so the colon is easy to lose. Dropped in favor of two alternatives (R5, R7, R11): index requires an expression and forbids a colon; slice requires a colon. ANTLR lookahead on that colon picks the derivation. We also considered giving indexing higher precedence than slicing; that is the wrong tool. Both are postfix at the same tightness as calls. The discriminator is structure, not the `*` vs `+` ladder.

**A postfix loop instead of left recursion.** We considered `expr ('[' … ']')+` so `s[0][1]` would be one `expr` with a list of tails. That flattens the CST into a 2-D-looking form, which R5 rejects. Combining that `+` with left-recursive `expr` is worse: `s[0][1]` has two derivations (flat vs nested). Dropped. Chaining uses the same left recursion as `expr '(' … ')'` (`#funAppExpr`). `*` / `+` stay *inside* a construct (element lists, optional bounds), not around the `expr` being chained.

**Sequence literal as a prefix operator.** `'[' (expr (',' expr)*)? ']'` starts with `[`, so it can look like `#s`. We considered classifying it as prefix. Dropped: `[1, 2]` is a primary (a value), like `NUMBER` or `(expr)`, not an operator applied to an operand. Indexing `s[0]` is the postfix operator that uses the same characters.

**Length as postfix.** We considered C-like `s#`. The catalog rejects `x = s#`. Length stays prefix `#e` (R6), analogous to `*p`. Nested `##s` may parse as `#(#s)` and fail later as a type error.

**Named bracket nonterminals.** We considered `leftBracket (expr (',' expr)*)? rightBracket` with parser rules for every punctuator. Dropped: `[` is a token, not a phrase. Existing TOP inlines `'('` `','` `';'`. Keywords and sticky multi-character ops (`for`, `=>`, `..`) still get named lexer tokens; punctuation need not.

**Four top-level sequence features.** We considered separate requirement chapters for literals, indexing, length, and slices, each with its own precedence and non-goals. Dropped: `#s[0]` and `f(s)[1]` are shared (R8–R9). The four forms are subsections under one Sequences feature, matching the handout.

## Ranges and iteration

**A generic** `for`**, then ranges inside it.** We considered “first add looping, then add range syntax in the header.” Dropped: SOP does not add a general `for` that later grows a `..` clause. There are two headers (R19 vs R20). `..` is not a free expression (R21).

**Loop variable as any** `expr`**.** Assignment is `expr '=' expr` because `*p = 1` must parse. We considered the same for `for (e : s)`. Dropped: `e` is a binding (a new name), like a parameter, not an l-value. `for (1 : s)` and `for (*p : s)` should fail to parse. `IDENTIFIER` only (R19–R20). Whether `s` is a sequence remains a non-goal (R26).

**Block-only loop bodies.** We considered requiring `blockStmt` because every catalog `for` example is written `{ x = i; }`. Dropped: the catalog never rejects a non-block body, and the handout says not to overconstrain from the specifics of the examples. `while` and `if` already take any `statement`; a block is one statement. Grammar uses `statement` (R22). `return` is still not a `statement`, so it cannot appear in the body.

`**..` as an expression.** We considered `e1 .. e2` anywhere, so `x = 1 .. 5` would parse. The catalog rejects that. Ranges exist only in a numeric `for` header.

**Desugaring** `for` **in the parse tree.** We considered rewriting `for` to `while` (or ranges to calls) while walking the CST. Dropped: the CST must preserve `for` / `..` / `by` (R24–R25). Desugaring is AST work in a later deliverable.

`**by` only special inside `for`.** We considered not making `by` a keyword so `var by;` keeps parsing. Dropped for a simpler grammar that matches `while` / `if` as keywords (R18). If an inherited test uses `by` as a name, we update it.

## Lambdas

**Block bodies and empty parameter lists.** We considered JS-style `(x) => { return x; }` and `() => 5`. The catalog rejects both. Body is an expression; at least one `IDENTIFIER` parameter (R29).

**Unifying lambdas with parenthesized expressions.** We considered treating `(x) => x + 1` as a paren-expr plus a trailing `=>`. Dropped: that collides with calls and hides `=>` in the tree. Lambda is its own node (R34). A lambda used as a callee is parenthesized: `((x) => x + 1)(5)`.

**Tighter lambda precedence.** We considered letting `=>` bind like `*` or `+`. Dropped: then `(x) => x + 1` would be `((x) => x) + 1`. Lowest precedence and right-associativity (R31–R32) make the catalog nested lambdas and `f(x) + y` bodies parse as intended.

**CST-level lambda desugaring.** `ASTProgram::addFunction` is an AST hook. Rewriting lambdas to named functions in the parse tree would destroy the structure R33 requires. Dropped until a later deliverable.

## Requirements vs implementation

**ANTLR fragments in this file.** We considered writing R4 as `'[' (expr (',' expr)*)? ']'` inside the requirements. Dropped: this document specifies source behavior, not `TOP.g4`. The productions belong in the grammar; tests evidence the R-rules.
