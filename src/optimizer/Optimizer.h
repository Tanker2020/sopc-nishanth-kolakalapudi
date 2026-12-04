#pragma once

#include "llvm/IR/Module.h"

/*! \class Optimizer
 *  \brief routines to optimize generated code.
 */
class Optimizer {
public:
  /*! \brief optimize LLVM module.
   *
   * Run LLVM's standard O2 pipeline (D5-R1). With \p sop, SOPBoundsCheckElim
   * runs first, before anything can merge the branches it looks for. With
   * \p countChecks, SOPCheckCounter runs after everything else.
   * \param theModule an LLVM module to be optimized
   */
  static void optimize(llvm::Module *theModule, bool asan = false,
                       bool sop = true, bool countChecks = false);

  /*! \brief D5-R14: add SOPCheckCounter (also used under -do). */
  static void instrumentCheckCounter(llvm::Module *theModule);

  /*! \brief Instrument every defined function with AddressSanitizer.
   *
   * Used by optimize() when \p asan is set, and directly when optimization is
   * disabled, so that --san means the same thing with and without -do.
   */
  static void instrumentAddressSanitizer(llvm::Module *theModule);
};
