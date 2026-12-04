// Deliverable 5: the bounds-fact analysis (REQUIREMENTS5 D5-R4 to D5-R9,
// D5-R16). Each test builds one program, runs BoundsFacts, and checks the
// --pbounds report: which accesses are proven, which are kept and why, and
// which bases T2 hoists.

#include "BoundsFacts.h"
#include "SOPHelper.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <sstream>
#include <string>

using Catch::Matchers::ContainsSubstring;

namespace {

//! Helpers the examples call. None of them indexes a sequence, so none
//! adds a line to the report.
const char *const kPrelude =
    "set(p, v) { *p = v; return 0; }\n"
    "bump(p) { *p = *p + 5; return 0; }\n"
    "shrink(s) { return s[0:1]; }\n"
    "peek(p) { return *p; }\n"
    "size(p) { return #*p; }\n";

//! The --pbounds report for \p source (after the prelude).
std::string report(const std::string &source) {
  auto checked = SOPFrontEnd::check(std::string(kPrelude) + source);
  auto facts = BoundsFacts::build(checked.ast.get(), checked.symbols.get());
  std::stringstream out;
  facts->print(out);
  return out.str();
}

//! The report for a main whose body is \p body.
std::string reportMain(const std::string &vars, const std::string &body) {
  return report("main() {\n  var " + vars + ";\n" + body + "\n  return 0;\n}\n");
}

const char *const kSum =
    "sum(q) { var i, t; t = 0; for (i : 0 .. #*q) { t = t + (*q)[i]; } "
    "return t; }\n";

} // namespace

// ---- D5-R4: the pattern ----------------------------------------------------

TEST_CASE("D5-R4 a read of a borrowed sequence in a range loop is proven",
          "[D5]") {
  auto r = report(kSum);
  REQUIRE_THAT(r, ContainsSubstring(
                      "(*q)[i] removed: i in [0, #*q); the loop writes "
                      "neither i nor q"));
}

TEST_CASE("D5-R4 a slot borrow and a read of a local sequence are proven",
          "[D5]") {
  auto r = reportMain("s, i, r, t", "  s = [1, 2, 3]; t = 0;\n"
                                    "  for (i : 0 .. #s) { r = peek(&s[i]); "
                                    "t = t + s[i]; }");
  REQUIRE_THAT(r, ContainsSubstring("&s[i] removed: i in [0, #s)"));
  REQUIRE_THAT(r, ContainsSubstring("s[i] removed: i in [0, #s)"));
}

TEST_CASE("D5-R4 an access outside a range loop is kept", "[D5]") {
  auto r = reportMain("s, x", "  s = [1, 2, 3]; x = s[1];");
  REQUIRE_THAT(r, ContainsSubstring("s[1] kept: not in the body of a range loop"));
}

TEST_CASE("D5-R4 an access inside a lambda in the body is kept", "[D5]") {
  auto r = reportMain("s, i, g, t",
                      "  s = [1, 2, 3]; t = 0;\n"
                      "  for (i : 0 .. #s) { g = (p) => (*p)[i]; t = t + g(&s); }");
  REQUIRE_THAT(r, ContainsSubstring("(*p)[i] kept: inside a lambda"));
}

// ---- D5-R5: lower bound and step --------------------------------------------

TEST_CASE("D5-R5 a literal start of at least 0 and a literal step are proven",
          "[D5]") {
  auto r = reportMain("s, i", "  s = [1, 2, 3];\n"
                              "  for (i : 1 .. #s by 2) { output s[i]; }");
  REQUIRE_THAT(r, ContainsSubstring("s[i] removed: i in [1, #s)"));
}

TEST_CASE("D5-R5 a negative or computed start is kept", "[D5]") {
  auto neg = reportMain("s, i", "  s = [1, 2, 3];\n"
                                "  for (i : -1 .. #s) { output s[i]; }");
  auto computed = reportMain("s, i, n", "  s = [1, 2, 3]; n = 0;\n"
                                        "  for (i : n .. #s) { output s[i]; }");
  const char *why = "kept: the lower bound is not an integer literal >= 0";
  REQUIRE_THAT(neg, ContainsSubstring(why));
  REQUIRE_THAT(computed, ContainsSubstring(why));
}

