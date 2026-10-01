// Deliverable 2 symbol tests (REQUIREMENTS2.md): the Symbols section of each
// construct, plus the lambda non-goal.
//
// For each requirement: its positive tests (the ✓ rows of its table in
// REQUIREMENTS2.md), then one negative test whose SECTIONs are its ✗ rows,
// named exactly as the table lists them.

#include "ASTIndexExpr.h"
#include "ASTLambdaExpr.h"
#include "ASTLengthExpr.h"
#include "ASTRangeForStmt.h"
#include "ASTSeqForStmt.h"
#include "ASTSeqLitExpr.h"
#include "ASTSliceExpr.h"
#include "SOPHelper.h"

#include <initializer_list>

using namespace SOPTest;

namespace {
void rejectedWith(const std::string &program, const std::string &message) {
  CAPTURE(program);
  REQUIRE_THROWS_WITH(SOPFrontEnd::check(program), ContainsSubstring(message));
}

// `statement` goes on line 3, indented two spaces; every name but z is one of
// main's locals.
std::string withStatement(const std::string &statement) {
  return "main() {\n  var a, b, c, i, s, x, f;\n  " + statement +
         "\n  return 0;\n}\n";
}

// z is undeclared; `column` is where it starts on line 3.
void undeclaredAt(const std::string &statement, int column) {
  rejectedWith(withStatement(statement),
               "Symbol error line 3 in column " + std::to_string(column) +
                   ": z undeclared in function main");
}

// `statement` builds an N, every use of each of `names` resolves to main's
// local of that name, and main's locals are exactly its var list.
template <class N>
void namesResolve(const std::string &statement,
                  std::initializer_list<const char *> names) {
  CAPTURE(statement);
  auto checked = SOPFrontEnd::check(withStatement(statement));
  REQUIRE(ASTHelper::find_node<N>(checked.ast) != nullptr);
  auto *main = checked.symbols->getFunction("main");
  for (const char *name : names) {
    CAPTURE(name);
    auto found = uses(checked.ast.get(), name);
    REQUIRE_FALSE(found.empty());
    for (auto *use : found)
      REQUIRE(checked.symbols->resolve(use) ==
              checked.symbols->getLocal(name, main));
  }
  REQUIRE_THAT(psym(checked),
               ContainsSubstring(
                   "Locals for function main : {a, b, c, f, i, s, x}\n"));
}
} // namespace

// ===========================================================================
// D2-R3  A literal declares no names; names in its elements resolve.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R3 literal element names resolve",
          "[SOP Front End][D2-R3][pos]") {
  namesResolve<ASTSeqLitExpr>("x = [a, [b], i + c];", {"a", "b", "c", "i"});
}

TEST_CASE("SOP Front End: D2-R3 undeclared name in a literal is rejected",
          "[SOP Front End][D2-R3][neg]") {
  SECTION("an undeclared element") { undeclaredAt("x = [z];", 7); }
  SECTION("an undeclared nested element") { undeclaredAt("x = [[z]];", 8); }
  SECTION("an undeclared name in a sum element") {
    undeclaredAt("x = [1, a + z];", 14);
  }
}

// ===========================================================================
// D2-R8  An index declares no names; names in its base and index resolve.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R8 index names resolve",
          "[SOP Front End][D2-R8][pos]") {
  namesResolve<ASTIndexExpr>("x = s[i][a + b];", {"s", "i", "a", "b"});
}

TEST_CASE("SOP Front End: D2-R8 undeclared name in an index is rejected",
          "[SOP Front End][D2-R8][neg]") {
  SECTION("an undeclared base") { undeclaredAt("x = z[0];", 6); }
  SECTION("an undeclared index") { undeclaredAt("x = s[z];", 8); }
  SECTION("an undeclared inner index") { undeclaredAt("x = s[0][z];", 11); }
}

// ===========================================================================
// D2-R14  A slice declares no names; names in its base and bounds resolve.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R14 slice names resolve",
          "[SOP Front End][D2-R14][pos]") {
  namesResolve<ASTSliceExpr>("x = s[a:b];", {"s", "a", "b"});
  namesResolve<ASTSliceExpr>("x = s[i:];", {"i"});
  namesResolve<ASTSliceExpr>("x = s[:c];", {"c"});
}

