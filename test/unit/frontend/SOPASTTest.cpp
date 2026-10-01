// Deliverable 2 AST tests (REQUIREMENTS2.md): node structure, traversal, and
// source locations.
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

using namespace SOPTest;

// ===========================================================================
// D2-R1  A sequence literal builds one node owning its 0..n elements in order.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R1 literal owns its elements in source order",
          "[SOP Front End][D2-R1][pos]") {
  auto p = parseMain("  s = [1, 2*2, 3];\n  s = [];\n  t = [[1, 42], [3]];");

  auto *lit = dynamic_cast<ASTSeqLitExpr *>(rhs(p, 0));
  REQUIRE(lit != nullptr);
  auto elements = lit->getElements();
  REQUIRE(elements.size() == 3);
  REQUIRE(isNum(elements[0], 1));
  REQUIRE(isBinary(elements[1], "*"));
  REQUIRE(isNum(elements[2], 3));

  auto *empty = dynamic_cast<ASTSeqLitExpr *>(rhs(p, 1));
  REQUIRE(empty != nullptr);
  REQUIRE(empty->getElements().empty());
  REQUIRE(empty->getChildren().empty());

  auto *outer = dynamic_cast<ASTSeqLitExpr *>(rhs(p, 2));
  REQUIRE(outer != nullptr);
  REQUIRE(dynamic_cast<ASTSeqLitExpr *>(outer->getElements().at(0)) != nullptr);
  REQUIRE(dynamic_cast<ASTSeqLitExpr *>(outer->getElements().at(1)) != nullptr);
}

TEST_CASE("SOP Front End: D2-R1 literal constructed directly reads back",
          "[SOP Front End][D2-R1][pos]") {
  auto one = std::make_shared<ASTNumberExpr>(1);
  auto two = std::make_shared<ASTNumberExpr>(2);
  ASTSeqLitExpr lit({one, two});
  auto elements = lit.getElements();
  REQUIRE(elements.size() == 2);
  REQUIRE(elements[0] == one.get());
  REQUIRE(elements[1] == two.get());
}

TEST_CASE("SOP Front End: D2-R1 no literal is built for its neighbors",
          "[SOP Front End][D2-R1][neg]") {
  SECTION("a parenthesized expression") {
    auto p = parseMain("  s = (1);");
    REQUIRE(dynamic_cast<ASTSeqLitExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(isNum(rhs(p, 0), 1));
  }
  SECTION("an index") {
    auto p = parseMain("  s = t[0];");
    REQUIRE(dynamic_cast<ASTSeqLitExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTIndexExpr *>(rhs(p, 0)) != nullptr);
  }
}

// ===========================================================================
// D2-R6  An index builds one node owning base and index; chains nest left.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R6 index owns base and index",
          "[SOP Front End][D2-R6][pos]") {
  auto p = parseMain("  x = s[i + 1];\n  x = s[0][1];");

  auto *index = dynamic_cast<ASTIndexExpr *>(rhs(p, 0));
  REQUIRE(index != nullptr);
  REQUIRE(isVar(index->getBase(), "s"));
  REQUIRE(isBinary(index->getIndex(), "+"));

  auto *outer = dynamic_cast<ASTIndexExpr *>(rhs(p, 1));
  REQUIRE(outer != nullptr);
  REQUIRE(isNum(outer->getIndex(), 1));
  auto *inner = dynamic_cast<ASTIndexExpr *>(outer->getBase());
  REQUIRE(inner != nullptr);
  REQUIRE(isVar(inner->getBase(), "s"));
  REQUIRE(isNum(inner->getIndex(), 0));
}

TEST_CASE("SOP Front End: D2-R6 index constructed directly reads back",
          "[SOP Front End][D2-R6][pos]") {
  auto s = std::make_shared<ASTVariableExpr>("s");
  auto zero = std::make_shared<ASTNumberExpr>(0);
  ASTIndexExpr index(s, zero);
  REQUIRE(index.getBase() == s.get());
  REQUIRE(index.getIndex() == zero.get());
}

