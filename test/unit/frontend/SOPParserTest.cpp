#include "FrontEnd.h"
#include "ParseError.h"
#include "ParserHelper.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

// Deliverable 1 parser tests. A TOP/SOP file is a `program`, not a bare
// statement: wrap snippets in a function with a final `return`.
//
// When TOP.g4 is correct, Catch2 should report all [SOP Parser] cases passing.
// A REQUIRE_FALSE is still a passing Catch2 test: the *program* is supposed
// to be a parse error.
//
// Accept/reject use ParserHelper (CST only). Do not use FrontEnd::parse for
// accepted SOP programs in this deliverable; that also runs ASTBuilder.
// FrontEnd::parse is only for focused lexer/parser error messages.
//
// CTest-safe TEST_CASE names: no ';' (CTest delimiter) and no '[]' in the
// title (Catch2 filter mismatch). Use '-' instead of ';' in names.

namespace {

bool parsable(const char *program) {
  std::stringstream stream(program);
  return ParserHelper::is_parsable(stream);
}

std::string tree(const char *program) {
  std::stringstream stream(program);
  return ParserHelper::parsetree(stream);
}

} // namespace

//////////////////////////////////////////////////////////////////////////////
// Sequences: Literals (R1, R4, R10)
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: R4 catalog sequence literals accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() {
        var s, t, a, x;
        s = [1, 2*2, 3];
        s = [];
        s = [a, f(b), x + 1];
        t = [[1, 42], [3]];
        return 0;
      }
    )"));
}

TEST_CASE("SOP Parser: R4 empty sequence literal accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; x = []; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R4 nested sequence literals accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; x = [[2], [3, 4]]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R4 nested empty sequence literal accepted",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; x = [[], [3]]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R4 single-element sequence literal accepted",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; x = [1]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R4 elements may be arithmetic, calls, indexes, slices, "
          "length, parens",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() {
        var x, s;
        x = [1*3+4, 2 + 3, 4-5, f(b), s[0], s[1:2], #s, (1 + 2)];
        return 0;
      }
    )"));
}

TEST_CASE("SOP Parser: R4 trailing comma rejected - neighbor accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = [1, 2, ]; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; x = [1, 2]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R4 missing comma rejected - neighbor accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = [1 2]; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; x = [1, 2]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R4 double comma rejected - neighbor accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = [1,,2]; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; x = [1, 2]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R4 leading comma rejected - neighbor accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = [,1]; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; x = [1]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R4 missing closing bracket rejected - neighbor accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = [1, 2, 3; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; x = [1, 2, 3]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R10 CST of x = seq literal - keeps brackets and comma",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var x; x = [1, 2]; return 0; })");
  REQUIRE(t.find("(assignStmt (expr x) = (expr [ (expr 1) , (expr 2) ]) ;)") !=
          std::string::npos);
}

TEST_CASE("SOP Parser: R10 CST of empty seq still has bracket tokens",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var x; x = []; return 0; })");
  REQUIRE(t.find("(assignStmt (expr x) = (expr [ ]) ;)") != std::string::npos);
}

TEST_CASE("SOP Parser: R10 CST nested literals are nested expr nodes",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var x; x = [[1], [2]]; return 0; })");
  REQUIRE(t.find("(expr [ (expr [ (expr 1) ]) , (expr [ (expr 2) ]) ])") !=
          std::string::npos);
}

//////////////////////////////////////////////////////////////////////////////
// Sequences: Indexing (R5, R11)
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: R5 indexing accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, s, i; x = s[0]; x = s[i + 1]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R5 chained indexing accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, s; x = s[0][1]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R5 empty index rejected - neighbor index at zero accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x, s; x = s[]; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x, s; x = s[0]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R11 CST index has no colon", "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return s[0]; })");
  REQUIRE(t.find("(expr (expr s) [ (expr 0) ])") != std::string::npos);
  REQUIRE(t.find(":") == std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST chained index is left-associative",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return s[0][1]; })");
  REQUIRE(t.find("(expr (expr (expr s) [ (expr 0) ]) [ (expr 1) ])") !=
          std::string::npos);
}

//////////////////////////////////////////////////////////////////////////////
// Sequences: Slicing (R7, R11)
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: R7 all four slice forms accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() {
        var x, s, lo, hi, i;
        x = s[lo:hi];
        x = s[i+1:];
        x = s[:#s];
        x = s[:];
        return 0;
      }
    )"));
}

