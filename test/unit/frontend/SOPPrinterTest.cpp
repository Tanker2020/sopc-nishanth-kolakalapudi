// Deliverable 2 printing and visualization tests (REQUIREMENTS2.md).
//
// For each requirement: its positive tests (the ✓ rows of its table in
// REQUIREMENTS2.md), then one negative test whose SECTIONs are its ✗ rows,
// named exactly as the table lists them. Expected text is written out
// by hand: statements inside main print at indentation 2, a loop body 2 deeper.

#include "GeneralHelper.h"
#include "SOPHelper.h"

using namespace SOPTest;

// ===========================================================================
// D2-R2  A literal prints as [e1, e2, ...], and [] prints as [].
// ===========================================================================

TEST_CASE("SOP Front End: D2-R2 literal prints normalized",
          "[SOP Front End][D2-R2][pos]") {
  auto out = printed("  s = [1, 2*2, 3];\n  s = [];\n  t = [[1, 42], [3]];");
  REQUIRE_THAT(out, ContainsSubstring("  s = [1, (2 * 2), 3];\n"));
  REQUIRE_THAT(out, ContainsSubstring("  s = [];\n"));
  REQUIRE_THAT(out, ContainsSubstring("  t = [[1, 42], [3]];\n"));
}

TEST_CASE("SOP Front End: D2-R2 literal does not print like its neighbors",
          "[SOP Front End][D2-R2][neg]") {
  SECTION("a parenthesized expression") {
    auto out = printed("  s = (1);");
    REQUIRE_THAT(out, ContainsSubstring("  s = 1;\n"));
    REQUIRE_THAT(out, !ContainsSubstring("[1]"));
  }
  SECTION("an index") {
    auto out = printed("  s = t[0];");
    REQUIRE_THAT(out, ContainsSubstring("  s = t[0];\n"));
    REQUIRE_THAT(out, !ContainsSubstring("= [0]"));
  }
}

// ===========================================================================
// D2-R7  An index prints as base[index].
// ===========================================================================

TEST_CASE("SOP Front End: D2-R7 index prints normalized",
          "[SOP Front End][D2-R7][pos]") {
  auto out = printed("  x = s[i + 1];\n  x = s[0][1];\n  x = f(s)[1];");
  REQUIRE_THAT(out, ContainsSubstring("  x = s[(i + 1)];\n"));
  REQUIRE_THAT(out, ContainsSubstring("  x = s[0][1];\n"));
  REQUIRE_THAT(out, ContainsSubstring("  x = f(s)[1];\n"));
}

TEST_CASE("SOP Front End: D2-R7 index does not print like its neighbors",
          "[SOP Front End][D2-R7][neg]") {
  SECTION("a call with an index argument") {
    auto out = printed("  x = f(s[1]);");
    REQUIRE_THAT(out, ContainsSubstring("  x = f(s[1]);\n"));
    REQUIRE_THAT(out, !ContainsSubstring("f(s)[1]"));
  }
  SECTION("a slice with a missing end") {
    auto out = printed("  x = s[0:];");
    REQUIRE_THAT(out, !ContainsSubstring("  x = s[0];\n"));
  }
}

// ===========================================================================
// D2-R13  A slice prints base[start:end]; the colon always prints.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R13 slice prints with missing bounds",
          "[SOP Front End][D2-R13][pos]") {
  auto out =
      printed("  x = s[lo:hi];\n  x = s[i+1:];\n  x = s[:hi];\n  x = s[:];");
  REQUIRE_THAT(out, ContainsSubstring("  x = s[lo:hi];\n"));
  REQUIRE_THAT(out, ContainsSubstring("  x = s[(i + 1):];\n"));
  REQUIRE_THAT(out, ContainsSubstring("  x = s[:hi];\n"));
  REQUIRE_THAT(out, ContainsSubstring("  x = s[:];\n"));
}

