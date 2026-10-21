// Deliverable 3 cross-construct tests (REQUIREMENTS3.md): for loops in the
// control-flow graph, calls through function values, no regression for TOP,
// and the run-time properties the semantics leaves alone.
//
// For each requirement: its positive tests (the ✓ rows of its table), then one
// negative test whose SECTIONs are its ✗ rows, named exactly as the table
// lists them.

#include "SOP3Helper.h"

using namespace SOP3;

namespace {

// REQUIREMENTS3.md D3-R32: a TOP program, with `&b` on line 8 at column 11.
const std::string TOP_PROGRAM = "keep(p) { return p; }\n"
                                "size(q) { var v; v = *q; return v; }\n"
                                "peek(r) { return **r; }\n"
                                "main() {\n"
                                "  var a, b, n, m;\n"
                                "  a = alloc 5;\n"
                                "  b = keep(a);\n"
                                "  m = peek(&b);\n"
                                "  n = size(b);\n"
                                "  return n + m;\n"
                                "}\n";

// The --pcfg=ascii line for the block whose statement starts with `header`
// is followed by its edges: a true edge and a false edge.
void loopBlockHasBothEdges(const std::string &cfg, const std::string &header) {
  CAPTURE(cfg, header);
  auto at = cfg.find(header);
  REQUIRE(at != std::string::npos);
  auto lineEnd = cfg.find('\n', at);
  REQUIRE(lineEnd != std::string::npos);
  auto edges = cfg.substr(lineEnd + 1);
  auto first = edges.substr(0, edges.find('\n'));
  auto rest = edges.substr(edges.find('\n') + 1);
  auto second = rest.substr(0, rest.find('\n'));
  REQUIRE_THAT(first, ContainsSubstring("true ->"));
  REQUIRE_THAT(second, ContainsSubstring("false ->"));
}

} // namespace

// ===========================================================================
// D3-R30  Both for forms are loops in the control-flow graph.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R30 a range for is a loop in the CFG",
          "[SOP Semantics][D3-R30][pos]") {
  auto cfg = view("--pcfg=ascii",
                  program("acc = 0; for (i : 0 .. 3) { acc = acc + i; }"));
  loopBlockHasBothEdges(cfg, "for (i : 0 .. 3)");
}

TEST_CASE("SOP Semantics: D3-R30 a sequence for is a loop in the CFG",
          "[SOP Semantics][D3-R30][pos]") {
  auto cfg = view("--pcfg=ascii",
                  program("s = [1, 2, 3]; acc = 0; "
                          "for (e : &s) { acc = acc + e; }"));
  loopBlockHasBothEdges(cfg, "for (e : &s)");
}

TEST_CASE("SOP Semantics: D3-R30 other statements do not build a for loop "
          "block",
          "[SOP Semantics][D3-R30][neg]") {
  SECTION("a while loop") {
    auto cfg = view("--pcfg=ascii",
                    program("acc = 5; while (acc > 3) { acc = acc - 1; }"));
    REQUIRE_THAT(cfg, ContainsSubstring("while"));
    REQUIRE_THAT(cfg, !ContainsSubstring("for ("));
  }
  SECTION("straight-line statements") {
    auto cfg = view("--pcfg=ascii", program("acc = 1; acc = 2;"));
    REQUIRE_THAT(cfg, !ContainsSubstring("for ("));
    REQUIRE_THAT(cfg, !ContainsSubstring("true ->"));
  }
}

// ===========================================================================
// D3-R31  A call through a function value consumes what its targets do.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R31 a lambda reached through a parameter takes "
          "its argument",
          "[SOP Semantics][D3-R31][pos]") {
  auto source = program(APPLY2, "g = (q) => #q; s = [1, 2]; n = apply2(g, s);");
  accepted(source);
  REQUIRE_THAT(view("--pownership", source),
               ContainsSubstring("main : 0 destroys"));
}

TEST_CASE("SOP Semantics: D3-R31 a sequence used after a function value took "
          "it is rejected",
          "[SOP Semantics][D3-R31][neg]") {
  SECTION("a lambda target") {
    rejected(program(APPLY2,
                     "g = (q) => #q; s = [1, 2]; n = apply2(g, s); x = s[0];"),
             USE_AFTER_MOVE);
  }
  SECTION("a named function target") {
    rejected(program(APPLY2 + SIZE,
                     "s = [1, 2]; n = apply2(size, s); x = s[0];"),
             USE_AFTER_MOVE);
  }
}

// ===========================================================================
// D3-R32  TOP programs keep their results.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R32 TOP programs keep their results",
          "[SOP Semantics][D3-R32][pos]") {
  accepted(TOP_PROGRAM);
  auto summary = view("--pownership", TOP_PROGRAM);
  REQUIRE_THAT(summary, ContainsSubstring("local main.a : Own"));
  REQUIRE_THAT(summary, ContainsSubstring("size : 1 destroy"));
  REQUIRE_THAT(summary, ContainsSubstring("main : 0 destroys"));
  REQUIRE_THAT(
      view("--pborrow --constraint", TOP_PROGRAM),
      ContainsSubstring("[borrow] 8:11 &b -> approved; direct argument 0 of peek"));
}

TEST_CASE("SOP Semantics: D3-R32 TOP ownership errors are still rejected",
          "[SOP Semantics][D3-R32][neg]") {
  SECTION("use after move of an owning reference") {
    rejected(program("p = alloc 1; r = p; x = *p;"), USE_AFTER_MOVE);
  }
  SECTION("an owned alloc payload") {
    rejected(program("p = alloc 1; r = alloc p;"),
             "alloc payload must not be an owned value");
  }
}

// ===========================================================================
// D3-R33  Run-time properties are not checked.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R33 run-time properties are not checked",
          "[SOP Semantics][D3-R33][pos]") {
  accepted(program("s = [1, 2, 3]; x = s[5];"));
  accepted(program("s = [1, 2, 3]; u = s[2:1];"));
  accepted(program("for (i : 0 .. 3 by 0) { acc = i; }"));
}

TEST_CASE("SOP Semantics: D3-R33 type errors in the same positions are still "
          "rejected",
          "[SOP Semantics][D3-R33][neg]") {
  SECTION("a sequence index") {
    rejected(program("s = [1]; x = s[[0]];"), TYPE_MISMATCH);
  }
  SECTION("a sequence bound") {
    rejected(program("s = [1]; u = s[0:[1]];"), TYPE_MISMATCH);
  }
}
