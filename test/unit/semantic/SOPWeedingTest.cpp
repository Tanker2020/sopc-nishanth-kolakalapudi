// Deliverable 2 weeding tests (REQUIREMENTS2.md): assignment targets, borrow
// targets, borrow positions, and the non-goals weeding leaves unchecked.
//
// For each requirement: its positive tests (the ✓ rows of its table in
// REQUIREMENTS2.md), then one negative test whose SECTIONs are its ✗ rows,
// named exactly as the table lists them. Statements go on line 5 of
// weedingProgram (see SOPHelper.h), so diagnostics report line 5.

#include "ASTIndexExpr.h"
#include "ASTLambdaExpr.h"
#include "ASTLengthExpr.h"
#include "ASTRangeForStmt.h"
#include "ASTSeqForStmt.h"
#include "ASTSeqLitExpr.h"
#include "ASTSliceExpr.h"
#include "SOPHelper.h"

using namespace SOPTest;

namespace {
std::string assignment(const std::string &expr) {
  return "Assignment error on line 5: " + expr + " not an l-value";
}
std::string addressOf(const std::string &expr) {
  return "Address of error on line 5: " + expr + " not an l-value";
}
} // namespace

// ===========================================================================
// D2-R4  A literal is neither an assignment target nor a borrow target.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R4 literal in read positions accepted",
          "[SOP Front End][D2-R4][pos]") {
  accepted<ASTSeqLitExpr>("s = [1, 2, 3]; r = read([1, 2, 3]); "
                          "x = [1, 2][0]; for (e : [1, 2]) { x = e; }");
}

TEST_CASE("SOP Front End: D2-R4 literal as a target is rejected",
          "[SOP Front End][D2-R4][neg]") {
  SECTION("an assigned literal") { rejected("[1] = x;", assignment("[1]")); }
  SECTION("an assigned empty literal") { rejected("[] = x;", assignment("[]")); }
  SECTION("a borrowed literal") {
    rejected("r = read(&[1, 2, 3]);", addressOf("[1, 2, 3]"));
  }
  SECTION("a borrowed empty literal") {
    rejected("r = read(&[]);", addressOf("[]"));
  }
  SECTION("a borrowed literal as the iterated sequence") {
    rejected("for (e : &[1]) { x = e; }", addressOf("[1]"));
  }
}

// ===========================================================================
// D2-R5  Non-goal: element types are not checked.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R5 mixed-type literal passes front end",
          "[SOP Front End][D2-R5][pos]") {
  accepted<ASTSeqLitExpr>("s = [1, f, [2]]; s = [s, 1];");
}

TEST_CASE("SOP Front End: D2-R5 mixed literal is still weeded",
          "[SOP Front End][D2-R5][neg]") {
  SECTION("a borrow as an element") { rejected("s = [&x];", BORROW_POSITION); }
  SECTION("an assigned mixed literal") {
    rejected("[1, f] = x;", assignment("[1, f]"));
  }
  SECTION("a borrowed mixed literal") {
    rejected("r = read(&[1, f]);", addressOf("[1, f]"));
  }
}

// ===========================================================================
// D2-R9  An index is never an assignment target.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R9 index as assignment source accepted",
          "[SOP Front End][D2-R9][pos]") {
  accepted<ASTIndexExpr>("x = s[0]; *p = s[0]; x = s[0][1];");
}

TEST_CASE("SOP Front End: D2-R9 index as assignment target is rejected",
          "[SOP Front End][D2-R9][neg]") {
  SECTION("an element") { rejected("s[0] = x;", assignment("s[0]")); }
  SECTION("an element of an element") {
    rejected("s[0][1] = x;", assignment("s[0][1]"));
  }
  SECTION("an element at a variable index") {
    rejected("s[i] = x;", assignment("s[i]"));
  }
  SECTION("an element through a pointer") {
    rejected("(*p)[0] = x;", assignment("(*p)[0]"));
  }
  SECTION("an element of a call result") {
    rejected("f(s)[0] = x;", assignment("f(s)[0]"));
  }
}

// ===========================================================================
// D2-R10  An index is a borrow target exactly when its base is a place.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R10 borrow of an element of a place accepted",
          "[SOP Front End][D2-R10][pos]") {
  accepted<ASTIndexExpr>("r = read(&s[0]); r = read(&s[0][1]); "
                         "r = read(&(*p)[0]); r = read(&s[i]);");
}

TEST_CASE("SOP Front End: D2-R10 borrow of an element of a temporary is "
          "rejected",
          "[SOP Front End][D2-R10][neg]") {
  SECTION("an element of a call result") {
    rejected("r = read(&f(s)[0]);", addressOf("f(s)[0]"));
  }
  SECTION("an element of a literal") {
    rejected("r = read(&[1, 2][0]);", addressOf("[1, 2][0]"));
  }
  SECTION("an element of a slice") {
    rejected("r = read(&s[1:3][0]);", addressOf("s[1:3][0]"));
  }
  SECTION("an element of a length") {
    rejected("r = read(&(#s)[0]);", addressOf("#s[0]"));
  }
  SECTION("an element of a lambda") {
    rejected("r = read(&((y) => y)[0]);", addressOf("(y) => y[0]"));
  }
  SECTION("an element of an element of a call result") {
    rejected("r = read(&f(s)[0][1]);", addressOf("f(s)[0][1]"));
  }
}