TEST_CASE("D5-R5 a variable, zero, or negative step is kept", "[D5]") {
  const char *why = "kept: the step is not a positive integer literal";
  REQUIRE_THAT(reportMain("s, i, k", "  s = [1, 2, 3]; k = 1;\n"
                                     "  for (i : 0 .. #s by k) { output s[i]; }"),
               ContainsSubstring(why));
  REQUIRE_THAT(reportMain("s, i", "  s = [1, 2, 3];\n"
                                  "  for (i : 0 .. #s by 0) { output s[i]; }"),
               ContainsSubstring(why));
  REQUIRE_THAT(reportMain("s, i", "  s = [1, 2, 3];\n"
                                  "  for (i : 0 .. #s by -1) { output s[i]; }"),
               ContainsSubstring(why));
}

// ---- D5-R6: index and bound --------------------------------------------------

TEST_CASE("D5-R6 an index other than the binder is kept", "[D5]") {
  auto r = reportMain("s, i", "  s = [1, 2, 3];\n"
                              "  for (i : 0 .. #s) { output s[i + 1]; }");
  REQUIRE_THAT(r, ContainsSubstring("kept: the index is not a loop variable"));
}

TEST_CASE("D5-R6 a bound that is not #b of the indexed sequence is kept",
          "[D5]") {
  auto plus = reportMain("s, i", "  s = [1, 2, 3];\n"
                                 "  for (i : 0 .. #s + 1) { output s[i]; }");
  auto other = reportMain("s, t, i", "  s = [1, 2, 3]; t = [1, 2, 3, 4];\n"
                                     "  for (i : 0 .. #t) { output s[i]; }");
  REQUIRE_THAT(plus, ContainsSubstring("s[i] kept: the bound is not #s"));
  REQUIRE_THAT(other, ContainsSubstring("s[i] kept: the bound is not #s"));
}

TEST_CASE("D5-R6 an outer binder indexing inside an inner loop is proven",
          "[D5]") {
  auto r = reportMain("s, i, j, t",
                      "  s = [1, 2, 3]; t = 0;\n"
                      "  for (i : 0 .. #s) { for (j : 0 .. 2) { t = t + s[i]; } }");
  REQUIRE_THAT(r, ContainsSubstring("s[i] removed: i in [0, #s)"));
}

// ---- D5-R7: writes in the body ------------------------------------------------

TEST_CASE("D5-R7 assigning the sequence or the formal is a write", "[D5]") {
  auto s = reportMain("s, i", "  s = [1, 2, 3];\n"
                              "  for (i : 0 .. #s) { output s[i]; s = shrink(s); }");
  auto p = report("f(p, q) { var i, t; t = 0; for (i : 0 .. #*p) "
                  "{ t = t + (*p)[i]; p = q; } return t; }\n");
  REQUIRE_THAT(s, ContainsSubstring("s[i] kept: the loop writes s: assigns it"));
  REQUIRE_THAT(p, ContainsSubstring("(*p)[i] kept: the loop writes p: assigns it"));
}

TEST_CASE("D5-R7 borrowing the binder or the sequence whole is a write",
          "[D5]") {
  auto i = reportMain("s, i, r", "  s = [1, 2, 3];\n"
                                 "  for (i : 0 .. #s) { r = bump(&i); output s[i]; }");
  auto s = reportMain("s, i, r", "  s = [1, 2, 3];\n"
                                 "  for (i : 0 .. #s) { r = size(&s); output s[i]; }");
  REQUIRE_THAT(i, ContainsSubstring("kept: the loop writes i: borrows it whole"));
  REQUIRE_THAT(s, ContainsSubstring("kept: the loop writes s: borrows it whole"));
}

TEST_CASE("D5-R7 a nested for rebinding the binder or the formal is a write",
          "[D5]") {
  auto i = reportMain("s, i", "  s = [1, 2, 3];\n"
                              "  for (i : 0 .. #s) { for (i : 5 .. 7) { output i; } "
                              "output s[i]; }");
  auto q = report("f(q, r) { var i; for (i : 0 .. #*q) { for (q : r) "
                  "{ output (*q)[i]; } } return 0; }\n");
  REQUIRE_THAT(i, ContainsSubstring(
                      "s[i] kept: the loop writes i: rebinds it in a nested for"));
  REQUIRE_THAT(q, ContainsSubstring(
                      "(*q)[i] kept: the loop writes q: rebinds it in a nested for"));
}

