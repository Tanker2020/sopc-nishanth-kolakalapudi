// Deliverable 3 lambda tests (REQUIREMENTS3.md): a lambda's type, how it is
// called and passed, what it owns, and what it may capture.
//
// For each requirement: its positive tests (the ✓ rows of its table), then one
// negative test whose SECTIONs are its ✗ rows, named exactly as the table
// lists them.

#include "SOP3Helper.h"

using namespace SOP3;

namespace {

// REQUIREMENTS3.md D3-R23: the handout's lambda, on line 4 at column 6.
const std::string APPLY_PROGRAM =
    "apply(f, v) { return f(v); }\n"
    "main() { var g, i, acc; acc = 0;\n"
    "  for (i : 0 .. 3) { acc = acc + i; }\n"
    "  g = (x) => x + 1; return apply(g, 41) + acc; }\n";

} // namespace

// ===========================================================================
// D3-R23  A lambda has a function type; --ptype lists it and its params.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R23 a lambda has a function type",
          "[SOP Semantics][D3-R23][pos]") {
  accepted(APPLY_PROGRAM);
  auto types = view("--ptype", APPLY_PROGRAM);
  REQUIRE_THAT(types, ContainsSubstring("(x) => (x + 1) @4:6 : (int) -> int"));
  REQUIRE_THAT(types, ContainsSubstring("Params for lambda (x) => (x + 1) @4:6"));
  REQUIRE_THAT(types, ContainsSubstring("x : int"));
  REQUIRE_THAT(types, ContainsSubstring("g : (int) -> int"));
}

