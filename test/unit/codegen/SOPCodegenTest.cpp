// Deliverable 4: IR unit tests for SOP code generation (sequences, loops,
// lambdas, release). Each test compiles a small program, prints the module
// and checks that the IR has the shape the design calls for.
#include "AST.h"
#include "ASTHelper.h"
#include "ASTNodeHelpers.h"
#include "CodeGenContext.h"
#include "CodeGenerator.h"
#include "CodeGenVisitor.h"
#include "ParserHelper.h"
#include "SemanticAnalysis.h"

#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/raw_ostream.h>

#include <catch2/catch_test_macros.hpp>
#include <sstream>
#include <string>

namespace {

std::shared_ptr<llvm::Module> compileModule(const std::string &src) {
  std::stringstream ss(src);
  auto ast = ASTHelper::build_ast(ss);
  auto analysis = SemanticAnalysis::analyze(ast.get());
  return CodeGenerator::generate(ast.get(), analysis.get(), "test");
}

std::string printModule(const llvm::Module &mod) {
  std::string out;
  llvm::raw_string_ostream os(out);
  mod.print(os, nullptr);
  return os.str();
}

// The text of @_top_main only (from its "define" line to the closing brace).
std::string mainBody(const std::string &ir) {
  auto start = ir.find("define i64 @_top_main(");
  REQUIRE(start != std::string::npos);
  auto end = ir.find("\n}", start);
  REQUIRE(end != std::string::npos);
  return ir.substr(start, end - start);
}

bool has(const std::string &text, const std::string &needle) {
  return text.find(needle) != std::string::npos;
}

std::size_t countOf(const std::string &text, const std::string &needle) {
  std::size_t n = 0, pos = 0;
  while ((pos = text.find(needle, pos)) != std::string::npos) {
    ++n;
    pos += needle.size();
  }
  return n;
}

// Compile, check the module is well formed, return the printed IR.
std::string compileChecked(const std::string &src) {
  auto mod = compileModule(src);
  REQUIRE(mod != nullptr);
  REQUIRE_FALSE(llvm::verifyModule(*mod, &llvm::errs()));
  return printModule(*mod);
}

} // namespace

// ---------------------------------------------------------------------------
// Sequences
// ---------------------------------------------------------------------------

TEST_CASE("D4-R1 a sequence literal allocates length+1 words and stores the "
          "length first",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked("main() { var s; s = [10, 20, 30]; return #s; }");
  // 3 elements + 1 length word, 8 bytes each.
  REQUIRE(has(ir, "call ptr @calloc(i64 4, i64 8)"));
  // word 0 (the block address itself) receives the length 3.
  REQUIRE(has(ir, "store i64 3, ptr %seq.alloc"));
  // The elements follow at words 1..3.
  REQUIRE(has(ir, "store i64 10, ptr %seq.elem.addr"));
  REQUIRE(has(ir, "store i64 30, ptr %seq.elem.addr2"));
}

TEST_CASE("D4-R1 the empty sequence has length 0 and one word",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked("mk() { return []; } main() { return #mk(); }");
  REQUIRE(has(ir, "call ptr @calloc(i64 1, i64 8)"));
  REQUIRE(has(ir, "store i64 0, ptr %seq.alloc"));
}

TEST_CASE("D4-R3 the length is a load from the start of the sequence block",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked("main() { var s; s = [10, 20, 30]; return #s; }");
  REQUIRE(has(ir, "%seq.len = load i64, ptr %seq.ptr"));
  // Reading a length never checks anything.
  REQUIRE_FALSE(has(ir, "_top_error"));
}

TEST_CASE("D4-R6 indexing is guarded by one unsigned bounds check that fails "
          "with error -1",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked("main(i) { var s; s = [1,2]; return s[i]; }");
  REQUIRE(has(ir, "icmp ult"));
  REQUIRE(has(ir, "index.fail"));
  REQUIRE(has(ir, "index.ok"));
  REQUIRE(has(ir, "call i64 @_top_error(i64 -1)"));
  REQUIRE(has(ir, "unreachable"));
  // The check is the only compare: one unsigned compare covers i < 0 too.
  REQUIRE(countOf(ir, "icmp ult") == 1);
  REQUIRE_FALSE(has(ir, "icmp slt"));
}

TEST_CASE("D4-R10 a slice checks 0 <= lo <= hi <= #e and copies with memcpy",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked(
      "main(a, b) { var s, u; s = [1,2,3]; u = s[a:b]; return #u; }");
  REQUIRE(has(ir, "slice.fail"));
  REQUIRE(has(ir, "slice.ok"));
  REQUIRE(countOf(ir, "icmp ule") == 2);
  REQUIRE(has(ir, "call i64 @_top_error(i64 -1)"));
  REQUIRE(has(ir, "@llvm.memcpy"));
  // The slice is a new block of (hi - lo) + 1 words.
  REQUIRE(has(ir, "%slice.len = sub i64"));
  REQUIRE(has(ir, "call ptr @calloc"));
}

// ---------------------------------------------------------------------------
// Loops
// ---------------------------------------------------------------------------