TEST_CASE("SOP Front End: D2-R6 no index is built for its neighbors",
          "[SOP Front End][D2-R6][neg]") {
  SECTION("a slice with both bounds") {
    auto p = parseMain("  x = s[0:1];");
    REQUIRE(dynamic_cast<ASTIndexExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTSliceExpr *>(rhs(p, 0)) != nullptr);
  }
  SECTION("a slice with no bounds") {
    auto p = parseMain("  x = s[:];");
    REQUIRE(dynamic_cast<ASTIndexExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTSliceExpr *>(rhs(p, 0)) != nullptr);
  }
  SECTION("a sequence literal") {
    auto p = parseMain("  x = [0];");
    REQUIRE(dynamic_cast<ASTIndexExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTSeqLitExpr *>(rhs(p, 0)) != nullptr);
  }
  SECTION("a call") {
    auto p = parseMain("  x = s(0);");
    REQUIRE(dynamic_cast<ASTIndexExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTFunAppExpr *>(rhs(p, 0)) != nullptr);
  }
}

// ===========================================================================
// D2-R12  A slice builds one node: a base and optional bounds, null if omitted.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R12 slice owns base and optional bounds",
          "[SOP Front End][D2-R12][pos]") {
  auto p = parseMain("  x = s[lo:hi];\n  x = s[i+1:];\n  x = s[:hi];\n  x = s[:];");

  auto *both = dynamic_cast<ASTSliceExpr *>(rhs(p, 0));
  REQUIRE(both != nullptr);
  REQUIRE(isVar(both->getBase(), "s"));
  REQUIRE(isVar(both->getStart(), "lo"));
  REQUIRE(isVar(both->getEnd(), "hi"));

  auto *noEnd = dynamic_cast<ASTSliceExpr *>(rhs(p, 1));
  REQUIRE(noEnd != nullptr);
  REQUIRE(isBinary(noEnd->getStart(), "+"));
  REQUIRE(noEnd->getEnd() == nullptr);

  auto *noStart = dynamic_cast<ASTSliceExpr *>(rhs(p, 2));
  REQUIRE(noStart != nullptr);
  REQUIRE(noStart->getStart() == nullptr);
  REQUIRE(isVar(noStart->getEnd(), "hi"));

  auto *neither = dynamic_cast<ASTSliceExpr *>(rhs(p, 3));
  REQUIRE(neither != nullptr);
  REQUIRE(isVar(neither->getBase(), "s"));
  REQUIRE(neither->getStart() == nullptr);
  REQUIRE(neither->getEnd() == nullptr);
}

TEST_CASE("SOP Front End: D2-R12 slice constructed directly reads back",
          "[SOP Front End][D2-R12][pos]") {
  auto s = std::make_shared<ASTVariableExpr>("s");
  auto hi = std::make_shared<ASTVariableExpr>("hi");
  ASTSliceExpr slice(s, nullptr, hi);
  REQUIRE(slice.getBase() == s.get());
  REQUIRE(slice.getStart() == nullptr);
  REQUIRE(slice.getEnd() == hi.get());
}

TEST_CASE("SOP Front End: D2-R12 no slice is built for its neighbors",
          "[SOP Front End][D2-R12][neg]") {
  SECTION("an index") {
    auto p = parseMain("  x = s[0];");
    REQUIRE(dynamic_cast<ASTSliceExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTIndexExpr *>(rhs(p, 0)) != nullptr);
  }
  SECTION("the bare base") {
    auto p = parseMain("  x = s;");
    REQUIRE(dynamic_cast<ASTSliceExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(isVar(rhs(p, 0), "s"));
  }
}

// ===========================================================================
// D2-R17  A length builds one node owning exactly one operand.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R17 length owns its operand",
          "[SOP Front End][D2-R17][pos]") {
  auto p = parseMain("  x = #s;\n  x = #s[0];\n  x = #(s[1:3]);");

  auto *plain = dynamic_cast<ASTLengthExpr *>(rhs(p, 0));
  REQUIRE(plain != nullptr);
  REQUIRE(isVar(plain->getOperand(), "s"));

  auto *ofIndex = dynamic_cast<ASTLengthExpr *>(rhs(p, 1));
  REQUIRE(ofIndex != nullptr);
  REQUIRE(dynamic_cast<ASTIndexExpr *>(ofIndex->getOperand()) != nullptr);

  auto *ofSlice = dynamic_cast<ASTLengthExpr *>(rhs(p, 2));
  REQUIRE(ofSlice != nullptr);
  REQUIRE(dynamic_cast<ASTSliceExpr *>(ofSlice->getOperand()) != nullptr);
}