// ===========================================================================
// D2-R11  Non-goal: ownership, typing, and bounds of an index are not checked.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R11 ownership and typing of index not checked",
          "[SOP Front End][D2-R11][pos]") {
  // s is a parameter of g: whether it owns or borrows is not known here.
  SOPFrontEnd::Checked checked;
  REQUIRE_NOTHROW(checked = SOPFrontEnd::check(
                      "read(p) { return *p; }\n"
                      "f(q) { return q; }\n"
                      "g(s) { var r; r = read(&s[0]); return r; }\n"
                      "main() { var x, s; x = 5[0]; x = s[f]; return x; }\n"));
  REQUIRE(ASTHelper::find_node<ASTIndexExpr>(checked.ast) != nullptr);
}

TEST_CASE("SOP Front End: D2-R11 index is still checked for shape",
          "[SOP Front End][D2-R11][neg]") {
  SECTION("an element of a number assigned to") {
    rejected("5[0] = x;", assignment("5[0]"));
  }
  SECTION("an element of a number borrowed") {
    rejected("r = read(&5[0]);", addressOf("5[0]"));
  }
}

// ===========================================================================
// D2-R15  A slice is neither an assignment target nor a borrow target.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R15 slice in read positions accepted",
          "[SOP Front End][D2-R15][pos]") {
  accepted<ASTSliceExpr>(
      "x = s[1:3]; r = read(s[1:3]); for (e : s[1:]) { x = e; }");
}

TEST_CASE("SOP Front End: D2-R15 slice as a target is rejected",
          "[SOP Front End][D2-R15][neg]") {
  SECTION("an assigned slice") { rejected("s[1:3] = x;", assignment("s[1:3]")); }
  SECTION("an assigned slice with no bounds") {
    rejected("s[:] = x;", assignment("s[:]"));
  }
  SECTION("a borrowed slice") {
    rejected("r = read(&s[1:3]);", addressOf("s[1:3]"));
  }
  SECTION("a borrowed slice with a missing bound") {
    rejected("r = read(&s[1:]);", addressOf("s[1:]"));
  }
  SECTION("a borrowed slice as the iterated sequence") {
    rejected("for (e : &s[1:]) { x = e; }", addressOf("s[1:]"));
  }
}

// ===========================================================================
// D2-R16  Non-goal: slice bounds are not checked.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R16 slice bounds not checked",
          "[SOP Front End][D2-R16][pos]") {
  accepted<ASTSliceExpr>("x = s[5:1]; x = s[f:g]; x = 5[1:2];", ", g");
}

TEST_CASE("SOP Front End: D2-R16 slice is still checked for shape",
          "[SOP Front End][D2-R16][neg]") {
  SECTION("a reversed slice borrowed") {
    rejected("r = read(&s[5:1]);", addressOf("s[5:1]"));
  }
  SECTION("a reversed slice assigned to") {
    rejected("s[5:1] = x;", assignment("s[5:1]"));
  }
}

// ===========================================================================
// D2-R20  A length is neither an assignment target nor a borrow target.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R20 length in read positions accepted",
          "[SOP Front End][D2-R20][pos]") {
  accepted<ASTLengthExpr>("x = #s; r = read(#s); x = #s + 1;");
}

TEST_CASE("SOP Front End: D2-R20 length as a target is rejected",
          "[SOP Front End][D2-R20][neg]") {
  SECTION("an assigned length") { rejected("#s = x;", assignment("#s")); }
  SECTION("an assigned length of an element") {
    rejected("#s[0] = x;", assignment("#s[0]"));
  }
  SECTION("a borrowed length") { rejected("r = read(&#s);", addressOf("#s")); }
  SECTION("a borrowed length of a length") {
    rejected("r = read(&##s);", addressOf("##s"));
  }
  SECTION("a borrowed length as the iterated sequence") {
    rejected("for (e : &#s) { x = e; }", addressOf("#s"));
  }
}

// ===========================================================================
// D2-R21  Non-goal: the length operand's type is not checked.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R21 length operand type not checked",
          "[SOP Front End][D2-R21][pos]") {
  accepted<ASTLengthExpr>("x = #1; x = #f; x = ##s;");
}

TEST_CASE("SOP Front End: D2-R21 length is still checked for shape",
          "[SOP Front End][D2-R21][neg]") {
  SECTION("a length of a number assigned to") {
    rejected("#1 = x;", assignment("#1"));
  }
  SECTION("a length of a function borrowed") {
    rejected("r = read(&#f);", addressOf("#f"));
  }
}