TEST_CASE("D5-R7 writing another variable is not a write of i or s", "[D5]") {
  auto r = reportMain("s, i, t", "  s = [1, 2, 3]; t = 0;\n"
                                 "  for (i : 0 .. #s) { t = t + s[i]; }");
  REQUIRE_THAT(r, ContainsSubstring("s[i] removed"));
}

// ---- D5-R9: hoisting -------------------------------------------------------------

TEST_CASE("D5-R9 a base whose variable the loop does not write is hoisted",
          "[D5]") {
  auto r = report("addto(a, b) { var i, r; for (i : 0 .. #*a) "
                  "{ r = set(&(*a)[i], (*a)[i] + (*b)[i]); } return 0; }\n");
  REQUIRE_THAT(r, ContainsSubstring("hoisted: *a; the loop does not write a"));
  // *b is not the bound's base, so its handle is not read early (D5-R10).
  REQUIRE_THAT(r, !ContainsSubstring("hoisted: *b"));
  REQUIRE_THAT(r, ContainsSubstring("(*b)[i] kept: the bound is not #*b"));
}

TEST_CASE("D5-R9 a base whose variable the loop writes is not hoisted", "[D5]") {
  auto r = reportMain("s, i", "  s = [1, 2, 3];\n"
                              "  for (i : 0 .. #s) { output s[i]; s = shrink(s); }");
  REQUIRE_THAT(r, !ContainsSubstring("hoisted: s"));
}

TEST_CASE("D5-R9 a variable declared in the body is not hoisted", "[D5]") {
  auto r = report("type Box = Full(v) | Empty;\n"
                  "f(p) { var i, v; v = [100, 200, 300]; for (i : 0 .. #v) "
                  "{ case *p of { Full(v) -> output v[i]; Empty -> output 0; } } "
                  "return 0; }\n");
  REQUIRE_THAT(r, !ContainsSubstring("hoisted: v"));
  REQUIRE_THAT(r, ContainsSubstring("v[i] kept"));
}

TEST_CASE("D5-R10 a base *p is hoisted only when the bound is #*p", "[D5]") {
  auto r = report("f(q, n) { var i, p, t; t = 0; p = q; "
                  "for (i : 0 .. n) { t = t + (*p)[i]; } "
                  "for (i : 0 .. #*p) { t = t + (*p)[i]; } return t; }\n");
  REQUIRE_THAT(r, ContainsSubstring("hoisted: *p; the loop does not write p"));
  // Only the second loop hoists *p: one hoisted line in all.
  REQUIRE(r.find("hoisted: *p") == r.rfind("hoisted: *p"));
}

TEST_CASE("D5-R7 a write after a case arm that reuses the name is a write",
          "[D5]") {
  auto r = report("type Box = Full(v) | Empty;\n"
                  "f() { var s, i; s = [1, 2, 3]; for (i : 0 .. #s) { "
                  "output s[i]; case Full([9]) of { Full(s) -> output 0; "
                  "Empty -> output 0; } s = shrink(s); } return 0; }\n");
  REQUIRE_THAT(r, ContainsSubstring("s[i] kept: the loop writes s"));
  REQUIRE_THAT(r, !ContainsSubstring("hoisted: s"));
}

TEST_CASE("D5-R7 assigning the binder is a write", "[D5]") {
  auto r = reportMain("s, i", "  s = [1, 2, 3];\n"
                              "  for (i : 0 .. #s) { output s[i]; i = i + 5; }");
  REQUIRE_THAT(r, ContainsSubstring("s[i] kept: the loop writes i: assigns it"));
}

// ---- D5-R16: non-goals are kept ---------------------------------------------------

TEST_CASE("D5-R16 a downward loop is kept", "[D5]") {
  auto r = reportMain("s, i", "  s = [1, 2, 3];\n"
                              "  for (i : #s .. 0 by -1) { output s[i]; }");
  REQUIRE_THAT(r, ContainsSubstring("s[i] kept"));
}