TEST_CASE("SOP Front End: D2-R13 slice does not print like its neighbors",
          "[SOP Front End][D2-R13][neg]") {
  SECTION("an index") {
    auto out = printed("  x = s[0];");
    REQUIRE_THAT(out, ContainsSubstring("  x = s[0];\n"));
    REQUIRE_THAT(out, !ContainsSubstring("s[0:]"));
  }
  SECTION("a sequence literal") {
    auto out = printed("  x = [0];");
    REQUIRE_THAT(out, ContainsSubstring("  x = [0];\n"));
    REQUIRE_THAT(out, !ContainsSubstring(":"));
  }
}

// ===========================================================================
// D2-R18  A length prints as #operand, so #(s[1:3]) prints #s[1:3].
// ===========================================================================

TEST_CASE("SOP Front End: D2-R18 length prints normalized",
          "[SOP Front End][D2-R18][pos]") {
  auto out = printed("  x = #s;\n  x = #(s[1:3]);\n  x = ##s;");
  REQUIRE_THAT(out, ContainsSubstring("  x = #s;\n"));
  REQUIRE_THAT(out, ContainsSubstring("  x = #s[1:3];\n"));
  REQUIRE_THAT(out, ContainsSubstring("  x = ##s;\n"));
}

TEST_CASE("SOP Front End: D2-R18 length does not print like its neighbors",
          "[SOP Front End][D2-R18][neg]") {
  SECTION("a length added to one") {
    auto out = printed("  x = #s + 1;");
    REQUIRE_THAT(out, ContainsSubstring("  x = (#s + 1);\n"));
    REQUIRE_THAT(out, !ContainsSubstring("#(s + 1)"));
  }
  SECTION("a dereference") {
    auto out = printed("  x = *s;");
    REQUIRE_THAT(out, ContainsSubstring("  x = *s;\n"));
    REQUIRE_THAT(out, !ContainsSubstring("#s"));
  }
}

// ===========================================================================
// D2-R23  A range-for prints its header, " by step" only when present, then
//         its body.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R23 range-for prints with by",
          "[SOP Front End][D2-R23][pos]") {
  auto out = printed("  for (i : lo .. hi by 2*f()) { x = i; }");
  REQUIRE_THAT(out, ContainsSubstring("  for (i : lo .. hi by (2 * f()))\n"
                                      "    {\n"
                                      "      x = i;\n"
                                      "    }\n"));
}

TEST_CASE("SOP Front End: D2-R23 range-for does not print like its neighbors",
          "[SOP Front End][D2-R23][neg]") {
  SECTION("a range-for without by") {
    auto out = printed("  for (i : lo .. hi) { x = i; }");
    REQUIRE_THAT(out, ContainsSubstring("  for (i : lo .. hi)\n"));
    REQUIRE_THAT(out, !ContainsSubstring(" by "));
  }
  SECTION("a sequence for") {
    auto out = printed("  for (e : s) { x = e; }");
    REQUIRE_THAT(out, ContainsSubstring("  for (e : s)\n"));
    REQUIRE_THAT(out, !ContainsSubstring(" .. "));
  }
}

// ===========================================================================
// D2-R29  A sequence-for prints "for (e : seq)" then its body.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R29 sequence-for prints",
          "[SOP Front End][D2-R29][pos]") {
  auto out = printed("  for (e : s) { x = e; }\n  for (e : &s) { x = e; }");
  REQUIRE_THAT(out, ContainsSubstring("  for (e : s)\n"
                                      "    {\n"
                                      "      x = e;\n"
                                      "    }\n"
                                      "  for (e : &s)\n"
                                      "    {\n"
                                      "      x = e;\n"
                                      "    }\n"));
}

TEST_CASE("SOP Front End: D2-R29 sequence-for does not print like its "
          "neighbors",
          "[SOP Front End][D2-R29][neg]") {
  SECTION("a range for") {
    auto out = printed("  for (e : s .. t) { x = e; }");
    REQUIRE_THAT(out, ContainsSubstring("  for (e : s .. t)\n"));
    REQUIRE_THAT(out, !ContainsSubstring("  for (e : s)\n"));
  }
  SECTION("a range for with by") {
    auto out = printed("  for (e : s .. t by 2) { x = e; }");
    REQUIRE_THAT(out, ContainsSubstring("  for (e : s .. t by 2)\n"));
    REQUIRE_THAT(out, !ContainsSubstring("  for (e : s)\n"));
  }
}