// ===========================================================================
// D2-R26  No position in a range-for header is a borrow position.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R26 borrow as call argument in range header "
          "accepted",
          "[SOP Front End][D2-R26][pos]") {
  accepted<ASTRangeForStmt>("for (i : f(&s) .. hi) { x = i; } "
                            "for (i : lo .. f(&s) by f(&k)) { x = i; }");
}

TEST_CASE("SOP Front End: D2-R26 bare borrow in a range header is rejected",
          "[SOP Front End][D2-R26][neg]") {
  SECTION("a borrowed low bound") {
    rejected("for (i : &lo .. hi) { x = i; }", BORROW_POSITION);
  }
  SECTION("a borrowed high bound") {
    rejected("for (i : lo .. &hi) { x = i; }", BORROW_POSITION);
  }
  SECTION("a borrowed step") {
    rejected("for (i : lo .. hi by &k) { x = i; }", BORROW_POSITION);
  }
  SECTION("a borrow inside a literal bound") {
    rejected("for (i : [&lo] .. hi) { x = i; }", BORROW_POSITION);
  }
}

// ===========================================================================
// D2-R27  Non-goal: range endpoints and step are not checked.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R27 range endpoints and step not checked",
          "[SOP Front End][D2-R27][pos]") {
  accepted<ASTRangeForStmt>(
      "for (i : s .. [1] by 0) { i = 7; } for (i : f .. f by f) { x = i; }");
}

TEST_CASE("SOP Front End: D2-R27 range is still checked for shape",
          "[SOP Front End][D2-R27][neg]") {
  SECTION("a borrowed endpoint") {
    rejected("for (i : &s .. 1) { x = i; }", BORROW_POSITION);
  }
  SECTION("a borrowed length passed as the step") {
    rejected("for (i : lo .. hi by f(&#s)) { x = i; }", addressOf("#s"));
  }
}

// ===========================================================================
// D2-R32  A sequence-for creates no new borrow position (until D3-R17).
// ===========================================================================

TEST_CASE("SOP Front End: D2-R32 call argument in iterated expression accepted",
          "[SOP Front End][D2-R32][pos]") {
  accepted<ASTSeqForStmt>("for (e : read(&s)) { x = e; }");
}

TEST_CASE("SOP Front End: D2-R32 a direct borrow of a variable since D3",
          "[SOP Front End][D2-R32][pos]") {
  // D3-R17: `&x` of a plain variable is the for iterable's borrow position.
  accepted<ASTSeqForStmt>("for (e : &s) { x = e; }");
}

TEST_CASE("SOP Front End: D2-R32 invalid borrows in a sequence-for are "
          "rejected",
          "[SOP Front End][D2-R32][neg]") {
  SECTION("a direct borrow of an indexed variable") {
    rejected("for (e : &s[0]) { x = e; }", BORROW_POSITION);
  }
  SECTION("a borrowed length") {
    rejected("for (e : &#s) { x = e; }", addressOf("#s"));
  }
  SECTION("a borrowed slice") {
    rejected("for (e : &s[1:]) { x = e; }", addressOf("s[1:]"));
  }
  SECTION("a borrowed literal") {
    rejected("for (e : &[1, 2]) { x = e; }", addressOf("[1, 2]"));
  }
  SECTION("a borrow nested in a literal") {
    rejected("for (e : [&s]) { x = e; }", BORROW_POSITION);
  }
  SECTION("a borrow in the body") {
    rejected("for (e : s) { x = &e; }", BORROW_POSITION);
  }
}

// ===========================================================================
// D2-R33  Non-goal: the iterated expression's type and mode are not checked.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R33 iterated type and mode not checked",
          "[SOP Front End][D2-R33][pos]") {
  accepted<ASTSeqForStmt>("for (e : 1) { x = e; } for (e : s) { x = e; } "
                          "for (e : f) { x = e; }");
}

TEST_CASE("SOP Front End: D2-R33 sequence-for is still checked for shape",
          "[SOP Front End][D2-R33][neg]") {
  SECTION("a borrowed number") {
    rejected("for (e : &1) { x = e; }", addressOf("1"));
  }
  SECTION("an assigned element in the body") {
    rejected("for (e : 1) { e[0] = x; }", assignment("e[0]"));
  }
}

// ===========================================================================
// D2-R41  A lambda is neither an assignment target nor a borrow target.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R41 lambda in read positions accepted",
          "[SOP Front End][D2-R41][pos]") {
  accepted<ASTLambdaExpr>(
      "x = (a) => a; r = read((a) => a); x = ((a) => a)(1);");
}

TEST_CASE("SOP Front End: D2-R41 lambda as a target is rejected",
          "[SOP Front End][D2-R41][neg]") {
  SECTION("an assigned lambda") {
    rejected("((a) => a) = x;", assignment("(a) => a"));
  }
  SECTION("a borrowed lambda") {
    rejected("r = read(&((a) => a));", addressOf("(a) => a"));
  }
  SECTION("a borrowed lambda as the iterated sequence") {
    rejected("for (e : &((a) => a)) { x = e; }", addressOf("(a) => a"));
  }
}