TEST_CASE("SOP Front End: D2-R14 undeclared name in a slice is rejected",
          "[SOP Front End][D2-R14][neg]") {
  SECTION("an undeclared base") { undeclaredAt("x = z[1:];", 6); }
  SECTION("an undeclared start") { undeclaredAt("x = s[z:];", 8); }
  SECTION("an undeclared end") { undeclaredAt("x = s[:z];", 9); }
}

// ===========================================================================
// D2-R19  A length declares no names; names in its operand resolve.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R19 length operand names resolve",
          "[SOP Front End][D2-R19][pos]") {
  namesResolve<ASTLengthExpr>("x = #s + #a[i];", {"s", "a", "i"});
}

TEST_CASE("SOP Front End: D2-R19 undeclared name in a length is rejected",
          "[SOP Front End][D2-R19][neg]") {
  SECTION("an undeclared operand") { undeclaredAt("x = #z;", 7); }
  SECTION("an undeclared operand of a nested length") {
    undeclaredAt("x = ##z;", 8);
  }
  SECTION("an undeclared operand in a sum") { undeclaredAt("x = #a + #z;", 12); }
}

// ===========================================================================
// D2-R24  A range-for binder must resolve to a var local or parameter of its
//         function.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R24 range binder resolves to a var local",
          "[SOP Front End][D2-R24][pos]") {
  auto checked = SOPFrontEnd::check(
      "main() { var i, x; for (i : 1 .. 3) { x = i; } return x; }");
  auto *loop = ASTHelper::find_node<ASTRangeForStmt>(checked.ast);
  REQUIRE(loop != nullptr);
  REQUIRE(checked.symbols->resolve(loop->getBinder()) ==
          checked.symbols->getLocal("i", checked.symbols->getFunction("main")));
  REQUIRE_THAT(psym(checked),
               ContainsSubstring("Locals for function main : {i, x}\n"));
}

TEST_CASE("SOP Front End: D2-R24 range binder resolves to a parameter",
          "[SOP Front End][D2-R24][pos]") {
  auto checked =
      SOPFrontEnd::check("h(k) { var x; for (k : 1 .. 3) { x = k; } return x; }");
  auto *loop = ASTHelper::find_node<ASTRangeForStmt>(checked.ast);
  REQUIRE(loop != nullptr);
  REQUIRE(checked.symbols->resolve(loop->getBinder()) ==
          checked.ast->getFunctions()[0]->getFormals().at(0));
}

TEST_CASE("SOP Front End: D2-R24 range binder that is not a local of its "
          "function is rejected",
          "[SOP Front End][D2-R24][neg]") {
  SECTION("an undeclared binder") {
    rejectedWith("main() {\n  var x;\n  for (i : 1 .. 3) { x = i; }\n"
                 "  return x;\n}\n",
                 "Symbol error line 3 in column 7: i undeclared in function "
                 "main");
  }
  SECTION("a function name") {
    rejectedWith("main() {\n  var x;\n  for (main : 1 .. 3) { x = 1; }\n"
                 "  return x;\n}\n",
                 "Symbol error line 3 in column 7: main is a function, not a "
                 "loop binder");
  }
  SECTION("a local of another function") {
    rejectedWith("g() { var i; return 0; }\nmain() {\n  var x;\n"
                 "  for (i : 1 .. 3) { x = i; }\n  return x;\n}\n",
                 "Symbol error line 4 in column 7: i undeclared in function "
                 "main");
  }
  SECTION("a lambda parameter") {
    rejectedWith("main() {\n  var f, x;\n  f = (i) => i;\n"
                 "  for (i : 1 .. 3) { x = i; }\n  return x;\n}\n",
                 "Symbol error line 4 in column 7: i undeclared in function "
                 "main");
  }
}

// ===========================================================================
// D2-R25  Names in a range-for header and body resolve.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R25 range header and body names resolve",
          "[SOP Front End][D2-R25][pos]") {
  namesResolve<ASTRangeForStmt>("for (i : a .. b by c) { x = s[i]; }",
                                {"a", "b", "c", "x", "s", "i"});
}

