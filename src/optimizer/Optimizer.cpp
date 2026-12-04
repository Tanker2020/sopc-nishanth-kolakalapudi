#include "Optimizer.h"
#include "SOPPasses.h"

#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Target/TargetOptions.h"
#include "llvm/Transforms/Instrumentation/AddressSanitizer.h"
#include "llvm/Transforms/Instrumentation/AddressSanitizerOptions.h"

#include "loguru.hpp"

namespace {

/*! A TargetMachine for the module's triple (the host). Without one LLVM uses a
 *  generic cost model with no vector registers, and the loop vectorizer never
 *  fires. The CPU is "generic", as with `opt`, so results do not depend on the
 *  machine the compiler runs on beyond its architecture. */
std::unique_ptr<llvm::TargetMachine> targetMachineFor(llvm::Module *theModule) {
  llvm::InitializeNativeTarget();
  std::string error;
  const llvm::Triple &triple = theModule->getTargetTriple();
  const llvm::Target *target = llvm::TargetRegistry::lookupTarget(triple, error);
  if (target == nullptr) {
    LOG_S(1) << "No target for " << triple.str() << ": " << error;
    return nullptr;
  }
  std::unique_ptr<llvm::TargetMachine> machine(target->createTargetMachine(
      triple, "generic", "", llvm::TargetOptions(), std::nullopt));
  if (machine != nullptr && theModule->getDataLayout().isDefault()) {
    theModule->setDataLayout(machine->createDataLayout());
  }
  return machine;
}

} // namespace

// D5-R1: LLVM's standard O2 pipeline. With `sop`, SOPBoundsCheckElim runs at
// the very start, while the branches code generation marked are untouched.
void Optimizer::optimize(llvm::Module *theModule, bool asan, bool sop,
                         bool countChecks) {
  LOG_S(1) << "Optimizing program " << theModule->getName().str();

  auto machine = targetMachineFor(theModule);
  llvm::PassBuilder passBuilder(machine.get());

  llvm::LoopAnalysisManager loopAnalysisManager;
  llvm::FunctionAnalysisManager functionAnalysisManager;
  llvm::CGSCCAnalysisManager cgsccAnalysisManager;
  llvm::ModuleAnalysisManager moduleAnalysisManager;
  passBuilder.registerModuleAnalyses(moduleAnalysisManager);
  passBuilder.registerCGSCCAnalyses(cgsccAnalysisManager);
  passBuilder.registerFunctionAnalyses(functionAnalysisManager);
  passBuilder.registerLoopAnalyses(loopAnalysisManager);
  passBuilder.crossRegisterProxies(loopAnalysisManager, functionAnalysisManager,
                                   cgsccAnalysisManager, moduleAnalysisManager);

  if (sop) {
    passBuilder.registerPipelineStartEPCallback(
        [](llvm::ModulePassManager &mpm, llvm::OptimizationLevel) {
          mpm.addPass(llvm::createModuleToFunctionPassAdaptor(
              SOPBoundsCheckElimPass()));
        });
  }

  llvm::ModulePassManager modulePassManager =
      passBuilder.buildPerModuleDefaultPipeline(llvm::OptimizationLevel::O2);
  modulePassManager.run(*theModule, moduleAnalysisManager);

  if (countChecks) {
    instrumentCheckCounter(theModule);
  }
  if (asan) {
    instrumentAddressSanitizer(theModule);
  }
}

// D5-R14: count the index checks left in the module. Runs after every other
// pass, so it counts what survived this build.
void Optimizer::instrumentCheckCounter(llvm::Module *theModule) {
  llvm::LoopAnalysisManager loopAnalysisManager;
  llvm::FunctionAnalysisManager functionAnalysisManager;
  llvm::CGSCCAnalysisManager cgsccAnalysisManager;
  llvm::ModuleAnalysisManager moduleAnalysisManager;
  llvm::PassBuilder passBuilder;
  passBuilder.registerModuleAnalyses(moduleAnalysisManager);
  passBuilder.registerCGSCCAnalyses(cgsccAnalysisManager);
  passBuilder.registerFunctionAnalyses(functionAnalysisManager);
  passBuilder.registerLoopAnalyses(loopAnalysisManager);
  passBuilder.crossRegisterProxies(loopAnalysisManager, functionAnalysisManager,
                                   cgsccAnalysisManager, moduleAnalysisManager);
  llvm::ModulePassManager modulePassManager;
  modulePassManager.addPass(SOPCheckCounterPass());
  modulePassManager.run(*theModule, moduleAnalysisManager);
}

void Optimizer::instrumentAddressSanitizer(llvm::Module *theModule) {
  LOG_S(1) << "Instrumenting with AddressSanitizer";
  // The pass instruments only functions that carry the sanitize_address
  // attribute (clang adds it for -fsanitize=address). Without it, loads and
  // stores go unchecked and only the runtime's malloc/free interception is
  // active: double free and leaks are reported, use after free is not.
  for (auto &fn : *theModule) {
    if (!fn.isDeclaration()) {
      fn.addFnAttr(llvm::Attribute::SanitizeAddress);
    }
  }

  llvm::LoopAnalysisManager loopAnalysisManager;
  llvm::FunctionAnalysisManager functionAnalysisManager;
  llvm::CGSCCAnalysisManager cgsccAnalysisManager;
  llvm::ModuleAnalysisManager moduleAnalysisManager;
  llvm::PassBuilder passBuilder;
  passBuilder.registerModuleAnalyses(moduleAnalysisManager);
  passBuilder.registerCGSCCAnalyses(cgsccAnalysisManager);
  passBuilder.registerFunctionAnalyses(functionAnalysisManager);
  passBuilder.registerLoopAnalyses(loopAnalysisManager);
  passBuilder.crossRegisterProxies(loopAnalysisManager, functionAnalysisManager,
                                   cgsccAnalysisManager, moduleAnalysisManager);

  llvm::ModulePassManager modulePassManager;
  modulePassManager.addPass(
      llvm::AddressSanitizerPass(llvm::AddressSanitizerOptions()));
  modulePassManager.run(*theModule, moduleAnalysisManager);
}
