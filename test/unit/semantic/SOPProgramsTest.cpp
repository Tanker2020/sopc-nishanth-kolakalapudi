// Deliverable 2 whole-program tests (REQUIREMENTS2.md): topc --psym, the
// programs/ directory, and no regression for TOP programs.
//
// For each requirement: its positive tests (the ✓ rows of its table in
// REQUIREMENTS2.md), then one negative test whose SECTIONs are its ✗ rows,
// named exactly as the table lists them. TOPC_BINARY is set by CMake.

#include "SOPHelper.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sys/wait.h>
#include <unistd.h>

using namespace SOPTest;

namespace {

const char *PROGRAMS[] = {"seq-index.top",      "seq-slice.top",
                          "range-loop.top",     "borrow-seq.top",
                          "lambda-value.top",   "seq-and-lambda.top",
                          "semantic-later.top"};

bool passesWeeding(const char *name) {
  return std::string(name) != "borrow-seq.top";
}

std::filesystem::path programsDir() {
  return std::filesystem::path(__FILE__).parent_path().parent_path()
             .parent_path().parent_path() / "programs";
}

std::string slurp(const std::filesystem::path &path) {
  std::ifstream in(path);
  REQUIRE(in.good());
  std::stringstream buffer;
  buffer << in.rdbuf();
  return buffer.str();
}

struct Run {
  int exitCode;
  std::string output; // stdout and stderr together
};

Run topcPsym(const std::filesystem::path &source) {
  std::string command = "'" + std::string(TOPC_BINARY) + "' --psym '" +
                        source.string() + "' 2>&1";
  FILE *pipe = popen(command.c_str(), "r");
  REQUIRE(pipe != nullptr);
  std::string output;
  char buffer[512];
  while (fgets(buffer, sizeof buffer, pipe) != nullptr)
    output += buffer;
  int status = pclose(pipe);
  return {WIFEXITED(status) ? WEXITSTATUS(status) : -1, output};
}

// topc --psym on `source` rejects it with `message` and prints no table.
void psymRejects(const std::string &source, const std::string &message) {
  static int count = 0;
  auto path = std::filesystem::temp_directory_path() /
              ("sop-psym-" + std::to_string(getpid()) + "-" +
               std::to_string(count++) + ".top");
  std::ofstream(path) << source;
  auto run = topcPsym(path);
  std::filesystem::remove(path);
  CAPTURE(run.output);
  REQUIRE(run.exitCode != 0);
  REQUIRE_THAT(run.output, ContainsSubstring(message));
  REQUIRE_THAT(run.output, !ContainsSubstring("Functions :"));
}

// semantic-later.top with `statement` added before its return.
std::string semanticLaterPlus(const std::string &statement) {
  auto source = slurp(programsDir() / "semantic-later.top");
  const auto returnAt = source.rfind("  return");
  REQUIRE(returnAt != std::string::npos);
  source.insert(returnAt, "  " + statement + "\n");
  return source;
}

void rejectedWith(const std::string &program, const std::string &message) {
  REQUIRE_THROWS_WITH(SOPFrontEnd::check(program), ContainsSubstring(message));
}

} // namespace

// ===========================================================================
// D2-R48  topc --psym completes on SOP programs and still runs weeding on
//         them.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R48 psym completes on SOP programs",
          "[SOP Front End][D2-R48][pos]") {
  for (const char *name : PROGRAMS) {
    if (!passesWeeding(name))
      continue;
    CAPTURE(name);
    auto run = topcPsym(programsDir() / name);
    CAPTURE(run.output);
    REQUIRE(run.exitCode == 0);
    REQUIRE_THAT(run.output, ContainsSubstring("Functions : {"));
  }
}

TEST_CASE("SOP Front End: D2-R48 psym still reports front-end errors",
          "[SOP Front End][D2-R48][neg]") {
  SECTION("an assignment to an element") {
    psymRejects("main() {\n  var s, x;\n  s = [1, 2, 3];\n  s[0] = x;\n"
                "  return 0;\n}\n",
                "Assignment error on line 4: s[0] not an l-value");
  }
  SECTION("an undeclared binder") {
    psymRejects("main() {\n  var s, x;\n  for (e : s) { x = e; }\n"
                "  return 0;\n}\n",
                "Symbol error line 3 in column 7: e undeclared in function "
                "main");
  }
  SECTION("a duplicate lambda parameter") {
    psymRejects("main() { var f; f = (a, a) => a; return 0; }\n",
                "Symbol error line 1 in column 24: a duplicated in lambda "
                "parameter list");
  }
  SECTION("a borrow in a range header") {
    psymRejects("main() {\n  var s, x, i;\n  for (i : &s .. 3) { x = i; }\n"
                "  return 0;\n}\n",
                "Borrow error on line 3: borrow expression must be an "
                "immediate function argument");
  }
  SECTION("a borrow in a sequence header") {
    psymRejects("main() {\n  var s, x, e;\n  for (e : &s) { x = e; }\n"
                "  return 0;\n}\n",
                "Borrow error on line 3: borrow expression must be an "
                "immediate function argument");
  }
}