TEST_CASE("SOP Parser: R7 chained slices accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, s; x = s[:][:]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R7 slice bounds may be slices (type error later)",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, s; x = s[s[1:2]:s[3:4]]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R7 three-component slice rejected - neighbor accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x, s; x = s[1:2:3]; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x, s; x = s[1:2]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R7 double colon rejected - neighbor s[:] accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x, s; x = s[::]; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x, s; x = s[:]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R11 CST slice keeps colon - index neighbor has none",
          "[SOP Parser]") {
  std::string slice = tree(R"(main() { var s; return s[0:1]; })");
  REQUIRE(slice.find("(expr (expr s) [ (expr 0) : (expr 1) ])") !=
          std::string::npos);

  std::string index = tree(R"(main() { var s; return s[0]; })");
  REQUIRE(index.find("(expr (expr s) [ (expr 0) ])") != std::string::npos);
  REQUIRE(index.find(":") == std::string::npos);
}

TEST_CASE("SOP Parser: R11 CST omitted-bound slice s[:]", "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return s[:]; })");
  REQUIRE(t.find("(expr (expr s) [ : ])") != std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST slice then index is left-associative",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return s[0:1][2]; })");
  REQUIRE(t.find("(expr (expr (expr s) [ (expr 0) : (expr 1) ]) [ (expr 2) ])") !=
          std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST index then slice is left-associative",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return s[0][1:2]; })");
  REQUIRE(t.find("(expr (expr (expr s) [ (expr 0) ]) [ (expr 1) : (expr 2) ])") !=
          std::string::npos);
}

//////////////////////////////////////////////////////////////////////////////
// Sequences: Length (R2, R6, R9, R12)
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: R6 length accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, s; x = #s; x = #(s[1:3]); x = #(1+3); return 0; }
    )"));
}

TEST_CASE("SOP Parser: R2 ## lexes as two # tokens and nested length parses",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, s; x = ##s; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R6 postfix s# rejected - neighbor #s accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x, s; x = s#; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x, s; x = #s; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R6 length without operand rejected - neighbor #s accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = #; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x, s; x = #s; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R9 CST #s[0] is length of index, not index of length",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return #s[0]; })");
  REQUIRE(t.find("(expr # (expr (expr s) [ (expr 0) ]))") != std::string::npos);
  REQUIRE(t.find("(expr (expr # (expr s)) [ (expr 0) ])") == std::string::npos);
}

TEST_CASE("SOP Parser: R9 CST (#s)[0] is index of parenthesized length",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return (#s)[0]; })");
  REQUIRE(t.find("(expr (expr ( (expr # (expr s)) )) [ (expr 0) ])") !=
          std::string::npos);
}

TEST_CASE("SOP Parser: R12 CST length node is # then operand", "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return #s; })");
  REQUIRE(t.find("(expr # (expr s))") != std::string::npos);
}

//////////////////////////////////////////////////////////////////////////////
// Sequences: precedence, associativity, index-vs-slice (R8, R11)
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: R8 CST f(s)[1] is index of call", "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return f(s)[1]; })");
  REQUIRE(t.find("(expr (expr (expr f) ( (expr s) )) [ (expr 1) ])") !=
          std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST *s[0] is deref of index", "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return *s[0]; })");
  REQUIRE(t.find("(expr * (expr (expr s) [ (expr 0) ]))") != std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST &s[0][1] is borrow of chained index",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return &s[0][1]; })");
  REQUIRE(t.find("(expr & (expr (expr (expr s) [ (expr 0) ]) [ (expr 1) ]))") !=
          std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST *f(s)[0] is deref of index of call",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return *f(s)[0]; })");
  REQUIRE(t.find("(expr * (expr (expr (expr f) ( (expr s) )) [ (expr 0) ]))") !=
          std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST s[0] + s[1] indexes are operands of add",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return s[0] + s[1]; })");
  REQUIRE(t.find("(expr (expr (expr s) [ (expr 0) ]) + (expr (expr s) [ "
                 "(expr 1) ]))") != std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST 2 * s[0] is mul of index, not index of mul",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return 2 * s[0]; })");
  REQUIRE(t.find("(expr (expr 2) * (expr (expr s) [ (expr 0) ]))") !=
          std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST s[i + 1] add is inside the index",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s, i; return s[i + 1]; })");
  REQUIRE(t.find("(expr (expr s) [ (expr (expr i) + (expr 1)) ])") !=
          std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST s[s[0]:s[1]] indexes are slice bounds",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return s[s[0]:s[1]]; })");
  REQUIRE(t.find("(expr (expr s) [ (expr (expr s) [ (expr 0) ]) : (expr "
                 "(expr s) [ (expr 1) ]) ])") != std::string::npos);
}