// ===========================================================================
// D2-R35  A lambda prints as (params) => body.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R35 lambda prints normalized",
          "[SOP Front End][D2-R35][pos]") {
  auto out = printed("  f = (x) => x + 1;\n"
                     "  g = (x, y) => f(x) + y;\n"
                     "  h = (x) => (y) => x + y;");
  REQUIRE_THAT(out, ContainsSubstring("  f = (x) => (x + 1);\n"));
  REQUIRE_THAT(out, ContainsSubstring("  g = (x, y) => (f(x) + y);\n"));
  REQUIRE_THAT(out, ContainsSubstring("  h = (x) => (y) => (x + y);\n"));
}

TEST_CASE("SOP Front End: D2-R35 lambda does not print like its neighbors",
          "[SOP Front End][D2-R35][neg]") {
  SECTION("a parenthesized name") {
    auto out = printed("  x = (a);");
    REQUIRE_THAT(out, ContainsSubstring("  x = a;\n"));
    REQUIRE_THAT(out, !ContainsSubstring("=>"));
  }
  SECTION("a call") {
    auto out = printed("  x = g(a, b);");
    REQUIRE_THAT(out, ContainsSubstring("  x = g(a, b);\n"));
    REQUIRE_THAT(out, !ContainsSubstring("=>"));
  }
}

// ===========================================================================
// D2-R36  A lambda that is the left operand of a binary operator, or the
//         target of a call, index, or slice, prints parenthesized.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R36 lambda left operand is parenthesized",
          "[SOP Front End][D2-R36][pos]") {
  auto out = printed("  x = ((y) => y) + 1;\n  x = ((y) => y) == f;");
  REQUIRE_THAT(out, ContainsSubstring("  x = (((y) => y) + 1);\n"));
  REQUIRE_THAT(out, ContainsSubstring("  x = (((y) => y) == f);\n"));
  REQUIRE(reprinted(out) == out);
}

TEST_CASE("SOP Front End: D2-R36 lambda call target is parenthesized",
          "[SOP Front End][D2-R36][pos]") {
  auto out = printed("  x = ((y) => y)(1);");
  REQUIRE_THAT(out, ContainsSubstring("  x = ((y) => y)(1);\n"));
  REQUIRE(reprinted(out) == out);
}

TEST_CASE("SOP Front End: D2-R36 no other lambda is parenthesized",
          "[SOP Front End][D2-R36][neg]") {
  SECTION("a lambda right of an operator") {
    auto out = printed("  x = 1 + (y) => y;");
    REQUIRE_THAT(out, ContainsSubstring("  x = (1 + (y) => y);\n"));
  }
  SECTION("an assigned lambda") {
    auto out = printed("  f = ((y) => y);");
    REQUIRE_THAT(out, ContainsSubstring("  f = (y) => y;\n"));
  }
  SECTION("a lambda argument") {
    auto out = printed("  x = g((y) => y);");
    REQUIRE_THAT(out, ContainsSubstring("  x = g((y) => y);\n"));
  }
  SECTION("a lambda body") {
    auto out = printed("  h = (x) => ((y) => y);");
    REQUIRE_THAT(out, ContainsSubstring("  h = (x) => (y) => y;\n"));
  }
}

// ===========================================================================
// D2-R44  --past labels each new node and its child roles; absent children
//         get no role.
// ===========================================================================

namespace {
// Every new construct, nested inside a range-for body. 37 AST nodes.
const char *VISUALIZED = R"(main() {
  var i, n, f, s, e, x;
  for (i : 0 .. n) {
    f = (a) => s[1:a];
    for (e : s) { x = [#s, s[0]]; }
  }
  return 0;
}
)";
} // namespace