// ===========================================================================
// D2-R49  No regression: TOP programs print and are rejected exactly as
//         before.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R49 TOP program prints as before",
          "[SOP Front End][D2-R49][pos]") {
  // Expected text recorded with topc --psource at commit abc76c9, before any
  // Deliverable 2 change.
  auto ast = SOPFrontEnd::build(R"(type Opt = None | Some(v);
f(a, b) { return a + b; }
main() {
  var x, p, o, y;
  x = input;
  p = alloc x;
  *p = x * 2;
  while (x > 0) x = x - 1;
  if (x == 0) { output x; } else { output *p; }
  o = Some(x);
  case o of { None -> y = 0; Some(v) -> y = v; }
  return f(x, y);
}
)");
  REQUIRE(SOPFrontEnd::print(ast.get()) == R"(type Opt = None | Some(v);
f(a, b)
{
  return (a + b);
}

main()
{
  var x, p, o, y;
  x = input;
  p = alloc x;
  *p = (x * 2);
  while ((x > 0))
    x = (x - 1);
  if ((x == 0))
    {
      output x;
    }
  else
    {
      output *p;
    }
  o = Some(x);
  case o of {
    None -> y = 0;
    Some(v) -> y = v;
  }
  return f(x, y);
}
)");
}

TEST_CASE("SOP Front End: D2-R49 TOP rejections are unchanged",
          "[SOP Front End][D2-R49][neg]") {
  SECTION("a number assigned to") {
    rejected("5 = x;", "Assignment error on line 5: 5 not an l-value");
  }
  SECTION("a sum assigned to") {
    rejected("x + 1 = x;", "Assignment error on line 5: (x+1) not an l-value");
  }
  SECTION("a number borrowed") {
    rejected("r = read(&5);", "Address of error on line 5: 5 not an l-value");
  }
  SECTION("a borrow stored in a variable") {
    rejected("x = &s;", BORROW_POSITION);
  }
  SECTION("an undeclared variable") {
    rejected("x = y;",
             "Symbol error line 5 in column 6: y undeclared in function main");
  }
  SECTION("a redeclared local") {
    rejectedWith(weedingProgram("x = 1;", ", x"),
                 "x redeclared in function main");
  }
}

// ===========================================================================
// D2-R50  Every program builds and prints; borrow-seq is rejected by weeding.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R50 every program builds and prints",
          "[SOP Front End][D2-R50][pos]") {
  for (const char *name : PROGRAMS) {
    CAPTURE(name);
    auto ast = SOPFrontEnd::build(slurp(programsDir() / name));
    auto first = SOPFrontEnd::print(ast.get());
    REQUIRE(reprinted(first) == first);
    if (passesWeeding(name)) {
      REQUIRE_NOTHROW(SOPFrontEnd::check(slurp(programsDir() / name)));
      REQUIRE(topcPsym(programsDir() / name).exitCode == 0);
    } else {
      rejectedWith(slurp(programsDir() / name),
                   "borrow expression must be an immediate function argument");
    }
  }
}

TEST_CASE("SOP Front End: D2-R50 Deliverable 1 programs without a binder "
          "declaration are rejected",
          "[SOP Front End][D2-R50][neg]") {
  // These are the Deliverable 1 versions of the files, before D2-R24 and D2-R30.
  SECTION("borrow-seq.top without var e") {
    rejectedWith(R"(// Borrowed-sequence iteration (Deliverable 1).
main() {
  var s, x;
  s = [1, 2, 3];
  for (e : &s) { x = e; }
  return x;
}
)",
                 "Symbol error line 5 in column 7: e undeclared in function "
                 "main");
  }
  SECTION("range-loop.top without var i") {
    rejectedWith(R"(// Numeric-range for, with and without by (Deliverable 1).
main() {
  var x;
  x = 0;
  for (i : 1 .. 5) { x = x + i; }
  for (i : 1 .. 5 by 2) { x = x + i; }
  return x;
}
)",
                 "Symbol error line 5 in column 7: i undeclared in function "
                 "main");
  }
  SECTION("semantic-later.top without var e") {
    rejectedWith(R"(// Parses, but is intended to fail later semantic analysis (Deliverable 1).
// #1 takes the length of an integer; for (e : 1) iterates a non-sequence.
main() {
  var x;
  x = #1;
  for (e : 1) { x = e; }
  return x;
}
)",
                 "Symbol error line 6 in column 7: e undeclared in function "
                 "main");
  }
}

// ===========================================================================
// D2-R51  Non-goal: a program whose only errors are later-phase errors
//         passes.
// ===========================================================================

TEST_CASE("SOP Front End: D2-R51 program with only later-phase errors passes "
          "front end",
          "[SOP Front End][D2-R51][pos]") {
  REQUIRE_NOTHROW(
      SOPFrontEnd::check(slurp(programsDir() / "semantic-later.top")));
}

TEST_CASE("SOP Front End: D2-R51 same program with a front-end error is "
          "rejected",
          "[SOP Front End][D2-R51][neg]") {
  SECTION("plus an assignment to a length") {
    rejectedWith(semanticLaterPlus("#1 = x;"), "#1 not an l-value");
  }
  SECTION("plus an undeclared name") {
    rejectedWith(semanticLaterPlus("x = z;"), "z undeclared in function main");
  }
  SECTION("plus a borrowed length") {
    rejectedWith(semanticLaterPlus("x = &#x;"), "#x not an l-value");
  }
}
