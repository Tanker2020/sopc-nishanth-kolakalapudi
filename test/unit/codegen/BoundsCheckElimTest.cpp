// Deliverable 5: the SOPBoundsCheckElim and SOPCheckCounter passes on
// hand-written IR (REQUIREMENTS5 D5-R13, D5-R14). The pass must trust only
// the !sop.bce mark: a marked check becomes a jump to the in-bounds path, an
// unmarked check is left exactly as it was.

#include "SOPPasses.h"

#include "llvm/AsmParser/Parser.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <sstream>
#include <string>

namespace {

// Two index checks in the shape code generation emits: the first is marked
// as proven, the second is not.
const char *const kTwoChecks = R"IR(
declare i64 @_top_bounds_error(i64)

define i64 @f(i64 %i, i64 %n) {
entry:
  %ok1 = icmp ult i64 %i, %n
  br i1 %ok1, label %index.ok, label %index.fail, !sop.bce !0
index.fail:
  %e1 = call i64 @_top_bounds_error(i64 -1)
  unreachable
index.ok:
  %j = add i64 %i, 1
  %ok2 = icmp ult i64 %j, %n
  br i1 %ok2, label %index.ok2, label %index.fail2
index.fail2:
  %e2 = call i64 @_top_bounds_error(i64 -1)
  unreachable
index.ok2:
  ret i64 %j
}

!0 = !{!"i in [0, #s); the loop writes neither i nor s"}
)IR";

std::unique_ptr<llvm::Module> parse(llvm::LLVMContext &ctx, const char *ir) {
  llvm::SMDiagnostic err;
  auto module = llvm::parseAssemblyString(ir, err, ctx);
  REQUIRE(module != nullptr);
  return module;
}

void runFunctionPass(llvm::Module &m) {
  llvm::PassBuilder pb;
  llvm::LoopAnalysisManager lam;
  llvm::FunctionAnalysisManager fam;
  llvm::CGSCCAnalysisManager cam;
  llvm::ModuleAnalysisManager mam;
  pb.registerModuleAnalyses(mam);
  pb.registerCGSCCAnalyses(cam);
  pb.registerFunctionAnalyses(fam);
  pb.registerLoopAnalyses(lam);
  pb.crossRegisterProxies(lam, fam, cam, mam);
  llvm::ModulePassManager mpm;
  mpm.addPass(llvm::createModuleToFunctionPassAdaptor(SOPBoundsCheckElimPass()));
  mpm.addPass(SOPCheckCounterPass());
  mpm.run(m, mam);
}

std::string text(llvm::Module &m) {
  std::string out;
  llvm::raw_string_ostream os(out);
  m.print(os, nullptr);
  return out;
}

} // namespace

TEST_CASE("D5-R13 SOPBoundsCheckElim folds a marked check and keeps an "
          "unmarked one",
          "[D5]") {
  llvm::LLVMContext ctx;
  auto m = parse(ctx, kTwoChecks);
  runFunctionPass(*m);
  std::string ir = text(*m);

  // The marked check's compare is no longer used by a branch...
  auto *f = m->getFunction("f");
  for (auto &bb : *f) {
    if (auto *br = llvm::dyn_cast<llvm::BranchInst>(bb.getTerminator())) {
      REQUIRE(br->getMetadata("sop.bce") == nullptr);
    }
  }
  REQUIRE(ir.find("br i1 %ok1") == std::string::npos);
  // ...and the unmarked one still guards its failure block.
  REQUIRE(ir.find("br i1 %ok2, label %index.ok2, label %index.fail2") !=
          std::string::npos);
}

TEST_CASE("D5-R14 SOPCheckCounter counts the checks that are left", "[D5]") {
  llvm::LLVMContext ctx;
  auto m = parse(ctx, kTwoChecks);
  runFunctionPass(*m);
  std::string ir = text(*m);

  // One check is left, so one increment, placed before its branch, and the
  // report is registered as a global constructor.
  std::size_t increments = 0;
  std::istringstream lines(ir);
  for (std::string line; std::getline(lines, line);) {
    if (line.find("store i64") != std::string::npos &&
        line.find("@_top_bounds_checks") != std::string::npos) {
      ++increments;
    }
  }
  REQUIRE(increments == 1);
  REQUIRE(ir.find("@llvm.global_ctors") != std::string::npos);
  REQUIRE(ir.find("call void @_top_enable_check_report()") != std::string::npos);
}
