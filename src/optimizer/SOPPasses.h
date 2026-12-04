#pragma once

#include "llvm/IR/PassManager.h"

/*! \file SOPPasses.h
 *  \brief Deliverable 5's two custom LLVM passes (REQUIREMENTS5).
 */

/*! \brief T1 (D5-R8, D5-R13): remove bounds checks that semantic analysis
 *  proved can never fail.
 *
 * Code generation marks such a check's branch with `!sop.bce` (the operand
 * is the fact, as --pbounds prints it). This pass turns each marked
 * conditional branch into a jump to its in-bounds successor (successor 0)
 * and leaves every unmarked branch alone. It decides nothing itself: it
 * trusts the mark, so it must run before any pass that could merge or
 * rewrite branches. The failure block becomes unreachable and later
 * passes delete it.
 */
struct SOPBoundsCheckElimPass
    : public llvm::PassInfoMixin<SOPBoundsCheckElimPass> {
  llvm::PreservedAnalyses run(llvm::Function &F,
                              llvm::FunctionAnalysisManager &FAM);
  static bool isRequired() { return true; }
};

/*! \brief D5-R14: count the index checks that survive optimization.
 *
 * In a --count-checks build every index check fails by calling
 * `_top_bounds_error`. This pass runs after all others. Before every
 * conditional branch with a successor that calls it, it adds one to the
 * runtime counter `_top_bounds_checks`, and it registers the runtime's
 * report (printed to stderr at exit) as a global constructor.
 */
struct SOPCheckCounterPass : public llvm::PassInfoMixin<SOPCheckCounterPass> {
  llvm::PreservedAnalyses run(llvm::Module &M, llvm::ModuleAnalysisManager &MAM);
  static bool isRequired() { return true; }
};
