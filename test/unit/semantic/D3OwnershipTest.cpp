// Deliverable 3 ownership tests (REQUIREMENTS3.md): which SOP values own a
// resource, what moves them, and what is released by whom.
//
// For each requirement: its positive tests (the ✓ rows of its table), then one
// negative test whose SECTIONs are its ✗ rows, named exactly as the table
// lists them.

#include "SOP3Helper.h"

using namespace SOP3;

// ===========================================================================
// D3-R3  Every sequence is Own, whatever its elements.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R3 a sequence is Own whatever its elements",
          "[SOP Semantics][D3-R3][pos]") {
  REQUIRE_THAT(view("--pownership", program("s = [1, 2, 3];")),
               ContainsSubstring("local main.s : Own"));
  REQUIRE_THAT(view("--pownership", program("s = [alloc 1, alloc 2];")),
               ContainsSubstring("local main.s : Own"));
  REQUIRE_THAT(view("--pownership", program("t = [[1], [2]];")),
               ContainsSubstring("local main.t : Own"));
}

TEST_CASE("SOP Semantics: D3-R3 values read from a sequence are classified "
          "by their own type",
          "[SOP Semantics][D3-R3][neg]") {
  SECTION("its length") {
    REQUIRE_THAT(view("--pownership", program("s = [1, 2]; n = #s;")),
                 ContainsSubstring("local main.n : Copy"));
  }
  SECTION("an int element") {
    REQUIRE_THAT(view("--pownership", program("s = [1, 2]; x = s[0];")),
                 ContainsSubstring("local main.x : Copy"));
  }
}

// ===========================================================================
// D3-R4  TOP's move rules apply to sequence variables unchanged.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R4 a sequence moves on assignment",
          "[SOP Semantics][D3-R4][pos]") {
  auto source = program("s = [1, 2]; t = s; x = t[0];");
  accepted(source);
  REQUIRE_THAT(view("--pownership --constraint", source),
               ContainsSubstring("move s"));
}

TEST_CASE("SOP Semantics: D3-R4 TOP's move rules reject misuse of a sequence",
          "[SOP Semantics][D3-R4][neg]") {
  SECTION("use after move") {
    rejected(program("s = [1, 2]; t = s; x = s[0];"), USE_AFTER_MOVE);
  }
  SECTION("assign over a live sequence") {
    rejected(program("s = [1, 2]; s = [3, 4];"), ASSIGN_OVER_LIVE);
  }
  SECTION("moved on one path") {
    rejected(program(SIZE, "s = [1, 2]; if (n > 0) { x = size(s); }"),
             JOIN_DISAGREEMENT);
  }
}

// ===========================================================================
// D3-R5  A named sequence Owned at exit gets exactly one destroy.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R5 a named sequence is destroyed once at exit",
          "[SOP Semantics][D3-R5][pos]") {
  REQUIRE_THAT(view("--pownership", program("s = [1, 2, 3]; x = s[0];")),
               ContainsSubstring("main : 1 destroy"));
  REQUIRE_THAT(view("--pownership", program("s = [alloc 1, alloc 2];")),
               ContainsSubstring("main : 1 destroy"));
}

TEST_CASE("SOP Semantics: D3-R5 a sequence that leaves its function is not "
          "destroyed there",
          "[SOP Semantics][D3-R5][neg]") {
  SECTION("moved into a callee") {
    auto summary =
        view("--pownership", program(SIZE, "s = [1, 2, 3]; n = size(s);"));
    REQUIRE_THAT(summary, ContainsSubstring("main : 0 destroys"));
    REQUIRE_THAT(summary, ContainsSubstring("size : 1 destroy"));
  }
  SECTION("returned") {
    auto summary = view("--pownership",
                        program("mk2() { var s; s = [1]; return s; }\n", ""));
    REQUIRE_THAT(summary, ContainsSubstring("mk2 : 0 destroys"));
  }
  SECTION("an owner moved into a literal") {
    auto source = program("p = alloc 1; t = [p];");
    REQUIRE_THAT(view("--pownership", source),
                 ContainsSubstring("main : 1 destroy"));
    rejected(program("p = alloc 1; t = [p]; x = *p;"), USE_AFTER_MOVE);
  }
}

// ===========================================================================
// D3-R7  An owned element may be borrowed, never taken by value.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R7 a Copy element is read by value",
          "[SOP Semantics][D3-R7][pos]") {
  accepted(program("s = [1, 2]; x = s[0];"));
}

TEST_CASE("SOP Semantics: D3-R7 an owned element is read through a borrow",
          "[SOP Semantics][D3-R7][pos]") {
  accepted(program(READ_ELEM, "s = [alloc 1, alloc 2]; x = readElem(&s[0]);"));
}