TEST_CASE("SOP Front End: D2-R44 ascii visualization of nested SOP constructs",
          "[SOP Front End][D2-R44][pos]") {
  auto out = ascii(VISUALIZED);
  for (const char *line :
       {"statement[0]: RangeForStmt", "binder: VariableExpr: i",
        "low: IntegerLiteral: 0", "high: VariableExpr: n", "body: BlockStmt",
        "rhs: LambdaExpr", "parameter[0]: Declaration: a", "body: SliceExpr",
        "base: VariableExpr: s", "start: IntegerLiteral: 1",
        "end: VariableExpr: a", "SeqForStmt", "binder: VariableExpr: e",
        "sequence: VariableExpr: s", "rhs: SequenceLiteral",
        "element[0]: LengthExpr", "operand: VariableExpr: s",
        "element[1]: IndexExpr", "index: IntegerLiteral: 0"}) {
    CAPTURE(line);
    REQUIRE_THAT(out, ContainsSubstring(line));
  }
}

TEST_CASE("SOP Front End: D2-R44 dot visualization counts",
          "[SOP Front End][D2-R44][pos]") {
  auto out = dot(VISUALIZED);
  REQUIRE(GeneralHelper::countSubstrings(out, "label") == 37);
  REQUIRE(GeneralHelper::countSubstrings(out, "->") == 36);
}

TEST_CASE("SOP Front End: D2-R44 visualization shows no role for a missing "
          "child",
          "[SOP Front End][D2-R44][neg]") {
  SECTION("a slice's missing start") {
    auto out = ascii(mainOf("  x = s[:hi];"));
    REQUIRE_THAT(out, ContainsSubstring("end: VariableExpr: hi"));
    REQUIRE_THAT(out, !ContainsSubstring("start:"));
  }
  SECTION("a slice's missing end") {
    auto out = ascii(mainOf("  x = s[lo:];"));
    REQUIRE_THAT(out, ContainsSubstring("start: VariableExpr: lo"));
    REQUIRE_THAT(out, !ContainsSubstring("end:"));
  }
  SECTION("a range-for's missing step") {
    auto out = ascii(mainOf("  for (i : 0 .. n) x = i;"));
    REQUIRE_THAT(out, ContainsSubstring("high: VariableExpr: n"));
    REQUIRE_THAT(out, !ContainsSubstring("step:"));
  }
  SECTION("an empty literal's elements") {
    auto out = ascii(mainOf("  x = [];"));
    REQUIRE_THAT(out, ContainsSubstring("SequenceLiteral"));
    REQUIRE_THAT(out, !ContainsSubstring("element["));
  }
}

// ===========================================================================
// D2-R46  Printing is idempotent on mixed SOP programs.
// ===========================================================================

namespace {
// Three programs mixing sequences, for, and lambdas, none written in
// normalized form. `normalized` is one line the first print must contain,
// derived by hand; it is not in the source text.
struct Mixed {
  const char *source;
  const char *normalized;
};

const Mixed SEQUENCE_AND_RANGE = {R"(main() {
  var s, t, x, i;
  s = [1, 2*2, 3];
  t = s[i+1:];
  for (i : 0 .. #s by 2) { x = s[i] + #t[0:1]; }
  return x;
}
)",
                                  "  t = s[(i + 1):];\n"};

const Mixed LAMBDA_AND_BORROWED_FOR = {R"(sum(p) { return 0; }
main() {
  var f, g, s, e, x;
  f = (a) => (b) => a + b;
  g = (a, b) => [a, b][0];
  s = [[1], [2, 3]];
  for (e : &s) x = sum(&e) + f(1)(2);
  return x;
}
)",
                                       "  f = (a) => (b) => (a + b);\n"};

const Mixed LAMBDA_OPERAND_AND_SLICE = {R"(main() {
  var s, x, h;
  h = ((y) => y) + 1;
  x = #(s[1:3]) + s[:][0];
  for (x : s[:#s]) { h = (y) => [y, s[y:]]; }
  return x;
}
)",
                                        "  h = (((y) => y) + 1);\n"};

