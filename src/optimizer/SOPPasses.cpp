#include "SOPPasses.h"

#include "llvm/Analysis/OptimizationRemarkEmitter.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Metadata.h"
#include "llvm/IR/Module.h"
#include "llvm/Transforms/Utils/ModuleUtils.h"

#include <vector>

using namespace llvm;

PreservedAnalyses SOPBoundsCheckElimPass::run(Function &F,
                                              FunctionAnalysisManager &FAM) {
  std::vector<BranchInst *> marked;
  for (auto &BB : F) {
    auto *br = dyn_cast<BranchInst>(BB.getTerminator());
    if (br != nullptr && br->isConditional() &&
        br->getMetadata("sop.bce") != nullptr) {
      marked.push_back(br);
    }
  }
  if (marked.empty()) {
    return PreservedAnalyses::all();
  }

  auto &ORE = FAM.getResult<OptimizationRemarkEmitterAnalysis>(F);
  for (auto *br : marked) {
    // Successor 0 is the in-bounds path (emitRuntimeCheck: br ok, ok, fail).
    BasicBlock *inBounds = br->getSuccessor(0);
    BasicBlock *failure = br->getSuccessor(1);
    std::string fact;
    if (auto *md = br->getMetadata("sop.bce")) {
      if (md->getNumOperands() > 0) {
        if (auto *text = dyn_cast<MDString>(md->getOperand(0))) {
          fact = text->getString().str();
        }
      }
    }
    ORE.emit([&]() {
      return OptimizationRemark("sop-bce", "BoundsCheckRemoved", br)
             << "removed bounds check: " << fact;
    });
    failure->removePredecessor(br->getParent());
    BranchInst::Create(inBounds, br->getIterator());
    br->eraseFromParent();
  }
  // The failure blocks are now unreachable; later passes delete them.
  return PreservedAnalyses::none();
}

PreservedAnalyses SOPCheckCounterPass::run(Module &M, ModuleAnalysisManager &) {
  // May be null: when optimization removed every check, nothing calls it,
  // and the report still prints 0.
  Function *boundsError = M.getFunction("_top_bounds_error");
  auto &C = M.getContext();
  auto *i64Ty = Type::getInt64Ty(C);
  auto *counter = M.getOrInsertGlobal("_top_bounds_checks", i64Ty);

  // A block "fails a check" when it calls _top_bounds_error.
  auto failsCheck = [&](BasicBlock *BB) {
    for (auto &I : *BB) {
      if (auto *call = dyn_cast<CallInst>(&I)) {
        if (boundsError != nullptr && call->getCalledFunction() == boundsError) {
          return true;
        }
      }
    }
    return false;
  };

  std::vector<BranchInst *> checks;
  for (auto &F : M) {
    for (auto &BB : F) {
      auto *br = dyn_cast<BranchInst>(BB.getTerminator());
      if (br == nullptr || !br->isConditional()) {
        continue;
      }
      if (failsCheck(br->getSuccessor(0)) || failsCheck(br->getSuccessor(1))) {
        checks.push_back(br);
      }
    }
  }
  for (auto *br : checks) {
    IRBuilder<> b(br);
    auto *old = b.CreateLoad(i64Ty, counter, "sop.checks");
    b.CreateStore(b.CreateAdd(old, ConstantInt::get(i64Ty, 1)), counter);
  }

  // Register the runtime's report: void _top_enable_check_report(void).
  auto *voidTy = Type::getVoidTy(C);
  FunctionCallee enable =
      M.getOrInsertFunction("_top_enable_check_report", voidTy);
  auto *ctor = Function::Create(FunctionType::get(voidTy, false),
                                GlobalValue::InternalLinkage,
                                "_top_sop_check_counter_init", &M);
  IRBuilder<> b(BasicBlock::Create(C, "entry", ctor));
  b.CreateCall(enable);
  b.CreateRetVoid();
  appendToGlobalCtors(M, ctor, 0);
  return PreservedAnalyses::none();
}