TEST_CASE("SOP Semantics: D3-R7 an owned element taken by value is rejected",
          "[SOP Semantics][D3-R7][neg]") {
  SECTION("assigned") {
    rejected(program("s = [alloc 1]; x = s[0];"), OWNED_ELEMENT);
  }
  SECTION("passed by value") {
    rejected(program(PASS, "s = [alloc 1]; x = pass(s[0]);"), OWNED_ELEMENT);
  }
  SECTION("placed in a literal") {
    rejected(program("s = [alloc 1]; t = [s[0]];"), OWNED_ELEMENT);
  }
  SECTION("a generic element taken at an owned instance") {
    rejected(program("touch(q) { var t; t = [q[0]]; return q; }\n",
                       "s = [alloc 1]; t = touch(s);"),
               OWNED_ELEMENT);
  }
}

// ===========================================================================
// D3-R10  A slice is a new owner of copies; undefined over owned elements.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R10 a slice is a new owner",
          "[SOP Semantics][D3-R10][pos]") {
  auto source = program("s = [1, 2, 3]; u = s[0:2]; x = s[0] + u[0];");
  accepted(source);
  auto summary = view("--pownership", source);
  REQUIRE_THAT(summary, ContainsSubstring("local main.u : Own"));
  REQUIRE_THAT(summary, ContainsSubstring("main : 2 destroys"));
}

TEST_CASE("SOP Semantics: D3-R10 a slice of owned elements is rejected",
          "[SOP Semantics][D3-R10][neg]") {
  SECTION("a named slice of owned elements") {
    rejected(program("s = [alloc 1, alloc 2]; u = s[0:1];"), COPYING_SLICE);
  }
  SECTION("an unnamed slice of owned elements") {
    rejected(program("s = [alloc 1, alloc 2]; n = #s[0:1];"), COPYING_SLICE);
  }
  SECTION("a generic slice at an owned instance") {
    rejected(program("touch(q) { var t; t = q[:]; return q; }\n",
                       "s = [alloc 1]; t = touch(s);"),
               COPYING_SLICE);
  }
}

// ===========================================================================
// D3-R12  #e reads without moving; unnamed operands add no destroy.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R12 length does not move its operand",
          "[SOP Semantics][D3-R12][pos]") {
  accepted(program("s = [1, 2]; n = #s; t = s;"));
}

TEST_CASE("SOP Semantics: D3-R12 unnamed sequences add no destroy",
          "[SOP Semantics][D3-R12][pos]") {
  auto source = program(MK, "s = [1, 2, 3]; n = #mk() + #(s[1:3]);");
  accepted(source);
  auto summary = view("--pownership", source);
  REQUIRE_THAT(summary, ContainsSubstring("mk : 0 destroys"));
  REQUIRE_THAT(summary, ContainsSubstring("main : 1 destroy"));
}

TEST_CASE("SOP Semantics: D3-R12 operations that move a sequence are not "
          "reads",
          "[SOP Semantics][D3-R12][neg]") {
  SECTION("passed to a function") {
    rejected(program(SIZE, "s = [1, 2]; n = size(s); x = #s;"),
             USE_AFTER_MOVE);
  }
  SECTION("assigned") {
    rejected(program("s = [1, 2]; t = s; n = #s;"), USE_AFTER_MOVE);
  }
}

// ===========================================================================
// D3-R14  An iteration of either for may not change ownership state.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R14 a for body that only reads",
          "[SOP Semantics][D3-R14][pos]") {
  auto source =
      program("s = [1, 2, 3]; acc = 0; for (i : 0 .. 3) { acc = acc + s[i]; }");
  accepted(source);
  REQUIRE_THAT(view("--pownership", source),
               ContainsSubstring("main : 1 destroy"));
}

TEST_CASE("SOP Semantics: D3-R14 a for body that changes ownership is "
          "rejected",
          "[SOP Semantics][D3-R14][neg]") {
  SECTION("a move in a range body") {
    rejected(program("s = [1]; for (i : 0 .. 3) { t = s; }"), MOVE_IN_LOOP);
  }
  SECTION("an owner left at the end of a range iteration") {
    rejected(program("for (i : 0 .. 3) { t = [i]; }"), OWNED_AT_ITERATION);
  }
  SECTION("a move in a sequence-for body") {
    rejected(program("s = [1]; u = [2]; for (e : &s) { t = u; }"),
             MOVE_IN_LOOP);
  }
  SECTION("a generic formal passed on only inside a for") {
    rejected(program(PASS + "repeat(q) { var i, x; for (i : 1 .. 0) { x = pass(q); } "
                              "return 0; }\n",
                       "p = alloc 1; n = repeat(p);"),
               "generic formal 'q' of 'repeat'");
  }
}