TEST_CASE("SOP Front End: D2-R25 undeclared name in a range-for is rejected",
          "[SOP Front End][D2-R25][neg]") {
  SECTION("an undeclared low bound") {
    undeclaredAt("for (i : z .. b) { x = i; }", 11);
  }
  SECTION("an undeclared high bound") {
    undeclaredAt("for (i : a .. z) { x = i; }", 16);
  }
  SECTION("an undeclared step") {
    undeclaredAt("for (i : a .. b by z) { x = i; }", 21);
  }
  SECTION("an undeclared name in the body") {
    undeclaredAt("for (i : a .. b) { x = z; }", 25);
  }
}

// ===========================================================================
// D2-R30  A sequence-for binder follows the range-for binder rule (D2-R24).
// ===========================================================================

TEST_CASE("SOP Front End: D2-R30 sequence binder resolves to a var local",
          "[SOP Front End][D2-R30][pos]") {
  auto checked = SOPFrontEnd::check(HANDOUT);
  auto *main = checked.symbols->getFunction("main");
  auto *loop = ASTHelper::find_node<ASTSeqForStmt>(checked.ast);
  REQUIRE(loop != nullptr);
  auto *declared = checked.symbols->getLocal("e", main);
  auto varDecls =
      checked.ast->getFunctions()[0]->getDeclarations()[0]->getVars();
  REQUIRE(declared == varDecls.at(4)); // var add, s, x, r, e
  REQUIRE(checked.symbols->resolve(loop->getBinder()) == declared);
  REQUIRE_THAT(psym(checked), ContainsSubstring(
                                  "Locals for function main : {add, e, r, s, x}\n"));
}

TEST_CASE("SOP Front End: D2-R30 sequence binder resolves to a parameter",
          "[SOP Front End][D2-R30][pos]") {
  auto checked =
      SOPFrontEnd::check("g(k) { var s; for (k : s) { s = s; } return 0; }");
  auto *loop = ASTHelper::find_node<ASTSeqForStmt>(checked.ast);
  REQUIRE(loop != nullptr);
  REQUIRE(checked.symbols->resolve(loop->getBinder()) ==
          checked.ast->getFunctions()[0]->getFormals().at(0));
}

TEST_CASE("SOP Front End: D2-R30 sequence binder that is not a local of its "
          "function is rejected",
          "[SOP Front End][D2-R30][neg]") {
  SECTION("an undeclared binder") {
    rejectedWith(HANDOUT_UNDECLARED, "Symbol error line 6 in column 7: e "
                                     "undeclared in function main");
  }
  SECTION("a function name") {
    rejectedWith("main() {\n  var s;\n  for (main : s) { s = s; }\n"
                 "  return 0;\n}\n",
                 "Symbol error line 3 in column 7: main is a function, not a "
                 "loop binder");
  }
  SECTION("a local of another function") {
    rejectedWith("g() { var e; return 0; }\nmain() {\n  var s, x;\n"
                 "  for (e : s) { x = e; }\n  return 0;\n}\n",
                 "Symbol error line 4 in column 7: e undeclared in function "
                 "main");
  }
  SECTION("a lambda parameter") {
    rejectedWith("main() {\n  var f, s, x;\n  f = (e) => e;\n"
                 "  for (e : s) { x = e; }\n  return 0;\n}\n",
                 "Symbol error line 4 in column 7: e undeclared in function "
                 "main");
  }
}

// ===========================================================================
// D2-R31  Names in a sequence-for's iterated expression and body resolve.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R31 sequence and body names resolve",
          "[SOP Front End][D2-R31][pos]") {
  namesResolve<ASTSeqForStmt>("for (i : s[a:]) { x = i + b; }",
                              {"s", "a", "x", "i", "b"});
}

TEST_CASE("SOP Front End: D2-R31 undeclared name in a sequence-for is "
          "rejected",
          "[SOP Front End][D2-R31][neg]") {
  SECTION("an undeclared sequence") { undeclaredAt("for (i : z) { x = i; }", 11); }
  SECTION("an undeclared borrowed sequence") {
    undeclaredAt("for (i : &z) { x = i; }", 12);
  }
  SECTION("an undeclared name in the body") {
    undeclaredAt("for (i : s) { x = z; }", 20);
  }
}

