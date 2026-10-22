// Deliverable 3 borrow tests (REQUIREMENTS3.md): which borrows of sequences
// and their elements are legal, how long they last, and what a borrowed loop
// binder may be used for.
//
// For each requirement: its positive tests (the ✓ rows of its table), then one
// negative test whose SECTIONs are its ✗ rows, named exactly as the table
// lists them.

#include "SOP3Helper.h"

using namespace SOP3;

namespace {

// REQUIREMENTS3.md D3-R17: the loop borrow is on line 3, `&s` at column 11.
const std::string LOOP_BORROW_PROGRAM =
    "readElem(p) { return **p; }\n"
    "main() { var s, e, acc; s = [alloc 1, alloc 2]; acc = 0;\n"
    "  for (e : &s) { acc = acc + readElem(e); } return acc; }\n";

// REQUIREMENTS3.md D3-R20: an owned element reached through a borrow.
const std::string FIRST_OWN_PROGRAM =
    "readOne(q) { return **q; }\n"
    "firstOwn(p) { return readOne(&(*p)[0]); }\n"
    "main() { var s; s = [alloc 1, alloc 2]; return firstOwn(&s) - 1; }\n";

} // namespace

// ===========================================================================
// D3-R8  &s[i] borrows the whole sequence for its call.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R8 an element borrow ends with its call",
          "[SOP Semantics][D3-R8][pos]") {
  accepted(program(READ_ELEM,
                   "s = [alloc 1, alloc 2]; x = readElem(&s[0]); t = s;"));
}

TEST_CASE("SOP Semantics: D3-R8 a sequence moved while an element is "
          "borrowed is rejected",
          "[SOP Semantics][D3-R8][neg]") {
  SECTION("moved in a later argument") {
    rejected(program(TAKE, "s = [1, 2]; t = take(s, &s[0]);"),
             CALL_HELD_BORROW);
  }
  SECTION("moved in an earlier argument") {
    rejected(program(TAKE_LAST, "s = [1, 2]; t = takeLast(&s[0], s);"),
             CALL_HELD_BORROW);
  }
}

// ===========================================================================
// D3-R17  &s as a for iterable is approved, recorded, and lasts the loop.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R17 a loop borrow is approved and recorded",
          "[SOP Semantics][D3-R17][pos]") {
  accepted(LOOP_BORROW_PROGRAM);
  REQUIRE_THAT(
      view("--pborrow --constraint", LOOP_BORROW_PROGRAM),
      ContainsSubstring(
          "[loop-borrow] 3:11 &s -> approved; for iterable at 3:2"));
}

TEST_CASE("SOP Semantics: D3-R17 the sequence survives the loop",
          "[SOP Semantics][D3-R17][pos]") {
  auto source = program(
      "s = [1, 2, 3]; acc = 0; for (e : &s) { acc = acc + e; } n = #s;");
  accepted(source);
  REQUIRE_THAT(view("--pownership", source),
               ContainsSubstring("main : 1 destroy"));
}

TEST_CASE("SOP Semantics: D3-R17 a sequence moved while its loop borrows it "
          "is rejected",
          "[SOP Semantics][D3-R17][neg]") {
  SECTION("moved by assignment in the body") {
    rejected(program("s = [1, 2]; for (e : &s) { t = s; }"),
             LOOP_HELD_BORROW);
  }
  SECTION("moved by a call in the body") {
    rejected(program(SIZE, "s = [1, 2]; for (e : &s) { n = size(s); }"),
             LOOP_HELD_BORROW);
  }
}

// ===========================================================================
// D3-R18  A borrowed binder may be passed on, never stored.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R18 a borrowed binder passed on",
          "[SOP Semantics][D3-R18][pos]") {
  accepted(program(READ_ELEM, "s = [alloc 1, alloc 2]; acc = 0; "
                              "for (e : &s) { acc = acc + readElem(e); }"));
}