// The first print contains the normalized line that the source lacks.
void normalizes(const Mixed &program) {
  const std::string source = program.source;
  REQUIRE_THAT(source, !ContainsSubstring(program.normalized));
  auto first = reprinted(source);
  REQUIRE(first != source);
  REQUIRE_THAT(first, ContainsSubstring(program.normalized));
}
} // namespace

TEST_CASE("SOP Front End: D2-R46 round trip on mixed SOP programs",
          "[SOP Front End][D2-R46][pos]") {
  for (const Mixed &program :
       {SEQUENCE_AND_RANGE, LAMBDA_AND_BORROWED_FOR, LAMBDA_OPERAND_AND_SLICE}) {
    CAPTURE(program.source);
    auto first = reprinted(program.source);
    REQUIRE_THAT(first, ContainsSubstring(program.normalized));
    REQUIRE(reprinted(first) == first);
  }
}

TEST_CASE("SOP Front End: D2-R46 round trip does not echo its input",
          "[SOP Front End][D2-R46][neg]") {
  SECTION("the sequence and range-for program") {
    normalizes(SEQUENCE_AND_RANGE);
  }
  SECTION("the lambda and borrowed-for program") {
    normalizes(LAMBDA_AND_BORROWED_FOR);
  }
  SECTION("the lambda-operand and slice program") {
    normalizes(LAMBDA_OPERAND_AND_SLICE);
  }
}

// ===========================================================================
// D2-R47  Printing adds exactly the parentheses the grammar needs to
//         rebuild the same tree.
// ===========================================================================

namespace {
// `statement` prints as `expected`, the printed text parses back to a tree of
// the same shape, and printing that tree gives the same text again.
void rebuildsTree(const std::string &statement, const std::string &expected) {
  CAPTURE(statement);
  auto original = parseMain("  " + statement);
  auto first = SOPFrontEnd::print(original.get());
  auto rebuilt = SOPFrontEnd::build(first);
  CAPTURE(first);
  REQUIRE(sameTree(rhs(original, 0), rhs(rebuilt, 0)));
  REQUIRE_THAT(first, ContainsSubstring("  " + expected + "\n"));
  REQUIRE(SOPFrontEnd::print(rebuilt.get()) == first);
}
} // namespace

TEST_CASE("SOP Front End: D2-R47 printed text rebuilds the tree",
          "[SOP Front End][D2-R47][pos]") {
  rebuildsTree("result = (*p)(1);", "result = (*p)(1);");
  rebuildsTree("x = (#s)[0];", "x = (#s)[0];");
  rebuildsTree("x = (*p)[1:];", "x = (*p)[1:];");
  rebuildsTree("x = ((y) => y)(1);", "x = ((y) => y)(1);");
  rebuildsTree("x = (alloc 1) + 2;", "x = ((alloc 1) + 2);");
  rebuildsTree("x = (*alloc 1) + 2;", "x = ((*alloc 1) + 2);");
  rebuildsTree("x = #(s[0] + 1);", "x = #(s[0] + 1);");
}

TEST_CASE("SOP Front End: D2-R47 unneeded parentheses are dropped",
          "[SOP Front End][D2-R47][neg]") {
  SECTION("a slice under a length") {
    rebuildsTree("x = #(s[1:3]);", "x = #s[1:3];");
  }
  SECTION("a call under a dereference") {
    rebuildsTree("x = *(p(1));", "x = *p(1);");
  }
  SECTION("chained postfix") {
    rebuildsTree("x = (s[0])[1];", "x = s[0][1];");
    rebuildsTree("x = (f(1))(2);", "x = f(1)(2);");
  }
  SECTION("an alloc as a right operand") {
    rebuildsTree("x = 1 + (alloc 2);", "x = (1 + alloc 2);");
  }
  SECTION("a grouped variable") {
    rebuildsTree("x = (s);", "x = s;");
  }
}
