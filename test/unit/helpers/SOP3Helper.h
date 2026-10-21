#pragma once

#include "FrontEnd.h"
#include "SemanticAnalysis.h"
#include "SemanticError.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

/*
 * Helpers for the Deliverable 3 (SOP semantics) tests: semantic/D3TypesTest,
 * D3OwnershipTest, D3BorrowTest, D3LambdaTest, and D3AcrossTest. The prelude
 * functions and main's locals follow REQUIREMENTS3.md (Conventions).
 */
namespace SOP3 {

using Catch::Matchers::ContainsSubstring;

// ---- The prelude (REQUIREMENTS3.md, Conventions) ---------------------------

inline const std::string ADDONE = "addone(x) { return x + 1; }\n";
inline const std::string SIZE = "size(q) { return #q; }\n";
inline const std::string PASS = "pass(q) { return q; }\n";
inline const std::string TAKE = "take(x, q) { return x; }\n";
inline const std::string TAKE_LAST = "takeLast(q, x) { return x; }\n";
inline const std::string READ_ELEM = "readElem(p) { return **p; }\n";
inline const std::string MK = "mk() { return [4, 5, 6]; }\n";
inline const std::string GET = "get(s, i) { return s[i]; }\n";
inline const std::string LEN = "len(s) { return #s; }\n";
inline const std::string LEN2 = "len2(p) { return #*p; }\n";
inline const std::string FIRST = "first(p) { return (*p)[0]; }\n";
inline const std::string FIRST_OF = "firstOf(q) { return readElem(&q[0]); }\n";
inline const std::string TOTAL =
    "total(q) { var e, acc; acc = 0; for (e : q) { acc = acc + e; } "
    "return acc; }\n";
inline const std::string APPLY = "apply(f, v) { return f(v); }\n";
inline const std::string APPLY2 = "apply2(f, q) { return f(q); }\n";

//! Every name an example in REQUIREMENTS3.md assigns in main.
inline const std::string MAIN_LOCALS =
    "var s, t, u, x, n, m, e, i, acc, keep, g, h, f, a, b, r, p;";

//! `functions` followed by a main that declares MAIN_LOCALS, runs `body`
//! (starting on line 3 of main), and returns 0.
inline std::string program(const std::string &functions,
                           const std::string &body) {
  return functions + "main() {\n  " + MAIN_LOCALS + "\n  " + body +
         "\n  return 0;\n}\n";
}

//! A program with no prelude functions.
inline std::string program(const std::string &body) {
  return program("", body);
}

// ---- Accept / reject: the full semantic pipeline (topc --pownership) -------

inline std::shared_ptr<SemanticAnalysis> analyze(const std::string &source) {
  std::stringstream stream(source);
  auto ast = FrontEnd::parse(stream);
  return SemanticAnalysis::analyze(ast.get());
}

//! The semantics accepts `source`.
inline void accepted(const std::string &source) {
  CAPTURE(source);
  REQUIRE_NOTHROW(analyze(source));
}

//! The semantics rejects `source` with a message containing `part`.
inline void rejected(const std::string &source, const std::string &part) {
  CAPTURE(source);
  REQUIRE_THROWS_WITH(analyze(source), ContainsSubstring(part));
}

//! As rejected(), with a second substring the same message must contain.
inline void rejected(const std::string &source, const std::string &part,
                     const std::string &also) {
  CAPTURE(source);
  try {
    analyze(source);
    FAIL("accepted; expected a message containing '" + part + "'");
  } catch (const std::exception &e) {
    std::string message = e.what();
    CAPTURE(message);
    REQUIRE_THAT(message, ContainsSubstring(part) && ContainsSubstring(also));
  }
}

// ---- Result views: the topc binary (TOPC_BINARY is set by CMake) -----------

struct Run {
  int exitCode;
  std::string output; // stdout and stderr together
};

//! Run `topc <flags>` on `source`.
inline Run topc(const std::string &flags, const std::string &source) {
  static int count = 0;
  auto path = std::filesystem::temp_directory_path() /
              ("sop3-" + std::to_string(getpid()) + "-" +
               std::to_string(count++) + ".top");
  std::ofstream(path) << source;
  std::string command = "'" + std::string(TOPC_BINARY) + "' " + flags + " '" +
                        path.string() + "' 2>&1";
  FILE *pipe = popen(command.c_str(), "r");
  REQUIRE(pipe != nullptr);
  std::string output;
  char buffer[512];
  while (fgets(buffer, sizeof buffer, pipe) != nullptr)
    output += buffer;
  int status = pclose(pipe);
  std::filesystem::remove(path);
  return {WIFEXITED(status) ? WEXITSTATUS(status) : -1, output};
}

//! The output of `topc <flags>` on `source`, which must succeed.
inline std::string view(const std::string &flags, const std::string &source) {
  auto run = topc(flags, source);
  CAPTURE(source, run.output);
  REQUIRE(run.exitCode == 0);
  return run.output;
}

// ---- Diagnostics (REQUIREMENTS3.md, Conventions) ---------------------------

inline const std::string TYPE_MISMATCH = "Cannot unify";
inline const std::string UNDETERMINED = "nothing determines the element type";
inline const std::string USE_AFTER_MOVE = "used after move";
inline const std::string ASSIGN_OVER_LIVE = "assigned while still owned";
inline const std::string JOIN_DISAGREEMENT =
    "ownership state disagreement at control-flow join";
inline const std::string MOVE_IN_LOOP = "move inside for-loop body";
inline const std::string OWNED_AT_ITERATION =
    "still owned at the end of a for-loop iteration";
inline const std::string CALL_HELD_BORROW = "is moved while the call";
inline const std::string LOOP_HELD_BORROW = "is moved while the loop borrows it";
inline const std::string OWNED_ELEMENT =
    "an owned element may not be taken by value";
inline const std::string OUT_OF_THE_BORROW =
    "moves an owned value out of the borrow";
inline const std::string STORED_BINDER = "a borrowed binder may not be stored";
inline const std::string COPYING_SLICE =
    "a copying slice would duplicate owned elements";
inline const std::string OWNED_BY_VALUE =
    "owned sequence passed by value to formal 'q' of 'size'";
inline const std::string OWNED_CAPTURE = "may capture only Copy values";

inline std::string captures(const std::string &name) {
  return "captures '" + name + "'";
}

inline std::string undeclared(const std::string &name) {
  return name + " undeclared in function main";
}

} // namespace SOP3