// ===========================================================================
// D2-R37  Lambda parameters are scoped to the lambda and never become locals.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R37 lambda parameters scoped to the lambda",
          "[SOP Front End][D2-R37][pos]") {
  auto checked = SOPFrontEnd::check(HANDOUT);
  auto *main = checked.symbols->getFunction("main");
  auto *lambda = ASTHelper::find_node<ASTLambdaExpr>(checked.ast);
  REQUIRE(lambda != nullptr);

  auto params = checked.symbols->getLambdaParams(lambda);
  REQUIRE(params == lambda->getParams());
  REQUIRE(params.size() == 2);
  REQUIRE(checked.symbols->resolve(uses(checked.ast.get(), "a").at(0)) ==
          params[0]);
  REQUIRE(checked.symbols->resolve(uses(checked.ast.get(), "b").at(0)) ==
          params[1]);

  REQUIRE(checked.symbols->getLocal("a", main) == nullptr);
  REQUIRE(checked.symbols->getLocal("b", main) == nullptr);
  REQUIRE(checked.symbols->getFunctions().size() == 1);
}

TEST_CASE("SOP Front End: D2-R37 inner lambda sees outer parameter",
          "[SOP Front End][D2-R37][pos]") {
  auto checked =
      SOPFrontEnd::check("main() { var h; h = (x) => (y) => x + y; return 0; }");
  auto lambdas = collect<ASTLambdaExpr>(checked.ast.get());
  REQUIRE(lambdas.size() == 2); // outer, then inner
  REQUIRE(checked.symbols->resolve(uses(checked.ast.get(), "x").at(0)) ==
          lambdas[0]->getParams().at(0));
  REQUIRE(checked.symbols->resolve(uses(checked.ast.get(), "y").at(0)) ==
          lambdas[1]->getParams().at(0));
}

TEST_CASE("SOP Front End: D2-R37 nested lambdas in a while use active scopes",
          "[SOP Front End][D2-R37][pos]") {
  auto checked = SOPFrontEnd::check(
      "main() { var x, f; while (x > 0) { f = (x) => (y) => x + y; "
      "x = x - 1; } return x; }");
  auto *symbols = checked.symbols.get();
  auto lambdas = collect<ASTLambdaExpr>(checked.ast.get());
  auto xs = uses(checked.ast.get(), "x");
  REQUIRE(lambdas.size() == 2);
  REQUIRE(xs.size() == 5);
  auto *functionX = symbols->getLocal("x", symbols->getFunction("main"));
  REQUIRE(symbols->resolve(xs[0]) == functionX); // while condition
  REQUIRE(symbols->resolve(xs[1]) == lambdas[0]->getParams()[0]);
  REQUIRE(symbols->resolve(xs[2]) == functionX); // after both lambdas
  REQUIRE(symbols->resolve(xs[3]) == functionX);
  REQUIRE(symbols->resolve(xs[4]) == functionX); // return
  REQUIRE(symbols->resolve(uses(checked.ast.get(), "y")[0]) ==
          lambdas[1]->getParams()[0]);
  REQUIRE(symbols->getLocal("y", symbols->getFunction("main")) == nullptr);
}

TEST_CASE("SOP Front End: D2-R37 unshadowed function name resolves to the "
          "function",
          "[SOP Front End][D2-R37][pos]") {
  auto checked = SOPFrontEnd::check(
      "inc(n) { return n + 1; }\n"
      "main() { var f; f = (a) => inc(a); return 0; }\n");
  auto found = uses(checked.ast.get(), "inc");
  REQUIRE(found.size() == 1);
  REQUIRE(checked.symbols->resolve(found[0]) ==
          checked.symbols->getFunction("inc"));
}

TEST_CASE("SOP Front End: D2-R37 name not in scope is rejected",
          "[SOP Front End][D2-R37][neg]") {
  SECTION("after the lambda") {
    rejectedWith("main() {\n  var add, x;\n  add = (a, b) => a + b;\n"
                 "  x = a;\n  return x;\n}\n",
                 "Symbol error line 4 in column 6: a undeclared in function "
                 "main");
  }
  SECTION("before the lambda") {
    rejectedWith("main() {\n  var add, x;\n  x = a;\n  add = (a) => a;\n"
                 "  return x;\n}\n",
                 "Symbol error line 3 in column 6: a undeclared in function "
                 "main");
  }
  SECTION("in a sibling lambda") {
    rejectedWith("main() {\n  var f, g;\n  f = (a) => a;\n  g = (b) => a;\n"
                 "  return 0;\n}\n",
                 "Symbol error line 4 in column 13: a undeclared in function "
                 "main");
  }
  SECTION("an undeclared name in the body") {
    rejectedWith("main() {\n  var add;\n  add = (a) => a + z;\n  return 0;\n}\n",
                 "Symbol error line 3 in column 19: z undeclared in function "
                 "main");
  }
  SECTION("an undeclared name in a nested body") {
    rejectedWith("main() {\n  var add;\n  add = (a) => (b) => z;\n"
                 "  return 0;\n}\n",
                 "Symbol error line 3 in column 22: z undeclared in function "
                 "main");
  }
}