TEST_CASE("SOP Parser: R8 CST s[0:1][2:3] chained slices left-assoc",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { var s; return s[0:1][2:3]; })");
  REQUIRE(t.find("(expr (expr (expr s) [ (expr 0) : (expr 1) ]) [ (expr 2) : "
                 "(expr 3) ])") != std::string::npos);
}

TEST_CASE("SOP Parser: R13 untyped operands still parse", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, f; x = #f; x = [1][true]; return 0; }
    )"));
}

//////////////////////////////////////////////////////////////////////////////
// Sequences: other malformed programs with focused parser errors
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: missing close bracket is a focused parse error",
          "[SOP Parser]") {
  std::stringstream stream;
  stream << R"(
      main() { var x; x = [1, 2; return 0; }
    )";
  REQUIRE_THROWS_WITH(FrontEnd::parse(stream),
                      Catch::Matchers::ContainsSubstring("]"));
}

TEST_CASE("SOP Parser: trailing comma is a focused parse error",
          "[SOP Parser]") {
  std::stringstream stream;
  stream << R"(
      main() { var x; x = [1, 2, ]; return 0; }
    )";
  REQUIRE_THROWS_AS(FrontEnd::parse(stream), ParseError);
}

TEST_CASE("SOP Parser: s# is a focused parse error", "[SOP Parser]") {
  std::stringstream stream;
  stream << R"(
      main() { var x, s; x = s#; return 0; }
    )";
  REQUIRE_THROWS_AS(FrontEnd::parse(stream), ParseError);
}

TEST_CASE("SOP Parser: R1 unmatched closing bracket rejected", "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = 1, 2]; return 0; }
    )"));
}

//////////////////////////////////////////////////////////////////////////////
// Numeric-range for loops (R16–R19, R21–R24)
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: R19 catalog numeric-range for accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() {
        var x, hi, lo;
        for (i : min() .. hi) { x = i; }
        for (i : lo .. hi by 2*f()) { x = i; }
        return 0;
      }
    )"));
}

TEST_CASE("SOP Parser: R19 range for without by accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1 .. 5) { x = i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R19 range for with by accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1 .. 5 by 2) { x = i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R22 bare assignment body accepted like while",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1 .. 5) x = i; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1 .. 5) { x = i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R22 bare output body accepted like while",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { for (i : 1 .. 5) output i; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { for (i : 1 .. 5) { output i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R19 second by rejected - neighbor one by accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; for (i : 1 .. 5 by 2 by 3) { x = i; } return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1 .. 5 by 2) { x = i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R19 non-identifier loop variable rejected - neighbor "
          "accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x, p; for (1 : 1 .. 5) { x = 1; } return 0; }
    )"));
  REQUIRE_FALSE(parsable(R"(
      main() { var x, p; for (*p : 1 .. 5) { x = 1; } return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1 .. 5) { x = i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R21 .. as expression rejected - neighbor range-for "
          "accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = 1 .. 5; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1 .. 5) { x = i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R22 return inside for block rejected - neighbor block "
          "accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { for (i : 1 .. 5) { return i; } return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1 .. 5) { x = i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R24 CST range-for keeps .. and optional by",
          "[SOP Parser]") {
  std::string withBy =
      tree(R"(main() { var x; for (i : 1 .. 5 by 2) { x = i; } return 0; })");
  REQUIRE(withBy.find("(rangeForStmt for ( i : (expr 1) .. (expr 5) by "
                      "(expr 2) )") != std::string::npos);
  REQUIRE(withBy.find("(blockStmt") != std::string::npos);

  std::string noBy =
      tree(R"(main() { var x; for (i : 1 .. 5) { x = i; } return 0; })");
  REQUIRE(noBy.find("(rangeForStmt for ( i : (expr 1) .. (expr 5) )") !=
          std::string::npos);
  REQUIRE(noBy.find("by") == std::string::npos);
}

TEST_CASE("SOP Parser: R22 CST bare assignment body is assignStmt not a block",
          "[SOP Parser]") {
  std::string t =
      tree(R"(main() { var x; for (i : 1 .. 5) x = i; return 0; })");
  REQUIRE(t.find("(rangeForStmt for ( i : (expr 1) .. (expr 5) ) "
                 "(statement (assignStmt (expr x) = (expr i) ;)))") !=
          std::string::npos);
  REQUIRE(t.find("(blockStmt") == std::string::npos);
}

//////////////////////////////////////////////////////////////////////////////
// Sequence for loops (R20, R25)
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: R20 catalog sequence for accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() {
        var x, s;
        for (e : s) { x = e; }
        for (e : &s) { x = e; }
        return 0;
      }
    )"));
}

