# Deliverable 2 AST design

## Nodes and ownership

`ASTBuilder` keeps each new SOP construct as a distinct AST node:

| Node | Owned children |
| --- | --- |
| `ASTSeqLitExpr` | Element expressions in source order; none for `[]` |
| `ASTIndexExpr` | Base and index expressions |
| `ASTSliceExpr` | Base and any present bound expressions |
| `ASTLengthExpr` | Operand expression |
| `ASTRangeForStmt` | Binder, low, high, optional step, and body statement |
| `ASTSeqForStmt` | Binder, iterated expression, and body statement |
| `ASTLambdaExpr` | Parameter declarations in order and body expression |

Parents store children as `shared_ptr`s to maintain AST lifetimes. Getters
expose non-owning pointers to analysis passes. This AST ownership is separate
from SOP's ownership and borrowing rules. In a sequence loop, `&s` remains an
`ASTBorrowExpr` in the iterated-expression position.

## Optional parts

The slice grammar labels its optional bounds `lo` and `hi`, letting the builder
put each expression in the correct slot. An omitted bound is `nullptr`, not a
synthetic `0` or length expression. Thus `s[lo:]`, `s[:hi]`, and `s[:]` remain
distinct. A range loop likewise has a null step when `by` is absent.

## Names and resolution

Lambda parameters are `ASTDeclNode`s, like ordinary declarations, but belong to
the lambda rather than the enclosing function's local-name map. The collector
resolves each variable use by searching active lambda parameter scopes from
inner to outer, then function locals and parameters, then function names.

For each resolved use, `resolvedUses` records an `ASTVariableExpr*` to
`ASTDeclNode*` binding. `SymbolTable::resolve(use)` retrieves that exact
declaration after the active lambda scopes have been popped. This preserves
which declaration won when a lambda parameter shadows an outer name.

A `for` binder is an `ASTVariableExpr` use that must resolve to an existing
local or parameter; the loop does not declare it. Resolving an outer name in a
lambda does not itself create a runtime closure or decide capture ownership.

`getLocal(name, function)` and `getLocals(function)` still describe only the
function's flat locals and parameters. Later phases that inspect variable uses
must use `resolve(use)` to respect lambda shadowing; phases that need every
parameter declaration must also visit each lambda via `getLambdaParams(lambda)`.
Existing name-based type, call-flow, and ownership code needs that integration
before it can correctly process all lambda programs.

## Source locations

Each new node retains the line and column of its first source token:

- `[` for a sequence literal and `#` for a length expression;
- the base's first token for an index or slice;
- `for` for a loop and `(` for a lambda.

Loop binders and lambda parameters separately retain their identifier-token
locations. Symbol and weeding errors can therefore point to the relevant use
or declaration rather than only to the enclosing construct.

## Representation tradeoff

We do not rewrite either `for` form to `while` or lift lambdas into top-level
functions during AST construction. Direct nodes keep `--past` and `--psource`
faithful to the source and remain available to name resolution, weeding, and
later type and ownership passes.

This adds node and visitor cases, but avoids an early range rewrite that would
need temporaries to evaluate bounds and step once. Lambda lifting would have
to decide how outer names are captured and passed. Any such lowering belongs
after the information needed for those decisions is available.