// ===========================================================================
// D2-R38  Names in one lambda's parameter list are distinct; other lists may
//         reuse them.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R38 same name in sibling lambdas accepted",
          "[SOP Front End][D2-R38][pos]") {
  REQUIRE_NOTHROW(SOPFrontEnd::check(
      "main() { var f, g; f = (a) => a; g = (a) => a + 1; return 0; }"));
}

TEST_CASE("SOP Front End: D2-R38 same name across functions accepted",
          "[SOP Front End][D2-R38][pos]") {
  REQUIRE_NOTHROW(SOPFrontEnd::check("m() { var f; f = (a) => a; return 0; }\n"
                                     "n() { var a; a = 1; return a; }\n"));
}

TEST_CASE("SOP Front End: D2-R38 repeated name in one parameter list is "
          "rejected",
          "[SOP Front End][D2-R38][neg]") {
  SECTION("two equal parameters") {
    rejectedWith("main() { var f; f = (a, a) => a; return 0; }",
                 "Symbol error line 1 in column 24: a duplicated in lambda "
                 "parameter list");
  }
  SECTION("a repeat after another parameter") {
    rejectedWith("main() { var f; f = (a, b, a) => a; return 0; }",
                 "Symbol error line 1 in column 27: a duplicated in lambda "
                 "parameter list");
  }
  SECTION("a repeat in an inner lambda") {
    rejectedWith("main() { var f; f = (x) => (a, a) => a; return 0; }",
                 "Symbol error line 1 in column 31: a duplicated in lambda "
                 "parameter list");
  }
  SECTION("three equal parameters") {
    rejectedWith("main() { var f; f = (a, a, a) => a; return 0; }",
                 "Symbol error line 1 in column 24: a duplicated in lambda "
                 "parameter list");
  }
}

// ===========================================================================
// D2-R39  A lambda parameter may shadow an outer name inside the lambda's
//         body.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R39 lambda parameter shadows outer name",
          "[SOP Front End][D2-R39][pos]") {
  auto local = SOPFrontEnd::check("main() { var x, f; f = (x) => x; return 0; }");
  auto *lambda = ASTHelper::find_node<ASTLambdaExpr>(local.ast);
  REQUIRE(lambda != nullptr);
  REQUIRE(local.symbols->resolve(uses(local.ast.get(), "x").at(0)) ==
          lambda->getParams().at(0));

  auto nested =
      SOPFrontEnd::check("main() { var g; g = (x) => (x) => x; return 0; }");
  auto lambdas = collect<ASTLambdaExpr>(nested.ast.get());
  REQUIRE(lambdas.size() == 2);
  REQUIRE(nested.symbols->resolve(uses(nested.ast.get(), "x").at(0)) ==
          lambdas[1]->getParams().at(0));

  auto param = SOPFrontEnd::check("g(x) { var f; f = (x) => x; return 0; }");
  auto *paramLambda = ASTHelper::find_node<ASTLambdaExpr>(param.ast);
  REQUIRE(param.symbols->resolve(uses(param.ast.get(), "x").at(0)) ==
          paramLambda->getParams().at(0));

  auto function =
      SOPFrontEnd::check("main() { var f; f = (main) => main; return 0; }");
  auto *functionLambda = ASTHelper::find_node<ASTLambdaExpr>(function.ast);
  REQUIRE(function.symbols->resolve(uses(function.ast.get(), "main").at(0)) ==
          functionLambda->getParams().at(0));
}