TEST_CASE("SOP Front End: D2-R17 length constructed directly reads back",
          "[SOP Front End][D2-R17][pos]") {
  auto s = std::make_shared<ASTVariableExpr>("s");
  ASTLengthExpr length(s);
  REQUIRE(length.getOperand() == s.get());
}

TEST_CASE("SOP Front End: D2-R17 no length is built for its neighbors",
          "[SOP Front End][D2-R17][neg]") {
  SECTION("a parenthesized length under an index") {
    auto p = parseMain("  x = (#s)[0];");
    REQUIRE(dynamic_cast<ASTLengthExpr *>(rhs(p, 0)) == nullptr);
    auto *index = dynamic_cast<ASTIndexExpr *>(rhs(p, 0));
    REQUIRE(index != nullptr);
    REQUIRE(dynamic_cast<ASTLengthExpr *>(index->getBase()) != nullptr);
  }
  SECTION("a dereference") {
    auto p = parseMain("  x = *s;");
    REQUIRE(dynamic_cast<ASTLengthExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTDeRefExpr *>(rhs(p, 0)) != nullptr);
  }
  SECTION("a borrow") {
    auto p = parseMain("  x = &s;");
    REQUIRE(dynamic_cast<ASTLengthExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTBorrowExpr *>(rhs(p, 0)) != nullptr);
  }
}

// ===========================================================================
// D2-R22  A range-for builds one node: binder (a use), low, high, optional
//         step, and body.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R22 range-for owns binder bounds step and body",
          "[SOP Front End][D2-R22][pos]") {
  auto p = parseMain("  for (i : lo .. hi by 2*f()) { x = i; }\n"
                     "  for (i : lo .. hi) { x = i; }\n"
                     "  for (i : 1 .. 5) x = i;");

  auto *withBy = dynamic_cast<ASTRangeForStmt *>(stmt(p, 0));
  REQUIRE(withBy != nullptr);
  REQUIRE(withBy->getBinder()->getName() == "i");
  REQUIRE(isVar(withBy->getLow(), "lo"));
  REQUIRE(isVar(withBy->getHigh(), "hi"));
  REQUIRE(isBinary(withBy->getStep(), "*"));
  REQUIRE(dynamic_cast<ASTBlockStmt *>(withBy->getBody()) != nullptr);
  std::ostringstream withByText;
  withByText << *withBy;
  REQUIRE_THAT(withByText.str(), ContainsSubstring(" by "));

  auto *noBy = dynamic_cast<ASTRangeForStmt *>(stmt(p, 1));
  REQUIRE(noBy != nullptr);
  REQUIRE(noBy->getStep() == nullptr);
  std::ostringstream noByText;
  noByText << *noBy;
  REQUIRE_THAT(noByText.str(), !ContainsSubstring(" by "));

  auto *bare = dynamic_cast<ASTRangeForStmt *>(stmt(p, 2));
  REQUIRE(bare != nullptr);
  REQUIRE(dynamic_cast<ASTAssignStmt *>(bare->getBody()) != nullptr);
}

TEST_CASE("SOP Front End: D2-R22 range-for constructed directly reads back",
          "[SOP Front End][D2-R22][pos]") {
  auto binder = std::make_shared<ASTVariableExpr>("i");
  auto low = std::make_shared<ASTNumberExpr>(0);
  auto high = std::make_shared<ASTNumberExpr>(9);
  auto step = std::make_shared<ASTNumberExpr>(3);
  auto body =
      std::make_shared<ASTBlockStmt>(std::vector<std::shared_ptr<ASTStmt>>{});
  ASTRangeForStmt loop(binder, low, high, step, body);
  REQUIRE(loop.getBinder() == binder.get());
  REQUIRE(loop.getLow() == low.get());
  REQUIRE(loop.getHigh() == high.get());
  REQUIRE(loop.getStep() == step.get());
  REQUIRE(loop.getBody() == body.get());
}