TEST_CASE("SOP Semantics: D3-R23 a lambda called against its type is "
          "rejected",
          "[SOP Semantics][D3-R23][neg]") {
  SECTION("called with two arguments") {
    rejected(program("g = (x) => x + 1; n = g(1, 2);"), TYPE_MISMATCH);
  }
  SECTION("called with a sequence") {
    rejected(program("g = (x) => x + 1; n = g([1]);"), TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R24  A lambda value has one type.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R24 a lambda used at one type",
          "[SOP Semantics][D3-R24][pos]") {
  accepted(program("h = (x) => x; a = h(1); b = h(2);"));
}

TEST_CASE("SOP Semantics: D3-R24 a named function used at two types",
          "[SOP Semantics][D3-R24][pos]") {
  accepted(program(PASS, "a = pass(1); t = pass([1]);"));
}

TEST_CASE("SOP Semantics: D3-R24 a lambda used at two types is rejected",
          "[SOP Semantics][D3-R24][neg]") {
  SECTION("an int and a sequence") {
    rejected(program("h = (x) => x; a = h(1); t = h([1]);"), TYPE_MISMATCH);
  }
  SECTION("an int and an owner") {
    rejected(program("h = (x) => x; a = h(1); r = h(alloc 1);"),
             TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R25  A use in a lambda body is typed by the declaration it resolves to.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R25 a parameter shadows a local of another type",
          "[SOP Semantics][D3-R25][pos]") {
  auto source = program("x = [1]; g = (x) => x + 1; n = g(2);");
  accepted(source);
  auto types = view("--ptype", source);
  REQUIRE_THAT(types, ContainsSubstring("x : Seq(int)"));
  REQUIRE_THAT(types, ContainsSubstring("Params for lambda (x) => (x + 1)"));
  REQUIRE_THAT(types, ContainsSubstring("x : int"));
}

TEST_CASE("SOP Semantics: D3-R25 a lambda parameter shadows a formal",
          "[SOP Semantics][D3-R25][pos]") {
  accepted(program(PASS + "keep2(p) { var g, n; g = (p) => pass(p); n = g(1); "
                          "return p; }\n",
                   "p = alloc 1; r = keep2(p); x = *r;"));
}

TEST_CASE("SOP Semantics: D3-R25 a lambda body that uses the outer name is "
          "typed by it",
          "[SOP Semantics][D3-R25][neg]") {
  SECTION("the outer name in the body") {
    rejected(program("x = [1]; g = (y) => x + 1;"), TYPE_MISMATCH);
  }
  SECTION("the lambda's result in the outer name") {
    rejected(program("x = [1]; g = (x) => x + 1; x = g(2);"), TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R26  A lambda is a function value and may be passed as one.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R26 a lambda passed to a higher-order function",
          "[SOP Semantics][D3-R26][pos]") {
  accepted(program(APPLY, "g = (x) => x + 1; n = apply(g, 41);"));
}

TEST_CASE("SOP Semantics: D3-R26 a named function passed to a higher-order "
          "function",
          "[SOP Semantics][D3-R26][pos]") {
  accepted(program(APPLY + ADDONE, "n = apply(addone, 41);"));
}

TEST_CASE("SOP Semantics: D3-R26 a function argument of the wrong type is "
          "rejected",
          "[SOP Semantics][D3-R26][neg]") {
  SECTION("a lambda with a sequence argument") {
    rejected(program(APPLY, "g = (x) => x + 1; n = apply(g, [1]);"),
             TYPE_MISMATCH);
  }
  SECTION("an int as the function") {
    rejected(program(APPLY, "n = apply(5, 1);"), TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R27  A lambda value is Copy; an owner passed to it moves.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R27 a lambda value is Copy",
          "[SOP Semantics][D3-R27][pos]") {
  auto source = program("g = (x) => x + 1; h = g; n = g(1) + h(2);");
  accepted(source);
  REQUIRE_THAT(view("--pownership", source),
               ContainsSubstring("local main.g : Copy"));
}

TEST_CASE("SOP Semantics: D3-R27 a lambda takes an owned argument",
          "[SOP Semantics][D3-R27][pos]") {
  auto source = program("g = (q) => #q; s = [1, 2]; n = g(s);");
  accepted(source);
  REQUIRE_THAT(view("--pownership", source),
               ContainsSubstring("main : 0 destroys"));
}

TEST_CASE("SOP Semantics: D3-R27 a generic lambda parameter used once",
          "[SOP Semantics][D3-R27][pos]") {
  accepted(program("make() { return (x) => [x]; }\n",
                   "g = make(); s = g(alloc 1); n = #s;"));
}

TEST_CASE("SOP Semantics: D3-R27 a sequence used after a lambda took it is "
          "rejected",
          "[SOP Semantics][D3-R27][neg]") {
  SECTION("used after the call") {
    rejected(program("g = (q) => #q; s = [1, 2]; n = g(s); x = s[0];"),
             USE_AFTER_MOVE);
  }
  SECTION("passed twice") {
    rejected(program("g = (q) => #q; s = [1, 2]; n = g(s); n = g(s);"),
             USE_AFTER_MOVE);
  }
  SECTION("an owned parameter used twice") {
    rejected(program("g = (q) => [q, q]; p = alloc 1; s = g(p);"),
               "moved more than once");
  }
  SECTION("its borrowed argument kept") {
    rejected(program("deref(p) { return *p; }\n",
                       "p = alloc 1; g = (x) => x; r = g(&p); n = deref(p);"),
               "returns a borrow");
  }
  SECTION("a shadowing parameter does not dispose of a formal") {
    rejected(program(PASS + "ignore(p) { return (p) => pass(p); }\n",
                       "p = alloc 1; g = ignore(p);"),
               "neither returns it nor passes it on");
  }
  SECTION("a generic lambda parameter used twice") {
    rejected(program("make() { return (x) => [x, x]; }\n",
                       "g = make(); p = alloc 1; s = g(p);"),
               "is used more than once");
  }
  SECTION("its borrowed argument kept through apply") {
    rejected(program(APPLY + "deref(p) { return *p; }\n",
                       "p = alloc 1; g = (x) => x; r = apply(g, &p); "
                       "n = deref(p);"),
               "returns a borrow");
  }
}

// ===========================================================================
// D3-R28  A lambda captures only Copy values that contain no borrow.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R28 a lambda captures a Copy local",
          "[SOP Semantics][D3-R28][pos]") {
  accepted(program("t = 1; g = (x) => x + t; n = g(1);"));
  accepted(program("s = [1, 2]; n = #s; g = (x) => x + n; m = g(1);"));
}

TEST_CASE("SOP Semantics: D3-R28 a generic capture of a Copy value",
          "[SOP Semantics][D3-R28][pos]") {
  accepted(program("make(x) { return (y) => x + y; }\n", "g = make(5); n = g(1);"));
}

TEST_CASE("SOP Semantics: D3-R28 curried lambdas capture Copy values",
          "[SOP Semantics][D3-R28][pos]") {
  accepted(program("make(p) { return (a) => (b) => a + b + p; }\n",
                   "g = make(1); h = g(2); n = h(3);"));
}

TEST_CASE("SOP Semantics: D3-R28 a lambda that captures an owner or a borrow "
          "is rejected",
          "[SOP Semantics][D3-R28][neg]") {
  SECTION("an owned sequence") {
    rejected(program("s = [1, 2]; g = (x) => x + #s;"), OWNED_CAPTURE,
             captures("s"));
  }
  SECTION("an owning reference") {
    rejected(program("p = alloc 1; g = (x) => x + *p;"), OWNED_CAPTURE,
             captures("p"));
  }
  SECTION("a borrowed binder") {
    rejected(program(READ_ELEM, "s = [alloc 1]; "
                                "for (e : &s) { g = (x) => x + readElem(e); }"),
             OWNED_CAPTURE, captures("e"));
  }
  SECTION("a generic capture of a borrow") {
    rejected(program("make(x) { return (y) => x; }\n", "p = alloc 1; g = make(&p);"),
               "which a lambda captures");
  }
  SECTION("a capture of an enclosing lambda's generic parameter") {
    rejected(program("make(p) { return (p) => (x) => p; }\n",
                       "g = make(0); p = alloc 1; h = g(p);"),
               "capture a formal parameter directly");
  }
}

// ===========================================================================
// D3-R29  Scope inside a lambda is the symbol table's, unchanged.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R29 a declared outer name is in scope",
          "[SOP Semantics][D3-R29][pos]") {
  accepted(program("t = 1; g = (x) => x + t;"));
}

TEST_CASE("SOP Semantics: D3-R29 a name not in scope inside a lambda is "
          "rejected",
          "[SOP Semantics][D3-R29][neg]") {
  SECTION("an undeclared name") {
    rejected(program("g = (x) => x + z;"), undeclared("z"));
  }
  SECTION("another lambda's parameter") {
    rejected(program("f = (y) => y; g = (x) => x + y;"), undeclared("y"));
  }
}
