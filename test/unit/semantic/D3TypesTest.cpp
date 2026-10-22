// Deliverable 3 type tests (REQUIREMENTS3.md): what each SOP construct infers
// and what it requires of its operands.
//
// For each requirement: its positive tests (the ✓ rows of its table), then one
// negative test whose SECTIONs are its ✗ rows, named exactly as the table
// lists them.

#include "SOP3Helper.h"

using namespace SOP3;

// ===========================================================================
// D3-R1  A literal has type Seq(T); its elements share one type.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R1 literal has type Seq of its element type",
          "[SOP Semantics][D3-R1][pos]") {
  auto ints = program("s = [1, 2, 3];");
  accepted(ints);
  REQUIRE_THAT(view("--ptype", ints), ContainsSubstring("s : Seq(int)"));

  auto nested = program("t = [[1, 2], [3]];");
  accepted(nested);
  REQUIRE_THAT(view("--ptype", nested),
               ContainsSubstring("t : Seq(Seq(int))"));

  auto owners = program("s = [alloc 1, alloc 2];");
  accepted(owners);
  REQUIRE_THAT(view("--ptype", owners),
               ContainsSubstring("s : Seq(own&int)"));
}

TEST_CASE("SOP Semantics: D3-R1 literal elements of different types are "
          "rejected",
          "[SOP Semantics][D3-R1][neg]") {
  SECTION("an int and a function") {
    rejected(program(ADDONE, "s = [1, addone];"), TYPE_MISMATCH);
  }
  SECTION("a sequence and an int") {
    rejected(program("s = [[1], 2];"), TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R2  An empty literal's element type must be decided.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R2 empty literal typed by its context",
          "[SOP Semantics][D3-R2][pos]") {
  auto source = program("t = [[], [1]];");
  accepted(source);
  REQUIRE_THAT(view("--ptype", source),
               ContainsSubstring("t : Seq(Seq(int))"));
}

TEST_CASE("SOP Semantics: D3-R2 empty literal in a generic function",
          "[SOP Semantics][D3-R2][pos]") {
  auto source =
      program("mk0() { return []; }\n", "s = mk0(); x = s[0] + 1;");
  accepted(source);
  auto types = view("--ptype", source);
  REQUIRE_THAT(types, ContainsSubstring("mk0 : () -> Seq(α"));
  REQUIRE_THAT(types, ContainsSubstring("s : Seq(int)"));
}

TEST_CASE("SOP Semantics: D3-R2 an undetermined empty literal is rejected",
          "[SOP Semantics][D3-R2][neg]") {
  SECTION("an empty literal nothing uses") {
    rejected(program("s = [];"), UNDETERMINED);
  }
  SECTION("the length of an empty literal") {
    rejected(program("n = #[];"), UNDETERMINED);
  }
}

// ===========================================================================
// D3-R6  s[i] requires Seq(T) and int, and has type T.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R6 indexing yields the element type",
          "[SOP Semantics][D3-R6][pos]") {
  auto source = program("s = [1, 2, 3]; x = s[0];");
  accepted(source);
  REQUIRE_THAT(view("--ptype", source), ContainsSubstring("x : int"));
}

TEST_CASE("SOP Semantics: D3-R6 a generic index",
          "[SOP Semantics][D3-R6][pos]") {
  auto source = program(GET, "x = get([1], 0);");
  accepted(source);
  auto types = view("--ptype", source);
  REQUIRE_THAT(types, ContainsSubstring("get : (Seq(α"));
  REQUIRE_THAT(types, ContainsSubstring("),int) -> α"));
}

TEST_CASE("SOP Semantics: D3-R6 an index of the wrong shape is rejected",
          "[SOP Semantics][D3-R6][neg]") {
  SECTION("a sequence as the index") {
    rejected(program("s = [1]; x = s[s];"), TYPE_MISMATCH);
  }
  SECTION("an int as the base") {
    rejected(program("n = 5; x = n[0];"), TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R9  A slice has the type of its sequence; bounds are ints.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R9 a slice has the type of its sequence",
          "[SOP Semantics][D3-R9][pos]") {
  auto bounded = program("s = [1, 2, 3]; u = s[0:2];");
  accepted(bounded);
  REQUIRE_THAT(view("--ptype", bounded), ContainsSubstring("u : Seq(int)"));

  auto whole = program("s = [1, 2, 3]; u = s[:];");
  accepted(whole);
  REQUIRE_THAT(view("--ptype", whole), ContainsSubstring("u : Seq(int)"));
}

TEST_CASE("SOP Semantics: D3-R9 a slice of the wrong shape is rejected",
          "[SOP Semantics][D3-R9][neg]") {
  SECTION("a sequence as a bound") {
    rejected(program("s = [1]; u = s[s:1];"), TYPE_MISMATCH);
  }
  SECTION("an int as the base") {
    rejected(program("n = 5; u = n[0:1];"), TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R11  #e requires a sequence of any element type and is an int.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R11 length is an int",
          "[SOP Semantics][D3-R11][pos]") {
  auto source = program("s = [1, 2]; n = #s;");
  accepted(source);
  REQUIRE_THAT(view("--ptype", source), ContainsSubstring("n : int"));
}

TEST_CASE("SOP Semantics: D3-R11 a generic length",
          "[SOP Semantics][D3-R11][pos]") {
  auto source = program(LEN, "n = len([1]);");
  accepted(source);
  auto types = view("--ptype", source);
  REQUIRE_THAT(types, ContainsSubstring("len : (Seq(α"));
  REQUIRE_THAT(types, ContainsSubstring(")) -> int"));
}

TEST_CASE("SOP Semantics: D3-R11 a length of a non-sequence is rejected",
          "[SOP Semantics][D3-R11][neg]") {
  SECTION("an int") { rejected(program("n = #5;"), TYPE_MISMATCH); }
  SECTION("a function") {
    rejected(program(ADDONE, "n = #addone;"), TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R13  A range's binder, bounds, and step are ints.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R13 range parts are ints",
          "[SOP Semantics][D3-R13][pos]") {
  auto plain = program("acc = 0; for (i : 0 .. 3) { acc = acc + i; }");
  accepted(plain);
  REQUIRE_THAT(view("--ptype", plain), ContainsSubstring("i : int"));

  auto stepped = program("acc = 0; for (i : 0 .. 9 by 2) { acc = acc + i; }");
  accepted(stepped);
  REQUIRE_THAT(view("--ptype", stepped), ContainsSubstring("i : int"));
}

TEST_CASE("SOP Semantics: D3-R13 a range with a non-int part is rejected",
          "[SOP Semantics][D3-R13][neg]") {
  SECTION("a sequence bound") {
    rejected(program("s = [1]; for (i : 0 .. s) { acc = i; }"),
             TYPE_MISMATCH);
  }
  SECTION("a sequence step") {
    rejected(program("s = [1]; for (i : 0 .. 3 by s) { acc = i; }"),
             TYPE_MISMATCH);
  }
  SECTION("a sequence binder") {
    rejected(program("s = [1]; for (s : 0 .. 3) { acc = 1; }"),
             TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R15  The iterated expression is a borrowed sequence.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R15 iterating a borrowed sequence",
          "[SOP Semantics][D3-R15][pos]") {
  auto source =
      program("s = [1, 2, 3]; acc = 0; for (e : &s) { acc = acc + e; }");
  accepted(source);
  REQUIRE_THAT(view("--ptype", source), ContainsSubstring("e : int"));
}

TEST_CASE("SOP Semantics: D3-R15 iterating a borrowed formal",
          "[SOP Semantics][D3-R15][pos]") {
  auto source = program(TOTAL, "s = [1, 2, 3]; n = total(&s);");
  accepted(source);
  REQUIRE_THAT(view("--ptype", source),
               ContainsSubstring("total : (borrow&Seq(int)) -> int"));
}

TEST_CASE("SOP Semantics: D3-R15 iterating anything but a borrowed sequence "
          "is rejected",
          "[SOP Semantics][D3-R15][neg]") {
  SECTION("an owned sequence") {
    rejected(program("s = [1, 2]; for (e : s) { acc = e; }"), TYPE_MISMATCH);
  }
  SECTION("a borrowed int") {
    rejected(program("n = 1; for (e : &n) { acc = e; }"), TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R16  The binder is the element (Copy) or a borrow of it (Own).
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R16 binder over Copy elements is the element",
          "[SOP Semantics][D3-R16][pos]") {
  auto source = program("s = [1, 2]; acc = 0; for (e : &s) { acc = acc + e; }");
  accepted(source);
  REQUIRE_THAT(view("--ptype", source), ContainsSubstring("e : int"));
}

TEST_CASE("SOP Semantics: D3-R16 binder over owned elements is a borrow",
          "[SOP Semantics][D3-R16][pos]") {
  auto source = program(READ_ELEM, "s = [alloc 1, alloc 2]; acc = 0; "
                                   "for (e : &s) { acc = acc + readElem(e); }");
  accepted(source);
  REQUIRE_THAT(view("--ptype", source),
               ContainsSubstring("e : borrow&own&int"));
}

TEST_CASE("SOP Semantics: D3-R16 a generic binder kept at a Copy instance",
          "[SOP Semantics][D3-R16][pos]") {
  accepted(program("pick(p) { var e, t; for (e : p) { t = e; } return t; }\n",
                   "s = [1, 2]; x = pick(&s);"));
}

TEST_CASE("SOP Semantics: D3-R16 a binder used as the wrong kind is rejected",
          "[SOP Semantics][D3-R16][neg]") {
  SECTION("an owned-element binder used as an int") {
    rejected(program("s = [alloc 1]; for (e : &s) { acc = acc + e; }"),
             TYPE_MISMATCH);
  }
  SECTION("a Copy-element binder used as a borrow") {
    rejected(program(READ_ELEM,
                     "s = [1]; for (e : &s) { acc = acc + readElem(e); }"),
             TYPE_MISMATCH);
  }
  SECTION("a generic binder kept at an owned instance") {
    rejected(program("pick(p) { var e, t; for (e : p) { t = e; } return t; }\n",
                       "s = [alloc 1]; r = pick(&s);"),
               OUT_OF_THE_BORROW);
  }
  SECTION("a Copy-element binder dereferenced") {
    rejected(program("s = [1]; n = 0; for (e : &s) { n = n + *e; }"), TYPE_MISMATCH);
  }
}
