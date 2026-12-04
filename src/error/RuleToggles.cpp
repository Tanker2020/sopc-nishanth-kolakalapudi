#include "RuleToggles.h"
#include "SemanticError.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <sstream>

namespace {

std::set<std::string> &disabled() {
  static std::set<std::string> ids;
  return ids;
}

} // namespace

namespace RuleToggles {

const std::vector<std::string> &known() {
  static const std::vector<std::string> ids = {
      // Checks: each rejects a class of programs.
      "borrow-position",        // &x only as a call argument (syntactic)
      "borrow-escape",          // borrow-derived value reaches a sink
      "borrow-component",       // no borrow inside a payload, alloc, or result
      "alloc-payload",          // an owning pointer's payload is Copy
      "compare-owned",          // == and != compare Copy values only
      "compare-undecidable",    // generic compare not through a formal
      "alias-binder",           // binder of case *e may only be reborrowed
      "alias-move-out",         // *p of an owned referent is not taken
      "alias-overwrite",        // *p = v may not replace an owned referent
      "alias-undecidable",      // generic deref not through a formal
      "use-after-move",         // use, borrow, or second move after a move
      "assign-over-live",       // assigning an owner that still owns
      "call-held-borrow",       // a call may not move an owner it borrows
      "loop-held-borrow",       // a for body may not move the owner it walks
      "loop-binder",            // a borrowed for binder may only be passed on
      "owned-element",          // an owned element is borrowed, not taken
      "copying-slice",          // a slice is defined over Copy elements only
      "sequence-drop",          // owned elements to a Seq(α) formal it releases
      "lambda-capture",         // a lambda captures Copy, borrow-free values
      "join-agreement",         // owned on every path or on none
      "loop-body-invariant",    // a loop body leaves ownership unchanged
      "loop-condition",         // a loop condition moves nothing
      "generic-copy-bound",     // requirement violated at a call
      "generic-untracked-actual", // requirement cannot move to a caller
      "generic-drop",           // owned value to a generic formal that drops it
      "recursive-type",         // recursive function types unsupported
      // Mechanisms: each makes accepted programs memory-safe.
      "destroy-at-exit",        // free owners still owned at function exit
      "destroy-arm-binders",    // free by-value case binders at arm end
      "free-unbound-reference", // free *mk() after the read or write
      "division-check",         // divide by zero / overflow is a runtime error
      "bounds-check",           // s[i] and s[lo:hi] check their bounds at run time
      "range-step-check",       // a range step of 0 is a runtime error
      "free-unnamed-sequence",  // free a sequence no variable holds after #, [i], [:]
      // Deliverable 5 legality conditions (REQUIREMENTS5): with one off, the
      // optimizer is deliberately unsound, and some opttest must notice.
      "d5-lower-bound",         // lo is an integer literal >= 0 (D5-R5)
      "d5-step",                // the step is a positive literal (D5-R5)
      "d5-index-binder",        // the index is the binder (D5-R6)
      "d5-same-bound",          // the bound is #b of the same base (D5-R6)
      "d5-nested-binder",       // a nested for binder is a write (D5-R7)
      "d5-whole-borrow",        // a whole borrow &x is a write (D5-R7)
      "d5-assign",              // an assignment x = ... is a write (D5-R7, R9)
      "d5-declared",            // a declaration in the body is a write (D5-R7)
  };
  return ids;
}

bool disable(const std::string &id) {
  const auto &ids = known();
  if (std::find(ids.begin(), ids.end(), id) == ids.end()) {
    return false;
  }
  disabled().insert(id);
  return true;
}

std::string disableList(const std::string &list) {
  std::stringstream stream(list);
  std::string id;
  while (std::getline(stream, id, ',')) {
    if (id.empty()) {
      continue;
    }
    if (!disable(id)) {
      return id;
    }
  }
  return "";
}

bool enabled(const char *id) {
  // The environment variable reaches every process that runs the analyses,
  // including the unit tests, not only topc's command line.
  static bool fromEnvironment = [] {
    if (const char *env = std::getenv("TOPC_UNSAFE_DISABLE")) {
      disableList(env);
    }
    return true;
  }();
  (void)fromEnvironment;
  return disabled().count(id) == 0;
}

void reject(const char *id, const std::string &message) {
  if (enabled(id)) {
    throw SemanticError(message);
  }
}

} // namespace RuleToggles