TEST_CASE("D4-R14 D4-R15 D4-R17 a range loop picks its direction with select "
          "and stops on overflow, and `by` adds a zero-step check",
          "[D4][SOPCodegen]") {
  SECTION("with a step") {
    auto ir = compileChecked(
        "main(k) { var i, t; t = 0; for (i : 0 .. 10 by k) { t = t + i; } "
        "return t; }");
    REQUIRE(has(ir, "range.head"));
    REQUIRE(has(ir, "select i1"));
    REQUIRE(has(ir, "llvm.sadd.with.overflow"));
    REQUIRE(has(ir, "range.overflow"));
    // D4-R14: a written step is checked for zero.
    REQUIRE(has(ir, "range.step.fail"));
    REQUIRE(has(ir, "call i64 @_top_error(i64 -1)"));
  }
  SECTION("without a step") {
    auto ir = compileChecked(
        "main() { var i, t; t = 0; for (i : 0 .. 10) { t = t + i; } "
        "return t; }");
    REQUIRE(has(ir, "range.head"));
    REQUIRE(has(ir, "select i1"));
    REQUIRE(has(ir, "llvm.sadd.with.overflow"));
    // The default step 1 cannot be zero: no check is emitted.
    REQUIRE_FALSE(has(ir, "range.step"));
    REQUIRE_FALSE(has(ir, "_top_error"));
  }
}

TEST_CASE("D4-R18 a sequence for loop has a head and body block and reads "
          "the length once",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked("main() { var s, e, t; s = [1,2,3]; t = 0; "
                           "for (e : &s) { t = t + e; } return t; }");
  REQUIRE(has(ir, "seqfor.head"));
  REQUIRE(has(ir, "seqfor.body"));
  REQUIRE(has(ir, "seqfor.exit"));
  // Length is loaded once, before the loop, not in the head.
  REQUIRE(countOf(ir, "%seqfor.len = load") == 1);
}

// ---------------------------------------------------------------------------
// Release
// ---------------------------------------------------------------------------

TEST_CASE("D4-R24 a sequence of Copy elements is released with a plain free",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked("main() { var s; s = [1,2,3]; return #s; }");
  REQUIRE(has(ir, "call void @free"));
  REQUIRE_FALSE(has(ir, "_top_destroy_seq"));
}

TEST_CASE("D4-R24 a sequence of sequences is released by a generated "
          "destroy function",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked("main() { var s; s = [[1,2],[3]]; return #s; }");
  REQUIRE(has(ir, "define internal void @_top_destroy_seq"));
  REQUIRE(has(ir, "call void @_top_destroy_seq"));
  // The destroy function frees every row and then the outer block.
  REQUIRE(has(ir, "call void @free"));
}

TEST_CASE("D4-R24 D4-R4 an unnamed sequence is released right after the read",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked("main() { return #[1,2,3]; }");
  REQUIRE(has(ir, "call void @free"));
  REQUIRE_FALSE(has(ir, "_top_destroy_seq"));
}

TEST_CASE("D4-R25 owners are released after the return value is computed",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked(
      "main() { var s; s = [1,2,3]; return s[0] + #s; }");
  auto body = mainBody(ir);
  auto freePos = body.find("call void @free");
  auto addPos = body.find("add i64 %seq.elem");
  auto retPos = body.find("ret i64");
  REQUIRE(freePos != std::string::npos);
  REQUIRE(addPos != std::string::npos);
  REQUIRE(retPos != std::string::npos);
  // The sum is computed first, then the sequence is freed, then we return.
  REQUIRE(addPos < freePos);
  REQUIRE(freePos < retPos);
}

// ---------------------------------------------------------------------------
// Lambdas
// ---------------------------------------------------------------------------

TEST_CASE("D4-R20 D4-R23 a capture-free lambda is a constant global record "
          "with no allocation",
          "[D4][SOPCodegen]") {
  auto src = "main() { var g; g = (x) => x + 1; return g(2); }";
  auto mod = compileModule(src);
  REQUIRE(mod != nullptr);
  REQUIRE_FALSE(llvm::verifyModule(*mod, &llvm::errs()));
  auto *rec = mod->getNamedGlobal("_top_lambda1.closure");
  REQUIRE(rec != nullptr);
  REQUIRE(rec->isConstant());
  auto ir = printModule(*mod);
  REQUIRE(has(ir, "define internal i64 @_top_lambda1(i64 %env, i64 %x)"));
  REQUIRE_FALSE(has(ir, "_top_closure_alloc"));
}

TEST_CASE("D4-R20 D4-R23 a capturing lambda builds its record with "
          "_top_closure_alloc",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked(
      "main() { var t, g; t = 1; g = (x) => x + t; return g(2); }");
  // 1 code word + 1 captured value.
  REQUIRE(has(ir, "call ptr @_top_closure_alloc(i64 2)"));
  REQUIRE_FALSE(has(ir, "_top_lambda1.closure"));
}

TEST_CASE("D4-R21 a call through a value chooses between a named function "
          "and a closure at run time",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked(
      "main() { var g; g = (x) => x + 1; return g(2); }");
  REQUIRE(has(ir, "call.named"));
  REQUIRE(has(ir, "call.lambda"));
  REQUIRE(has(ir, "call.join"));
  REQUIRE(has(ir, "phi i64"));
  // The named branch goes through the function table, the other through the
  // record's code pointer.
  REQUIRE(has(ir, "%function.ptr = load ptr"));
  REQUIRE(has(ir, "%closure.code = load ptr"));
}

TEST_CASE("D4-R26 a direct call to a named function is unchanged",
          "[D4][SOPCodegen]") {
  auto ir = compileChecked(
      "f(x) { return x + 1; } main() { return f(1); }");
  // Direct calls keep TOP's shape: a constant index into the function
  // table, no run-time named-or-closure test.
  REQUIRE_FALSE(has(ir, "call.lambda"));
  REQUIRE_FALSE(has(ir, "call.named"));
  REQUIRE_FALSE(has(ir, "call.isnamed"));
  REQUIRE_FALSE(has(ir, "phi i64"));
  REQUIRE_FALSE(has(ir, "_top_closure_alloc"));
  REQUIRE(has(ir, "call i64 %function.ptr(i64 1)"));
}