TEST_CASE("SOP Parser: R26 for over a non-sequence still parses",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; for (e : 1) { x = e; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R20 sequence for over a slice accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, s; for (e : s[1:3]) { x = e; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R20 non-identifier loop variable rejected - neighbor "
          "accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x, s; for (1 : s) { x = 1; } return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x, s; for (e : s) { x = e; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R22 sequence-for bare assignment body accepted",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x, s; for (e : s) x = e; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var x, s; for (e : s) { x = e; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R17 .. without spaces is one token in a range-for",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; for (i : 1..5) { x = i; } return 0; }
    )"));
}

TEST_CASE("SOP Parser: R16 for is a keyword, not an identifier",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var for; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R18 by is a keyword, not an identifier",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var by; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R23 for is a statement, not an expression",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var x; x = for (i : 1 .. 5) { x = i; }; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R25 CST sequence-for has no ..", "[SOP Parser]") {
  std::string t =
      tree(R"(main() { var x, s; for (e : s) { x = e; } return 0; })");
  REQUIRE(t.find("for") != std::string::npos);
  REQUIRE(t.find("..") == std::string::npos);
  REQUIRE(t.find("(expr s)") != std::string::npos);
}

TEST_CASE("SOP Parser: R25 CST for (e : &s) iterated expr is a borrow",
          "[SOP Parser]") {
  std::string t =
      tree(R"(main() { var x, s; for (e : &s) { x = e; } return 0; })");
  REQUIRE(t.find("(expr & (expr s))") != std::string::npos);
  REQUIRE(t.find("..") == std::string::npos);
}

//////////////////////////////////////////////////////////////////////////////
// Lambdas (R28–R34)
//////////////////////////////////////////////////////////////////////////////

TEST_CASE("SOP Parser: R29 catalog lambdas accepted", "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() {
        var f, g, h;
        f = (x) => x + 1;
        g = (x, y) => f(x) + y;
        h = (x) => (y) => x + y;
        return 0;
      }
    )"));
}

TEST_CASE("SOP Parser: R29 single-, multi-, and nested-parameter lambdas "
          "accepted",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() {
        var f, g, h;
        f = (x) => x;
        g = (x, y, z) => x + y + z;
        h = (x) => (y) => (z) => x;
        return 0;
      }
    )"));
}

TEST_CASE("SOP Parser: R30 parenthesized lambda as callee accepted",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var x; x = ((x) => x + 1)(5); return 0; }
    )"));
}