TEST_CASE("SOP Front End: D2-R22 no range-for is built for its neighbors",
          "[SOP Front End][D2-R22][neg]") {
  SECTION("a sequence for") {
    auto p = parseMain("  for (e : s) { x = e; }");
    REQUIRE(dynamic_cast<ASTRangeForStmt *>(stmt(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTSeqForStmt *>(stmt(p, 0)) != nullptr);
  }
  SECTION("a while loop") {
    auto p = parseMain("  while (x > 0) { x = x - 1; }");
    REQUIRE(dynamic_cast<ASTRangeForStmt *>(stmt(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTWhileStmt *>(stmt(p, 0)) != nullptr);
  }
}

// ===========================================================================
// D2-R28  A sequence-for builds one node: binder, iterated expression, body.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R28 sequence-for owns binder sequence and body",
          "[SOP Front End][D2-R28][pos]") {
  auto p = parseMain("  for (e : s) { x = e; }\n  for (e : &s) { x = e; }");

  auto *owned = dynamic_cast<ASTSeqForStmt *>(stmt(p, 0));
  REQUIRE(owned != nullptr);
  REQUIRE(owned->getBinder()->getName() == "e");
  REQUIRE(isVar(owned->getSequence(), "s"));
  REQUIRE(dynamic_cast<ASTBlockStmt *>(owned->getBody()) != nullptr);

  auto *borrowed = dynamic_cast<ASTSeqForStmt *>(stmt(p, 1));
  REQUIRE(borrowed != nullptr);
  auto *borrow = dynamic_cast<ASTBorrowExpr *>(borrowed->getSequence());
  REQUIRE(borrow != nullptr);
  REQUIRE(isVar(borrow->getVar(), "s"));
}

TEST_CASE("SOP Front End: D2-R28 sequence-for constructed directly reads back",
          "[SOP Front End][D2-R28][pos]") {
  auto binder = std::make_shared<ASTVariableExpr>("e");
  auto seq = std::make_shared<ASTVariableExpr>("s");
  auto body =
      std::make_shared<ASTBlockStmt>(std::vector<std::shared_ptr<ASTStmt>>{});
  ASTSeqForStmt loop(binder, seq, body);
  REQUIRE(loop.getBinder() == binder.get());
  REQUIRE(loop.getSequence() == seq.get());
  REQUIRE(loop.getBody() == body.get());
}

TEST_CASE("SOP Front End: D2-R28 no sequence-for is built for its neighbors",
          "[SOP Front End][D2-R28][neg]") {
  SECTION("a range for") {
    auto p = parseMain("  for (i : 1 .. 5) { x = i; }");
    REQUIRE(dynamic_cast<ASTSeqForStmt *>(stmt(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTRangeForStmt *>(stmt(p, 0)) != nullptr);
  }
  SECTION("a while loop") {
    auto p = parseMain("  while (x > 0) { x = x - 1; }");
    REQUIRE(dynamic_cast<ASTSeqForStmt *>(stmt(p, 0)) == nullptr);
    REQUIRE(dynamic_cast<ASTWhileStmt *>(stmt(p, 0)) != nullptr);
  }
}

// ===========================================================================
// D2-R34  A lambda builds one node owning its 1..n parameter declarations and
//         its body.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R34 lambda owns parameters and body",
          "[SOP Front End][D2-R34][pos]") {
  auto p = parseMain("  g = (x, y) => f(x) + y;\n  h = (x) => (y) => x + y;");

  auto *g = dynamic_cast<ASTLambdaExpr *>(rhs(p, 0));
  REQUIRE(g != nullptr);
  auto params = g->getParams();
  REQUIRE(params.size() == 2);
  REQUIRE(params[0]->getName() == "x");
  REQUIRE(params[1]->getName() == "y");
  REQUIRE(isBinary(g->getBody(), "+"));
  std::ostringstream lambdaText;
  lambdaText << *g;
  REQUIRE_THAT(lambdaText.str(), ContainsSubstring("(x, y) =>"));

  auto *h = dynamic_cast<ASTLambdaExpr *>(rhs(p, 1));
  REQUIRE(h != nullptr);
  auto *inner = dynamic_cast<ASTLambdaExpr *>(h->getBody());
  REQUIRE(inner != nullptr);
  REQUIRE(inner->getParams().at(0)->getName() == "y");
}

TEST_CASE("SOP Front End: D2-R34 lambda constructed directly reads back",
          "[SOP Front End][D2-R34][pos]") {
  auto a = std::make_shared<ASTDeclNode>("a");
  auto b = std::make_shared<ASTDeclNode>("b");
  auto body = std::make_shared<ASTVariableExpr>("a");
  ASTLambdaExpr lambda({a, b}, body);
  auto params = lambda.getParams();
  REQUIRE(params.size() == 2);
  REQUIRE(params[0] == a.get());
  REQUIRE(params[1] == b.get());
  REQUIRE(lambda.getBody() == body.get());
}

TEST_CASE("SOP Front End: D2-R34 no lambda is built for its neighbors",
          "[SOP Front End][D2-R34][neg]") {
  SECTION("a parenthesized name") {
    auto p = parseMain("  x = (a);");
    REQUIRE(dynamic_cast<ASTLambdaExpr *>(rhs(p, 0)) == nullptr);
    REQUIRE(isVar(rhs(p, 0), "a"));
  }
  SECTION("a parenthesized lambda that is called") {
    auto p = parseMain("  x = ((y) => y + 1)(5);");
    REQUIRE(dynamic_cast<ASTLambdaExpr *>(rhs(p, 0)) == nullptr);
    auto *call = dynamic_cast<ASTFunAppExpr *>(rhs(p, 0));
    REQUIRE(call != nullptr);
    REQUIRE(dynamic_cast<ASTLambdaExpr *>(call->getFunction()) != nullptr);
  }
}

// ===========================================================================
// D2-R43  Traversal visits each present child of a new node in the documented
//         order.
// ===========================================================================

namespace {

// Records the traversal of every new node plus the leaves beneath them.
// visit() returns false for the node kind named by `skip`.
class Recorder : public ASTVisitor {
public:
  explicit Recorder(std::string skip = "") : skip(std::move(skip)) {}
  std::vector<std::string> events;

  bool visit(ASTRangeForStmt *) override { return enter("RangeFor"); }
  void endVisit(ASTRangeForStmt *) override { events.push_back("end RangeFor"); }
  bool visit(ASTSeqForStmt *) override { return enter("SeqFor"); }
  void endVisit(ASTSeqForStmt *) override { events.push_back("end SeqFor"); }
  bool visit(ASTSeqLitExpr *) override { return enter("SeqLit"); }
  void endVisit(ASTSeqLitExpr *) override { events.push_back("end SeqLit"); }
  bool visit(ASTIndexExpr *) override { return enter("Index"); }
  void endVisit(ASTIndexExpr *) override { events.push_back("end Index"); }
  bool visit(ASTSliceExpr *) override { return enter("Slice"); }
  void endVisit(ASTSliceExpr *) override { events.push_back("end Slice"); }
  bool visit(ASTLengthExpr *) override { return enter("Length"); }
  void endVisit(ASTLengthExpr *) override { events.push_back("end Length"); }
  bool visit(ASTLambdaExpr *) override { return enter("Lambda"); }
  void endVisit(ASTLambdaExpr *) override { events.push_back("end Lambda"); }

  void endVisit(ASTBorrowExpr *) override { events.push_back("end Borrow"); }
  void endVisit(ASTVariableExpr *e) override {
    events.push_back("var " + e->getName());
  }
  void endVisit(ASTNumberExpr *e) override {
    events.push_back("num " + std::to_string(e->getValue()));
  }
  void endVisit(ASTDeclNode *e) override {
    events.push_back("decl " + e->getName());
  }

private:
  std::string skip;
  bool enter(const std::string &kind) {
    events.push_back("visit " + kind);
    return kind != skip;
  }
};

// Nests every new construct; the tests traverse its first statement.
const char *NESTED = R"(  for (i : 0 .. #s by 1) {
    for (e : &s) {
      x = [s[i], s[1:], s[:2], s[:], s[1:2]];
      x = (a, b) => a;
    }
  })";

// With visit() false for `kind`, that node's visit is followed directly by
// its endVisit: none of its children were visited.
void childrenSkipped(const std::string &kind) {
  auto p = parseMain(NESTED);
  Recorder recorder(kind);
  stmt(p, 0)->accept(&recorder);
  const auto &events = recorder.events;
  bool seen = false;
  for (std::size_t i = 0; i < events.size(); ++i) {
    if (events[i] == "visit " + kind) {
      seen = true;
      REQUIRE(i + 1 < events.size());
      REQUIRE(events[i + 1] == "end " + kind);
    }
  }
  REQUIRE(seen);
}

} // namespace

TEST_CASE("SOP Front End: D2-R43 traversal visits children in order",
          "[SOP Front End][D2-R43][pos]") {
  auto p = parseMain(NESTED);
  Recorder recorder;
  stmt(p, 0)->accept(&recorder);

  const std::vector<std::string> expected = {
      "visit RangeFor", "var i",       "num 0",        "visit Length",
      "var s",          "end Length",  "num 1",        "visit SeqFor",
      "var e",          "var s",       "end Borrow",   "var x",
      "visit SeqLit",   "visit Index", "var s",        "var i",
      "end Index",      "visit Slice", "var s",        "num 1",
      "end Slice",      "visit Slice", "var s",        "num 2",
      "end Slice",      "visit Slice", "var s",        "end Slice",
      "visit Slice",    "var s",       "num 1",        "num 2",
      "end Slice",      "end SeqLit",  "var x",        "visit Lambda",
      "decl a",         "decl b",      "var a",        "end Lambda",
      "end SeqFor",     "end RangeFor"};
  REQUIRE(recorder.events == expected);

  // Child lists report the same children in the same order.
  auto *range = dynamic_cast<ASTRangeForStmt *>(stmt(p, 0));
  REQUIRE(range != nullptr);
  auto rangeKids = range->getChildren();
  REQUIRE(rangeKids.size() == 5);
  REQUIRE(isVar(rangeKids[0].get(), "i"));
  REQUIRE(isNum(rangeKids[1].get(), 0));
  REQUIRE(dynamic_cast<ASTLengthExpr *>(rangeKids[2].get()) != nullptr);
  REQUIRE(isNum(rangeKids[3].get(), 1));
  REQUIRE(dynamic_cast<ASTBlockStmt *>(rangeKids[4].get()) != nullptr);

  auto *length = dynamic_cast<ASTLengthExpr *>(range->getHigh());
  REQUIRE(length->getChildren().size() == 1);
  REQUIRE(isVar(length->getChildren()[0].get(), "s"));

  auto *outerBlock = dynamic_cast<ASTBlockStmt *>(range->getBody());
  auto *seqFor = dynamic_cast<ASTSeqForStmt *>(outerBlock->getStmts().at(0));
  REQUIRE(seqFor != nullptr);
  auto seqKids = seqFor->getChildren();
  REQUIRE(seqKids.size() == 3);
  REQUIRE(isVar(seqKids[0].get(), "e"));
  REQUIRE(dynamic_cast<ASTBorrowExpr *>(seqKids[1].get()) != nullptr);
  REQUIRE(dynamic_cast<ASTBlockStmt *>(seqKids[2].get()) != nullptr);

  auto *innerBlock = dynamic_cast<ASTBlockStmt *>(seqFor->getBody());
  auto *litAssign = dynamic_cast<ASTAssignStmt *>(innerBlock->getStmts().at(0));
  auto *lit = dynamic_cast<ASTSeqLitExpr *>(litAssign->getRHS());
  REQUIRE(lit != nullptr);
  auto litKids = lit->getChildren();
  REQUIRE(litKids.size() == 5);

  auto *index = dynamic_cast<ASTIndexExpr *>(litKids[0].get());
  REQUIRE(index != nullptr);
  REQUIRE(index->getChildren().size() == 2);
  REQUIRE(isVar(index->getChildren()[0].get(), "s"));
  REQUIRE(isVar(index->getChildren()[1].get(), "i"));

  auto *startOnly = dynamic_cast<ASTSliceExpr *>(litKids[1].get());
  REQUIRE(startOnly != nullptr);
  REQUIRE(startOnly->getChildren().size() == 2);
  REQUIRE(isNum(startOnly->getChildren()[1].get(), 1));

  auto *endOnly = dynamic_cast<ASTSliceExpr *>(litKids[2].get());
  REQUIRE(endOnly != nullptr);
  REQUIRE(endOnly->getChildren().size() == 2);
  REQUIRE(isNum(endOnly->getChildren()[1].get(), 2));

  auto *bothBounds = dynamic_cast<ASTSliceExpr *>(litKids[4].get());
  REQUIRE(bothBounds != nullptr);
  REQUIRE(bothBounds->getChildren().size() == 3);
  REQUIRE(isVar(bothBounds->getChildren()[0].get(), "s"));
  REQUIRE(isNum(bothBounds->getChildren()[1].get(), 1));
  REQUIRE(isNum(bothBounds->getChildren()[2].get(), 2));

  auto *lambdaAssign =
      dynamic_cast<ASTAssignStmt *>(innerBlock->getStmts().at(1));
  auto *lambda = dynamic_cast<ASTLambdaExpr *>(lambdaAssign->getRHS());
  REQUIRE(lambda != nullptr);
  auto lambdaKids = lambda->getChildren();
  REQUIRE(lambdaKids.size() == 3);
  auto *first = dynamic_cast<ASTDeclNode *>(lambdaKids[0].get());
  auto *second = dynamic_cast<ASTDeclNode *>(lambdaKids[1].get());
  REQUIRE(first != nullptr);
  REQUIRE(first->getName() == "a");
  REQUIRE(second != nullptr);
  REQUIRE(second->getName() == "b");
  REQUIRE(isVar(lambdaKids[2].get(), "a"));
}

TEST_CASE("SOP Front End: D2-R43 traversal is deterministic",
          "[SOP Front End][D2-R43][pos]") {
  auto p = parseMain(NESTED);
  Recorder first;
  Recorder second;
  stmt(p, 0)->accept(&first);
  stmt(p, 0)->accept(&second);
  REQUIRE_FALSE(first.events.empty());
  REQUIRE(first.events == second.events);
}

TEST_CASE("SOP Front End: D2-R43 traversal skips what it must skip",
          "[SOP Front End][D2-R43][neg]") {
  SECTION("the children of a skipped range-for") { childrenSkipped("RangeFor"); }
  SECTION("the children of a skipped sequence-for") { childrenSkipped("SeqFor"); }
  SECTION("the children of a skipped literal") { childrenSkipped("SeqLit"); }
  SECTION("the children of a skipped index") { childrenSkipped("Index"); }
  SECTION("the children of a skipped slice") { childrenSkipped("Slice"); }
  SECTION("the children of a skipped length") { childrenSkipped("Length"); }
  SECTION("the children of a skipped lambda") { childrenSkipped("Lambda"); }
  SECTION("a slice's missing bounds") {
    auto p = parseMain("  x = s[:];");
    REQUIRE(rhs(p, 0)->getChildren().size() == 1);
  }
  SECTION("a range-for's missing step") {
    auto p = parseMain("  for (i : 0 .. n) x = i;");
    REQUIRE(stmt(p, 0)->getChildren().size() == 4);
  }
}

// ===========================================================================
// D2-R45  Every new node records the location of its first token.
// ===========================================================================

namespace {
// Each construct starts where its comment says (line:column, column 0-based).
const char *LOCATED = R"(main() {
var s, x, e, f, i;
x = [1,
  s[0]];
x = s[1:];
x = #s;
  for (e : s) { x = e; }
  for (i : 0 .. 3) { x = i; }
  f = (a, b) => a;
return 0;
}
)";
} // namespace