TEST_CASE("SOP Front End: D2-R39 shadowing does not reach outside the lambda",
          "[SOP Front End][D2-R39][neg]") {
  SECTION("the outer local after the lambda") {
    auto checked = SOPFrontEnd::check(
        "main() { var x, f, y; f = (x) => x; y = x; return 0; }");
    auto xs = uses(checked.ast.get(), "x"); // lambda body x, then y = x
    REQUIRE(xs.size() == 2);
    REQUIRE(checked.symbols->resolve(xs[1]) ==
            checked.symbols->getLocal("x", checked.symbols->getFunction("main")));
  }
  SECTION("the outer local before the lambda") {
    auto checked = SOPFrontEnd::check(
        "main() { var x, f, y; y = x; f = (x) => x; return 0; }");
    auto xs = uses(checked.ast.get(), "x"); // y = x, then lambda body x
    REQUIRE(xs.size() == 2);
    REQUIRE(checked.symbols->resolve(xs[0]) ==
            checked.symbols->getLocal("x", checked.symbols->getFunction("main")));
  }
  SECTION("a redeclared var") {
    rejectedWith("main() { var x, x; return 0; }",
                 "x redeclared in function main");
  }
  SECTION("a var named like a function") {
    rejectedWith("main() { var main; return 0; }",
                 "main already declared as function");
  }
}

// ===========================================================================
// D2-R40  --psym lists Lambdas and Params lines, omitted when there is no
//         lambda.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R40 psym reports lambda and parameters",
          "[SOP Front End][D2-R40][pos]") {
  REQUIRE(psym(SOPFrontEnd::check(HANDOUT)) ==
          "Functions : {main}\n"
          "Lambdas : {(a, b) => (a + b) @3:8}\n"
          "Locals for function main : {add, e, r, s, x}\n"
          "Params for lambda (a, b) => (a + b) @3:8 : {a, b}\n");
}

TEST_CASE("SOP Front End: D2-R40 psym lists nested lambdas in source order",
          "[SOP Front End][D2-R40][pos]") {
  // Outer lambda at column 20, inner at column 27.
  REQUIRE(psym(SOPFrontEnd::check(
              "main() { var h; h = (x) => (y) => x + y; return 0; }")) ==
          "Functions : {main}\n"
          "Lambdas : {(x) => (y) => (x + y) @1:20, (y) => (x + y) @1:27}\n"
          "Locals for function main : {h}\n"
          "Params for lambda (x) => (y) => (x + y) @1:20 : {x}\n"
          "Params for lambda (y) => (x + y) @1:27 : {y}\n");
}

TEST_CASE("SOP Front End: D2-R40 psym reports nothing that is not a lambda",
          "[SOP Front End][D2-R40][neg]") {
  SECTION("a program with no lambda") {
    REQUIRE(psym(SOPFrontEnd::check("main() { var x; x = 1; return x; }")) ==
            "Functions : {main}\n"
            "Locals for function main : {x}\n");
  }
  SECTION("loops and sequences without a lambda") {
    REQUIRE(psym(SOPFrontEnd::check("main() { var s, e, x; s = [1]; "
                                    "for (e : s) { x = e; } return x; }")) ==
            "Functions : {main}\n"
            "Locals for function main : {e, s, x}\n");
  }
}

// ===========================================================================
// D2-R42  Non-goal: captures, arity, and lambda types are not checked.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R42 capture and arity not checked",
          "[SOP Front End][D2-R42][pos]") {
  auto checked = SOPFrontEnd::check("main() {\n  var y, add, x;\n  y = 1;\n"
                                    "  add = (a) => a + y;\n"
                                    "  x = add(1, 2);\n  x = add(add);\n"
                                    "  return x;\n}\n");
  auto ys = uses(checked.ast.get(), "y"); // y = 1, then the captured y
  REQUIRE(ys.size() == 2);
  REQUIRE(checked.symbols->resolve(ys[1]) ==
          checked.symbols->getLocal("y", checked.symbols->getFunction("main")));
}

TEST_CASE("SOP Front End: D2-R42 capturing lambda is still checked",
          "[SOP Front End][D2-R42][neg]") {
  SECTION("a borrow as the body") {
    rejectedWith("main() {\n  var add;\n  add = (a) => &a;\n  return 0;\n}\n",
                 "Borrow error on line 3: borrow expression must be an "
                 "immediate function argument");
  }
  SECTION("a duplicate parameter beside a capture") {
    rejectedWith("main() {\n  var add, y;\n  add = (a, a) => a + y;\n"
                 "  return 0;\n}\n",
                 "Symbol error line 3 in column 12: a duplicated in lambda "
                 "parameter list");
  }
}