TEST_CASE("SOP Parser: R28 => is distinct from case ->", "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var f; f = (x) -> x; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var f; f = (x) => x; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R29 empty parameter list rejected - neighbor accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var f; f = () => 5; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var f; f = (x) => 5; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R29 non-identifier parameter rejected - neighbor "
          "accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var f; f = (1) => 1; return 0; }
    )"));
  REQUIRE_FALSE(parsable(R"(
      main() { var f; f = (x + 1) => x; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var f; f = (x) => x; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R29 block body rejected - neighbor expression body "
          "accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var f; f = (x) => { return x; }; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var f; f = (x) => x; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R32 ((x) => x) => y rejected - neighbor nested lambda "
          "accepted",
          "[SOP Parser]") {
  REQUIRE_FALSE(parsable(R"(
      main() { var f; f = ((x) => x) => y; return 0; }
    )"));
  REQUIRE(parsable(R"(
      main() { var f; f = (x) => (y) => x; return 0; }
    )"));
}

TEST_CASE("SOP Parser: R33 CST lambda keeps => and body is additive",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { return (x) => x + 1; })");
  REQUIRE(t.find("=>") != std::string::npos);
  REQUIRE(t.find("(expr (expr x) + (expr 1))") != std::string::npos);
}

TEST_CASE("SOP Parser: R31 CST (x) => x + 1 body includes add", "[SOP Parser]") {
  std::string t = tree(R"(main() { return (x) => x + 1; })");
  const bool compact =
      t.find("(expr (x) => (expr (expr x) + (expr 1)))") != std::string::npos;
  const bool spaced =
      t.find("(expr ( x ) => (expr (expr x) + (expr 1)))") != std::string::npos;
  REQUIRE((compact || spaced));
}

TEST_CASE("SOP Parser: R32 CST nested lambda is right-associative",
          "[SOP Parser]") {
  std::string t = tree(R"(main() { return (x) => (y) => x + y; })");
  const bool compact =
      t.find("(expr (x) => (expr (y) => (expr (expr x) + (expr y))))") !=
      std::string::npos;
  const bool spaced =
      t.find("(expr ( x ) => (expr ( y ) => (expr (expr x) + (expr y))))") !=
      std::string::npos;
  REQUIRE((compact || spaced));
}

TEST_CASE("SOP Parser: R34 CST lambda-vs-call: ((x) => x + 1)(5) is a call",
          "[SOP Parser]") {
  std::string call = tree(R"(main() { return ((x) => x + 1)(5); })");
  const bool callCompact =
      call.find("(expr (expr ( (expr (x) => (expr (expr x) + (expr 1))) )) ( "
                "(expr 5) ))") != std::string::npos;
  const bool callSpaced =
      call.find("(expr (expr ( (expr ( x ) => (expr (expr x) + (expr 1))) )) ( "
                "(expr 5) ))") != std::string::npos;
  REQUIRE((callCompact || callSpaced));

  std::string lambda = tree(R"(main() { return (x) => x + 1; })");
  REQUIRE(lambda.find("=>") != std::string::npos);
  REQUIRE(lambda.find("(expr 5)") == std::string::npos);
}

TEST_CASE("SOP Parser: R34 CST (x) => x(5) is a lambda whose body is a call",
          "[SOP Parser]") {
  std::string bodyCall = tree(R"(main() { return (x) => x(5); })");
  const bool bodyCompact =
      bodyCall.find("(expr (x) => (expr (expr x) ( (expr 5) )))") !=
      std::string::npos;
  const bool bodySpaced =
      bodyCall.find("(expr ( x ) => (expr (expr x) ( (expr 5) )))") !=
      std::string::npos;
  REQUIRE((bodyCompact || bodySpaced));

  std::string applied = tree(R"(main() { return ((x) => x)(5); })");
  const bool appliedCompact =
      applied.find("(expr (expr ( (expr (x) => (expr x)) )) ( (expr 5) ))") !=
      std::string::npos;
  const bool appliedSpaced =
      applied.find("(expr (expr ( (expr ( x ) => (expr x)) )) ( (expr 5) ))") !=
      std::string::npos;
  REQUIRE((appliedCompact || appliedSpaced));
}

TEST_CASE("SOP Parser: R39 lambda body may be a sequence literal",
          "[SOP Parser]") {
  REQUIRE(parsable(R"(
      main() { var f; f = (x) => [x, x + 1]; return 0; }
    )"));
}

TEST_CASE("SOP Parser: empty lambda params is a focused parse error",
          "[SOP Parser]") {
  std::stringstream stream;
  stream << R"(
      main() { var f; f = () => 5; return 0; }
    )";
  REQUIRE_THROWS_AS(FrontEnd::parse(stream), ParseError);
}

TEST_CASE("SOP Parser: .. as expression is a focused parse error",
          "[SOP Parser]") {
  std::stringstream stream;
  stream << R"(
      main() { var x; x = 1 .. 5; return 0; }
    )";
  REQUIRE_THROWS_AS(FrontEnd::parse(stream), ParseError);
}

TEST_CASE("SOP Parser: programs directory files parse", "[SOP Parser]") {
  const auto dir = std::filesystem::path(__FILE__).parent_path().parent_path()
                       .parent_path()
                       .parent_path() / "programs";
  const char *files[] = {"seq-index.top",   "seq-slice.top",
                         "range-loop.top",  "borrow-seq.top",
                         "lambda-value.top", "seq-and-lambda.top",
                         "semantic-later.top"};
  for (const char *name : files) {
    std::ifstream in(dir / name);
    REQUIRE(in.good());
    REQUIRE(ParserHelper::is_parsable(in));
  }
}