TEST_CASE("SOP Front End: D2-R45 new nodes record first-token locations",
          "[SOP Front End][D2-R45][pos]") {
  auto p = SOPFrontEnd::build(LOCATED);

  auto *lit = dynamic_cast<ASTSeqLitExpr *>(rhs(p, 0)); // x = [1,  (3:4)
  REQUIRE(lit != nullptr);
  REQUIRE(lit->getLine() == 3);
  REQUIRE(lit->getColumn() == 4);

  auto *index = dynamic_cast<ASTIndexExpr *>(lit->getElements().at(1)); // 4:2
  REQUIRE(index != nullptr);
  REQUIRE(index->getLine() == 4);
  REQUIRE(index->getColumn() == 2);

  auto *slice = dynamic_cast<ASTSliceExpr *>(rhs(p, 1)); // x = s[1:]  (5:4)
  REQUIRE(slice != nullptr);
  REQUIRE(slice->getLine() == 5);
  REQUIRE(slice->getColumn() == 4);

  auto *length = dynamic_cast<ASTLengthExpr *>(rhs(p, 2)); // x = #s  (6:4)
  REQUIRE(length != nullptr);
  REQUIRE(length->getLine() == 6);
  REQUIRE(length->getColumn() == 4);

  auto *seqFor = dynamic_cast<ASTSeqForStmt *>(stmt(p, 3)); // for at 7:2
  REQUIRE(seqFor != nullptr);
  REQUIRE(seqFor->getLine() == 7);
  REQUIRE(seqFor->getColumn() == 2);
  REQUIRE(seqFor->getBinder()->getLine() == 7);
  REQUIRE(seqFor->getBinder()->getColumn() == 7);

  auto *range = dynamic_cast<ASTRangeForStmt *>(stmt(p, 4)); // for at 8:2
  REQUIRE(range != nullptr);
  REQUIRE(range->getLine() == 8);
  REQUIRE(range->getColumn() == 2);
  REQUIRE(range->getBinder()->getColumn() == 7);

  auto *lambda = dynamic_cast<ASTLambdaExpr *>(rhs(p, 5)); // ( at 9:6
  REQUIRE(lambda != nullptr);
  REQUIRE(lambda->getLine() == 9);
  REQUIRE(lambda->getColumn() == 6);
  REQUIRE(lambda->getParams().at(0)->getLine() == 9);
  REQUIRE(lambda->getParams().at(0)->getColumn() == 7);
  REQUIRE(lambda->getParams().at(1)->getColumn() == 10);

  auto handout = SOPFrontEnd::build(HANDOUT);
  auto *handoutLambda = ASTHelper::find_node<ASTLambdaExpr>(handout);
  REQUIRE(handoutLambda != nullptr);
  REQUIRE(handoutLambda->getLine() == 3);
  REQUIRE(handoutLambda->getColumn() == 8);
}

TEST_CASE("SOP Front End: D2-R45 location skips tokens outside the node",
          "[SOP Front End][D2-R45][neg]") {
  SECTION("a parenthesized literal") {
    auto p = parseMain("  x = ([1]);"); // ( at 2:6, [ at 2:7
    auto *lit = dynamic_cast<ASTSeqLitExpr *>(rhs(p, 0));
    REQUIRE(lit != nullptr);
    REQUIRE(lit->getLine() == 2);
    REQUIRE(lit->getColumn() == 7);
  }
  SECTION("an index under a length") {
    auto p = parseMain("  x = #s[0];"); // # at 2:6, s at 2:7
    auto *length = dynamic_cast<ASTLengthExpr *>(rhs(p, 0));
    REQUIRE(length != nullptr);
    REQUIRE(length->getColumn() == 6);
    auto *index = dynamic_cast<ASTIndexExpr *>(length->getOperand());
    REQUIRE(index != nullptr);
    REQUIRE(index->getColumn() == 7);
  }
}