TEST_CASE("SOP Semantics: D3-R18 a Copy binder may be kept",
          "[SOP Semantics][D3-R18][pos]") {
  accepted(program("s = [1, 2]; for (e : &s) { keep = e; }"));
}

TEST_CASE("SOP Semantics: D3-R18 a lambda parameter named like an ended binder",
          "[SOP Semantics][D3-R18][pos]") {
  accepted(program("s = [alloc 1]; for (e : &s) { n = 0; } "
                   "g = (e) => e + 1; n = g(1);"));
}

TEST_CASE("SOP Semantics: D3-R18 an outer binder on a path the inner loop skipped",
          "[SOP Semantics][D3-R18][pos]") {
  accepted(program(READ_ELEM, "s = [alloc 1]; t = [alloc 2]; n = 0; "
                              "for (e : &s) { if (n > 0) { for (e : &t) { "
                              "n = n + readElem(e); } } else { "
                              "n = n + readElem(e); } }"));
}

TEST_CASE("SOP Semantics: D3-R18 a borrowed binder that is kept is rejected",
          "[SOP Semantics][D3-R18][neg]") {
  SECTION("stored in a variable") {
    rejected(program("s = [alloc 1]; for (e : &s) { keep = e; }"),
             STORED_BINDER);
  }
  SECTION("placed in a literal") {
    rejected(program("s = [alloc 1]; for (e : &s) { t = [e]; }"),
             STORED_BINDER);
  }
  SECTION("stored through a call") {
    rejected(program(PASS, "s = [alloc 1]; for (e : &s) { t = pass(e); }"),
               "escapes into assignment");
  }
  SECTION("used after its loop") {
    rejected(program(READ_ELEM, "s = [alloc 1]; acc = 0; "
                                  "for (e : &s) { acc = acc + readElem(e); } "
                                  "n = readElem(e);"),
               "may not be used after its loop");
  }
  SECTION("a borrow placed in a literal") {
    rejected(program(PASS, "p = alloc 1; s = [pass(&p)];"),
               "escapes into sequence element");
  }
}

// ===========================================================================
// D3-R19  #*p and (*p)[i] read through a borrow; p is not a sequence.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R19 length and index through a borrow",
          "[SOP Semantics][D3-R19][pos]") {
  auto source = program(LEN2 + FIRST, "s = [5, 6, 7]; n = len2(&s) + first(&s);");
  accepted(source);
  auto types = view("--ptype", source);
  REQUIRE_THAT(types, ContainsSubstring("len2 : (borrow&Seq(α"));
  REQUIRE_THAT(types, ContainsSubstring(")) -> int"));
}

TEST_CASE("SOP Semantics: D3-R19 a borrow used as a sequence is rejected",
          "[SOP Semantics][D3-R19][neg]") {
  SECTION("the length of the borrow itself") {
    rejected(program("bad(p) { return #p; }\n", "s = [1]; n = bad(&s);"),
             TYPE_MISMATCH);
  }
  SECTION("an index of the borrow itself") {
    rejected(program("bad(p) { return p[0]; }\n", "s = [1]; n = bad(&s);"),
             TYPE_MISMATCH);
  }
}

// ===========================================================================
// D3-R20  An owned element behind a borrow is reborrowed, never taken.
// ===========================================================================

TEST_CASE("SOP Semantics: D3-R20 an owned element reborrowed through a "
          "borrow",
          "[SOP Semantics][D3-R20][pos]") {
  accepted(FIRST_OWN_PROGRAM);
}

TEST_CASE("SOP Semantics: D3-R20 an owned element taken through a borrow is "
          "rejected",
          "[SOP Semantics][D3-R20][neg]") {
  SECTION("returned through a borrow") {
    rejected(program(FIRST, "s = [alloc 1, alloc 2]; n = first(&s);"),
             OUT_OF_THE_BORROW);
  }
  SECTION("assigned through a borrow") {
    rejected(program("peek(p) { var x; x = (*p)[0]; return 0; }\n",
                     "s = [alloc 1]; n = peek(&s);"),
             OUT_OF_THE_BORROW);
  }
}