// ===========================================================================
// D3-R21  Passing a sequence by value moves it to the callee.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R21 a sequence passed by value moves to the "
          "callee",
          "[SOP Semantics][D3-R21][pos]") {
  auto source = program(SIZE, "s = [1, 2, 3]; n = size(s);");
  accepted(source);
  auto summary = view("--pownership --constraint", source);
  REQUIRE_THAT(summary, ContainsSubstring(
                            "move s (ownership moved via function argument)"));
  REQUIRE_THAT(summary, ContainsSubstring("size : 1 destroy"));
  REQUIRE_THAT(summary, ContainsSubstring("main : 0 destroys"));
}

TEST_CASE("SOP Semantics: D3-R21 a sequence passed by borrow stays",
          "[SOP Semantics][D3-R21][pos]") {
  auto source = program(LEN2, "s = [1, 2, 3]; n = len2(&s);");
  accepted(source);
  auto summary = view("--pownership", source);
  REQUIRE_THAT(summary, ContainsSubstring("len2 : 0 destroys"));
  REQUIRE_THAT(summary, ContainsSubstring("main : 1 destroy"));
}

TEST_CASE("SOP Semantics: D3-R21 a sequence used after it was passed is "
          "rejected",
          "[SOP Semantics][D3-R21][neg]") {
  SECTION("used after it was passed") {
    rejected(program(SIZE, "s = [1, 2]; n = size(s); x = s[0];"),
             USE_AFTER_MOVE);
  }
  SECTION("passed twice") {
    rejected(program(SIZE, "s = [1, 2]; n = size(s); n = size(s);"),
             USE_AFTER_MOVE);
  }
}

// ===========================================================================
// D3-R22  A callee taking a sequence by value must be able to release it.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R22 a sequence of Copy elements to a generic "
          "callee",
          "[SOP Semantics][D3-R22][pos]") {
  accepted(program(SIZE, "s = [1, 2]; n = size(s);"));
}

TEST_CASE("SOP Semantics: D3-R22 a sequence of owners lent instead",
          "[SOP Semantics][D3-R22][pos]") {
  auto source = program(LEN2, "s = [alloc 1, alloc 2]; n = len2(&s);");
  accepted(source);
  REQUIRE_THAT(view("--pownership", source),
               ContainsSubstring("main : 1 destroy"));
}

TEST_CASE("SOP Semantics: D3-R22 a sequence of owners handed back",
          "[SOP Semantics][D3-R22][pos]") {
  auto source = program(PASS, "s = [alloc 1, alloc 2]; t = pass(s); n = #t;");
  accepted(source);
  auto summary = view("--pownership", source);
  REQUIRE_THAT(summary, ContainsSubstring("pass : 0 destroys"));
  REQUIRE_THAT(summary, ContainsSubstring("main : 1 destroy"));
}

TEST_CASE("SOP Semantics: D3-R22 a callee that knows its elements own",
          "[SOP Semantics][D3-R22][pos]") {
  auto source =
      program(READ_ELEM + FIRST_OF, "s = [alloc 1, alloc 2]; n = firstOf(s);");
  accepted(source);
  REQUIRE_THAT(view("--pownership", source),
               ContainsSubstring("firstOf : 1 destroy"));
}

TEST_CASE("SOP Semantics: D3-R22 a generic callee returns the literal it built",
          "[SOP Semantics][D3-R22][pos]") {
  accepted(program("wrap(q) { return [q]; }\n", "s = wrap(alloc 1); n = #s;"));
}

TEST_CASE("SOP Semantics: D3-R22 a generic callee returns a local holding its literal",
          "[SOP Semantics][D3-R22][pos]") {
  accepted(program("box(q) { var s; s = [q]; return s; }\n",
                   "p = alloc 1; s = box(p);"));
}

TEST_CASE("SOP Semantics: D3-R22 a sequence of owners passed to a generic "
          "callee is rejected",
          "[SOP Semantics][D3-R22][neg]") {
  SECTION("owned elements") {
    rejected(program(SIZE, "s = [alloc 1, alloc 2]; n = size(s);"),
             OWNED_BY_VALUE);
  }
  SECTION("nested sequences") {
    rejected(program(SIZE, "t = [[1, 2], [3]]; n = size(t);"),
             OWNED_BY_VALUE);
  }
  SECTION("a generic callee reuses what it placed in a literal") {
    rejected(program("box(q) { var s; s = [q]; return q; }\n",
                       "p = alloc 1; r = box(p);"),
               "uses it again after passing it on");
  }
}
