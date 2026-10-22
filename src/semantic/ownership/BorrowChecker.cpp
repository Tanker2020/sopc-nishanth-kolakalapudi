#include "BorrowChecker.h"
#include "RuleToggles.h"
#include "../SemanticLogging.h"

#include "ASTAssignStmt.h"
#include "ASTBinaryExpr.h"
#include "ASTBlockStmt.h"
#include "ASTBorrowExpr.h"
#include "ASTCaseArm.h"
#include "ASTCaseStmt.h"
#include "ASTDeRefExpr.h"
#include "ASTErrorStmt.h"
#include "ASTFunAppExpr.h"
#include "ASTFunction.h"
#include "ASTIfStmt.h"
#include "ASTIndexExpr.h"
#include "ASTLambdaExpr.h"
#include "ASTLengthExpr.h"
#include "ASTOutputStmt.h"
#include "ASTProgram.h"
#include "ASTRangeForStmt.h"
#include "ASTReturnStmt.h"
#include "ASTSeqForStmt.h"
#include "ASTSeqLitExpr.h"
#include "ASTSliceExpr.h"
#include "ASTSumCtorExpr.h"
#include "ASTVariableExpr.h"
#include "ASTWhileStmt.h"
#include "OwnershipClassifier.h"
#include "ReferenceMode.h"
#include "ReferenceType.h"
#include "OwnershipTypeRules.h"
#include "SymbolTable.h"
#include "TopSeq.h"
#include "TopVar.h"
#include "TypeInference.h"

#include <algorithm>
#include <sstream>
#include <tuple>
#include <utility>

std::vector<BorrowChecker::BorrowTraceEvent> BorrowChecker::lastTrace;
std::vector<BorrowChecker::BorrowProvenanceEvent>
    BorrowChecker::lastProvenance;

namespace {

std::string repr(const ASTNode *node) {
  std::ostringstream oss;
  oss << *node;
  return oss.str();
}

std::string calleeName(ASTFunAppExpr *call) {
  if (auto *var = dynamic_cast<ASTVariableExpr *>(call->getFunction())) {
    return var->getName();
  }
  return repr(call->getFunction());
}

bool isBorrow(ASTExpr *e) { return dynamic_cast<ASTBorrowExpr *>(e) != nullptr; }

/* `&x` of a plain variable as a sequence for's iterable: the one borrow
 * position besides a call argument (D3-R17). `&s[0]` and the like are not. */
ASTBorrowExpr *loopBorrow(ASTSeqForStmt *loop) {
  auto *borrow = dynamic_cast<ASTBorrowExpr *>(loop->getSequence());
  if (borrow == nullptr ||
      dynamic_cast<ASTVariableExpr *>(borrow->getVar()) == nullptr) {
    return nullptr;
  }
  return borrow;
}

BorrowChecker::BorrowProvenanceEvent loopEvent(ASTBorrowExpr *borrow,
                                               ASTSeqForStmt *loop) {
  return {BorrowChecker::BorrowProvenanceEvent::Kind::Loop,
          borrow->getLine(),
          borrow->getColumn(),
          repr(borrow),
          0,
          loop->getLine(),
          loop->getColumn(),
          repr(borrow),
          "",
          0};
}

void rejectPosition(int line, const char *where) {
  std::ostringstream oss;
  oss << "Borrow error on line " << line << ": borrow expression " << where
      << "\n";
  RuleToggles::reject("borrow-position", oss.str());
}

void rejectNotArgument(ASTBorrowExpr *element) {
  std::ostringstream oss;
  oss << "Borrow error on line " << element->getLine()
      << ": borrow expression must be an immediate function argument"
         " — storing a borrow in a variable or using it in any other"
         " position is not permitted";
  RuleToggles::reject("borrow-position", oss.str());
}

} // namespace

// ===========================================================================
// check(): before types, direct `&x` in a call argument or a for iterable
// ===========================================================================

// Pre-order: approve every direct borrow actual before its endVisit fires.
bool BorrowChecker::visit(ASTFunAppExpr *element) {
  auto actuals = element->getActuals();
  for (std::size_t index = 0; index < actuals.size(); ++index) {
    if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(actuals[index])) {
      approvedBorrows.insert(borrow);
      addProvenance(provenance,
                    {BorrowProvenanceEvent::Kind::Direct, borrow->getLine(),
                     borrow->getColumn(), repr(borrow), 0, element->getLine(),
                     element->getColumn(), repr(borrow), calleeName(element),
                     index});
    }
  }
  return true;
}

// Pre-order, like a call: approve `for (e : &s)` before `&s` is visited.
bool BorrowChecker::visit(ASTSeqForStmt *element) {
  if (auto *borrow = loopBorrow(element)) {
    approvedBorrows.insert(borrow);
    addProvenance(provenance, loopEvent(borrow, element));
  }
  return true;
}

// Positions that are never a call argument, named in the diagnostic. Checked
// on entry, before the borrow operand's own endVisit reports the general rule.
bool BorrowChecker::visit(ASTBinaryExpr *element) {
  if (isBorrow(element->getLeft()) || isBorrow(element->getRight())) {
    rejectPosition(element->getLine(),
                   "cannot be used in arithmetic or relational expression");
  }
  return true;
}

bool BorrowChecker::visit(ASTOutputStmt *element) {
  if (isBorrow(element->getArg())) {
    rejectPosition(element->getLine(), "cannot be the argument of 'output'");
  }
  return true;
}

bool BorrowChecker::visit(ASTErrorStmt *element) {
  if (isBorrow(element->getArg())) {
    rejectPosition(element->getLine(), "cannot be the argument of 'error'");
  }
  return true;
}

bool BorrowChecker::visit(ASTReturnStmt *element) {
  if (isBorrow(element->getArg())) {
    rejectPosition(element->getLine(), "cannot appear in a 'return' statement");
  }
  return true;
}

void BorrowChecker::endVisit(ASTBorrowExpr *element) {
  bool approved = approvedBorrows.count(element) > 0;
  trace.push_back(
      {element->getLine(), element->getColumn(), repr(element), approved});
  if (!approved) {
    lastTrace = trace;
    rejectNotArgument(element);
  }
}

void BorrowChecker::check(ASTProgram *p) {
  SEMANTIC_LOG(1, "borrow-direct") << "start";
  BorrowChecker checker;
  p->accept(&checker);
  publish(std::move(checker.trace), std::move(checker.provenance));
  SEMANTIC_LOG(1, "borrow-direct") << "complete events=" << lastTrace.size();
}

// ===========================================================================
// checkPositions(): after summaries, borrow-derived values and aliases
// ===========================================================================

class BorrowChecker::PositionWalk {
public:
  PositionWalk(SymbolTable *sym, TypeInference *types,
               FunctionEffectSummaries *effects)
      : sym(sym), types(types), effects(effects) {}

  void checkFunction(ASTFunction *f) {
    current = f;
    aliasNames.clear();
    borrowedBinders.clear();
    expiredBinders.clear();
    requirements[f->getDecl()].assign(
        f->getFormals().size(), FunctionEffectSummaries::FormalRequirement{});
    for (auto *stmt : f->getStmts()) {
      checkStmt(stmt);
    }
  }

  Requirements requirements;
  std::vector<BorrowTraceEvent> trace;
  std::vector<BorrowProvenanceEvent> provenance;

private:
  // The position an expression is evaluated in. Taken: its value is used
  // (assigned, returned, passed, placed, computed with). Argument: a direct
  // call actual, where a borrow-derived value may flow. Reborrow, Deref, and
  // Scrutinee: under `&`, under `*`, and as a `case *` scrutinee, where an
  // alias is only looked at. Iterable: what a sequence for walks, which may
  // be `&s` (D3-R17). Base: the sequence an index, slice, or length reads
  // from, which is looked at, not taken (`(*p)[i]`, `#*p`).
  enum class Ctx { Taken, Argument, Reborrow, Deref, Scrutinee, Iterable, Base };

  struct BorrowOrigin {
    bool derived = false;
    bool hasConcreteOrigin = false;
    int line = 0;
    int column = 0;
    std::string expr;
    int hop = 0;
  };

  SymbolTable *sym;
  TypeInference *types;
  FunctionEffectSummaries *effects;
  ASTFunction *current = nullptr;
  /// Names of alias binders in scope (the arms being checked).
  std::set<std::string> aliasNames;
  /// Sequence-for binders that are borrows, in scope (D3-R18). Kept by
  /// declaration, so a lambda parameter of the same name is not one.
  std::set<ASTDeclNode *> borrowedBinders;
  /// Borrowed binders whose loop has ended: the element borrow they held is
  /// over, so the variable may not be used again until a loop rebinds it.
  std::set<ASTDeclNode *> expiredBinders;

  /// The declaration a use refers to (a lambda parameter shadows a local).
  ASTDeclNode *declOf(ASTVariableExpr *var) const {
    if (auto *decl = sym->resolve(var)) {
      return decl;
    }
    return sym->getLocal(var->getName(), current->getDecl());
  }

  void checkStmt(ASTStmt *stmt) {
    if (auto *assign = dynamic_cast<ASTAssignStmt *>(stmt)) {
      if (auto *target = dynamic_cast<ASTDeRefExpr *>(assign->getLHS())) {
        // Write-through: the *slot* is taken over, so it must be Copy.
        checkDerefTaken(target, "overwrite");
        checkExpr(target->getPtr(), Ctx::Deref);
      } else {
        checkExpr(assign->getLHS(), Ctx::Taken);
      }
      checkExpr(assign->getRHS(), Ctx::Taken, "assignment");
      return;
    }
    if (auto *caseStmt = dynamic_cast<ASTCaseStmt *>(stmt)) {
      // `case *e` borrows; `case v` on an alias binder would consume it.
      auto *scrutinee = caseStmt->getCaseExpr();
      bool borrowed = dynamic_cast<ASTDeRefExpr *>(scrutinee) != nullptr;
      checkExpr(scrutinee, borrowed ? Ctx::Scrutinee : Ctx::Taken);
      auto incoming = expiredBinders;
      std::set<ASTDeclNode *> joined;
      for (auto *arm : caseStmt->getArms()) {
        expiredBinders = incoming;
        // Every binding of the arm shadows an enclosing binding of the same
        // name for the arm's body. Under a borrowed scrutinee an Own-typed
        // binding names a payload the caller still owns: an alias. Binders are
        // tracked by name and arm because uses resolve by name.
        auto saved = aliasNames;
        for (auto *binding : arm->getBindings()) {
          auto type = types->getInferredType(binding);
          if (borrowed && OwnershipClassifier::classifyType(type.get()) ==
                              OwnershipClass::Own) {
            aliasNames.insert(binding->getName());
            SEMANTIC_LOG(2, "alias-check")
                << "function=" << current->getName()
                << " alias-binder=" << binding->getName()
                << " line=" << caseStmt->getLine();
          } else {
            aliasNames.erase(binding->getName());
          }
        }
        checkStmt(arm->getBody());
        aliasNames = saved;
        joined.insert(expiredBinders.begin(), expiredBinders.end());
      }
      expiredBinders = joined;
      return;
    }
    if (auto *block = dynamic_cast<ASTBlockStmt *>(stmt)) {
      for (auto *s : block->getStmts()) {
        checkStmt(s);
      }
      return;
    }
    if (auto *ifStmt = dynamic_cast<ASTIfStmt *>(stmt)) {
      checkExpr(ifStmt->getCondition(), Ctx::Taken);
      // Each branch starts from the same binder expiry; afterwards a binder
      // is expired if it is on either path.
      auto incoming = expiredBinders;
      checkStmt(ifStmt->getThen());
      auto afterThen = expiredBinders;
      expiredBinders = incoming;
      if (ifStmt->getElse() != nullptr) {
        checkStmt(ifStmt->getElse());
      }
      expiredBinders.insert(afterThen.begin(), afterThen.end());
      return;
    }
    if (auto *whileStmt = dynamic_cast<ASTWhileStmt *>(stmt)) {
      checkExpr(whileStmt->getCondition(), Ctx::Taken);
      checkStmt(whileStmt->getBody());
      return;
    }
    if (auto *rangeFor = dynamic_cast<ASTRangeForStmt *>(stmt)) {
      checkExpr(rangeFor->getLow(), Ctx::Taken);
      checkExpr(rangeFor->getHigh(), Ctx::Taken);
      if (rangeFor->getStep() != nullptr) {
        checkExpr(rangeFor->getStep(), Ctx::Taken);
      }
      checkStmt(rangeFor->getBody());
      return;
    }
    if (auto *seqFor = dynamic_cast<ASTSeqForStmt *>(stmt)) {
      if (auto *borrow = loopBorrow(seqFor)) {
        addProvenance(provenance, loopEvent(borrow, seqFor));
      }
      checkExpr(seqFor->getSequence(), Ctx::Iterable);
      // A binder over owned elements is a borrow of each one (D3-R16): like
      // the binder of `case *e`, it may only be passed on.
      auto saved = borrowedBinders;
      auto *binder = seqFor->getBinder();
      auto *binderDecl = declOf(binder);
      expiredBinders.erase(binderDecl);
      auto binderType = types->getInferredType(binder, current->getDecl());
      bool borrowed =
          dynamic_cast<const ReferenceType *>(binderType.get()) != nullptr;
      if (borrowed) {
        borrowedBinders.insert(binderDecl);
      } else {
        borrowedBinders.erase(binderDecl);
      }
      // A generic body chose the binder to be the element itself (D3-R16),
      // which is sound only for Copy elements: each call decides.
      if (!borrowed && decidedByCalls(binderType.get())) {
        auto *iterable = seqFor->getSequence();
        if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(iterable)) {
          requireOn(borrow->getVar(), iterable, CopyRequirement::Self,
                    FunctionEffectSummaries::TakesElement,
                    "walk a formal parameter directly");
        } else {
          requireOn(iterable, iterable, CopyRequirement::Referent,
                    FunctionEffectSummaries::MovesOutOfBorrow |
                        FunctionEffectSummaries::ReadsElementThroughBorrow,
                    "walk a formal parameter directly");
        }
      }
      checkStmt(seqFor->getBody());
      borrowedBinders = saved;
      if (borrowed) {
        expiredBinders.insert(binderDecl);
      }
      return;
    }
    if (auto *ret = dynamic_cast<ASTReturnStmt *>(stmt)) {
      checkExpr(ret->getArg(), Ctx::Taken, "return");
      return;
    }
    // output, error: the value is taken. (A borrow-derived int operand is a
    // type error before this pass, so these are not escape sinks.)
    for (auto &child : stmt->getChildren()) {
      if (auto *e = dynamic_cast<ASTExpr *>(child.get())) {
        checkExpr(e, Ctx::Taken);
      }
    }
  }

  /* \p escapeSink names the position if a borrow-derived value may not flow
   * into it (checked after the expression's own operands). */
  void checkExpr(ASTExpr *expr, Ctx ctx, const char *escapeSink = nullptr) {
    if (auto *var = dynamic_cast<ASTVariableExpr *>(expr)) {
      if ((ctx == Ctx::Taken || ctx == Ctx::Argument) &&
          aliasNames.count(var->getName()) > 0) {
        std::ostringstream oss;
        oss << "Ownership error on line " << var->getLine() << ": '"
            << var->getName()
            << "' is bound by matching a borrowed value and can only be "
               "reborrowed (&"
            << var->getName() << ").";
        RuleToggles::reject("alias-binder", oss.str());
      }
      auto *varDecl = declOf(var);
      if (expiredBinders.count(varDecl) > 0) {
        std::ostringstream oss;
        oss << "Ownership error on line " << var->getLine() << ": '"
            << var->getName()
            << "' borrowed an element of the sequence its loop walked, and "
               "that borrow ended with the loop; a borrowed binder may not be "
               "used after its loop.";
        RuleToggles::reject("loop-binder", oss.str());
      }
      if (ctx == Ctx::Taken && borrowedBinders.count(varDecl) > 0) {
        std::ostringstream oss;
        oss << "Ownership error on line " << var->getLine() << ": '"
            << var->getName()
            << "' borrows an element of the sequence its loop walks, and a "
               "borrowed binder may not be stored; pass it on as a call "
               "argument.";
        RuleToggles::reject("loop-binder", oss.str());
      }
    } else if (auto *deref = dynamic_cast<ASTDeRefExpr *>(expr)) {
      if (ctx == Ctx::Taken || ctx == Ctx::Argument) {
        checkDerefTaken(deref, "move");
      }
      checkExpr(deref->getPtr(), Ctx::Deref);
    } else if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(expr)) {
      checkExpr(borrow->getVar(), Ctx::Reborrow);
      bool approved = ctx == Ctx::Argument ||
                      (ctx == Ctx::Iterable &&
                       dynamic_cast<ASTVariableExpr *>(borrow->getVar()));
      trace.push_back(
          {borrow->getLine(), borrow->getColumn(), repr(borrow), approved});
      if (!approved) {
        rejectNotArgument(borrow); // LCOV_EXCL_LINE -- check() rejects it first
      }
    } else if (auto *call = dynamic_cast<ASTFunAppExpr *>(expr)) {
      checkExpr(call->getFunction(), Ctx::Taken);
      recordProvenance(call);
      for (auto *actual : call->getActuals()) {
        checkExpr(actual, Ctx::Argument);
      }
    } else if (auto *literal = dynamic_cast<ASTSeqLitExpr *>(expr)) {
      // An element lives in the sequence's heap storage, like a payload.
      for (auto *element : literal->getElements()) {
        checkExpr(element, Ctx::Taken, "sequence element");
      }
    } else if (auto *lambda = dynamic_cast<ASTLambdaExpr *>(expr)) {
      // A generic capture is judged at each call, like a generic payload: the
      // instance must be Copy and hold no borrow (D3-R28).
      for (auto [use, decl] : OwnershipTypeRules::captures(sym, lambda)) {
        auto type = types->getInferredType(decl);
        if (decidedByCalls(type.get())) {
          requireOn(use, use, CopyRequirement::Self,
                    FunctionEffectSummaries::Captured,
                    "capture a formal parameter directly");
        }
      }
      checkExpr(lambda->getBody(), Ctx::Taken);
    } else if (auto *index = dynamic_cast<ASTIndexExpr *>(expr)) {
      checkExpr(index->getBase(), Ctx::Base);
      checkExpr(index->getIndex(), Ctx::Taken);
      if (ctx == Ctx::Taken || ctx == Ctx::Argument) {
        checkElementTaken(index); // under & it is only borrowed
      }
    } else if (auto *slice = dynamic_cast<ASTSliceExpr *>(expr)) {
      checkExpr(slice->getBase(), Ctx::Base);
      if (slice->getStart() != nullptr) {
        checkExpr(slice->getStart(), Ctx::Taken);
      }
      if (slice->getEnd() != nullptr) {
        checkExpr(slice->getEnd(), Ctx::Taken);
      }
      checkSliceCopies(slice); // a slice copies, wherever it appears
    } else if (auto *length = dynamic_cast<ASTLengthExpr *>(expr)) {
      checkExpr(length->getOperand(), Ctx::Base);
    } else if (auto *ctor = dynamic_cast<ASTSumCtorExpr *>(expr)) {
      // A payload lives in a heap box that outlives the call.
      for (auto *payload : ctor->getArgs()) {
        checkExpr(payload, Ctx::Taken, "constructor payload");
      }
    } else {
      // Arithmetic, alloc, input: every operand is taken.
      for (auto &child : expr->getChildren()) {
        if (auto *e = dynamic_cast<ASTExpr *>(child.get())) {
          checkExpr(e, Ctx::Taken);
        }
      }
    }

    if (escapeSink != nullptr && borrowOrigin(expr).derived) {
      std::ostringstream oss;
      oss << "Borrow error on line " << expr->getLine()
          << ": borrow-derived value " << repr(expr) << " escapes into "
          << escapeSink
          << "; a borrowed alias may only flow through immediate call "
             "arguments. Return or store a copy instead.";
      RuleToggles::reject("borrow-escape", oss.str());
    }
  }

  void recordProvenance(ASTFunAppExpr *call) {
    auto actuals = call->getActuals();
    for (std::size_t index = 0; index < actuals.size(); ++index) {
      auto *actual = actuals[index];
      if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(actual)) {
        addProvenance(provenance,
                      {BorrowProvenanceEvent::Kind::Direct, borrow->getLine(),
                       borrow->getColumn(), repr(borrow), 0, call->getLine(),
                       call->getColumn(), repr(borrow), calleeName(call),
                       index});
        continue;
      }
      const auto origin = borrowOrigin(actual);
      if (origin.derived && origin.hasConcreteOrigin) {
        addProvenance(provenance,
                      {BorrowProvenanceEvent::Kind::Flow, origin.line,
                       origin.column, origin.expr, origin.hop, call->getLine(),
                       call->getColumn(), repr(actual), calleeName(call),
                       index});
      }
    }
  }

  /* Whether \p expr evaluates to a borrow: `&x`, or a call that returns (a
   * value derived from) one of its borrowed actuals. */
  BorrowOrigin borrowOrigin(ASTExpr *expr) const {
    if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(expr)) {
      return {true, true, borrow->getLine(), borrow->getColumn(), repr(borrow),
              0};
    }
    // A borrowed loop binder is a borrow of the current element (D3-R18).
    if (auto *var = dynamic_cast<ASTVariableExpr *>(expr)) {
      if (borrowedBinders.count(declOf(var)) > 0) {
        return {true, true, var->getLine(), var->getColumn(), repr(var), 0};
      }
      return {};
    }
    auto *call = dynamic_cast<ASTFunAppExpr *>(expr);
    if (call == nullptr) {
      return {};
    }
    auto *calleeVar = dynamic_cast<ASTVariableExpr *>(call->getFunction());
    ASTDeclNode *calleeDecl =
        calleeVar != nullptr ? sym->getFunction(calleeVar->getName()) : nullptr;
    const auto *summary =
        calleeDecl != nullptr ? effects->get(calleeDecl) : nullptr;
    if (summary == nullptr ||
        (summary->returnOrigin !=
             FunctionEffectSummaries::ReturnOrigin::FromFormal &&
         summary->returnOrigin !=
             FunctionEffectSummaries::ReturnOrigin::BorrowFromFormal)) {
      return {};
    }
    int index = summary->returnFormalIndex;
    auto actuals = call->getActuals();
    if (index < 0 || static_cast<std::size_t>(index) >= actuals.size()) {
      return {}; // LCOV_EXCL_LINE -- defensive: formal index is always in range
    }
    auto origin = borrowOrigin(actuals[static_cast<std::size_t>(index)]);
    if (origin.derived) {
      origin.hop++;
    }
    return origin;
  }

  // `*e` in a position that takes the value (or, for `what == "overwrite"`,
  // the slot `*e` being replaced). Concretely Own: reject here. Still a type
  // variable: the caller decides, so record the requirement on the formal.
  void checkDerefTaken(ASTDeRefExpr *deref, const char *what) {
    auto type = types->getInferredType(deref);
    if (dynamic_cast<const TopVar *>(type.get()) != nullptr) {
      // Through an *owning* reference the referent can never be Own (alloc
      // payloads are Copy), so `**p` reads a Copy whatever a turns out to be.
      auto ptrType = std::dynamic_pointer_cast<ReferenceType>(
          types->getInferredType(deref->getPtr(), current->getDecl()));
      auto mode = ptrType != nullptr ? std::dynamic_pointer_cast<ReferenceMode>(
                                           ptrType->getMode())
                                     : nullptr;
      if (mode != nullptr && mode->getMode() == ReferenceMode::Mode::Own) {
        return;
      }
      require(deref->getPtr(), deref, what);
      return;
    }
    if (OwnershipClassifier::classifyType(type.get()) != OwnershipClass::Own) {
      return;
    }
    std::ostringstream oss;
    oss << "Ownership error on line " << deref->getLine() << ": ";
    bool overwrite = std::string(what) == "overwrite";
    if (overwrite) {
      oss << "cannot overwrite the owned value '" << repr(deref)
          << "' through a borrow.";
    } else {
      oss << "'" << repr(deref)
          << "' is an owned value reached through a borrow and cannot be moved "
             "out; reborrow it with & or build a copy.";
    }
    RuleToggles::reject(overwrite ? "alias-overwrite" : "alias-move-out",
                        oss.str());
  }

  /* `s[i]` taken by value (D3-R7, D3-R20). A Copy element is copied out. An
   * owned element would get a second owner: rejected, worded by whether it
   * was reached through a borrow. A generic element is judged at each call:
   * through `*p`, on p's actual (like `*p` itself); by value, on the
   * elements of the formal's actual. */
  void checkElementTaken(ASTIndexExpr *index) {
    auto element = types->getInferredType(index);
    auto *deref = dynamic_cast<ASTDeRefExpr *>(index->getBase());
    if (OwnershipTypeRules::classDependsOnInstantiation(element.get())) {
      if (!decidedByCalls(element.get())) {
        return; // never instantiated: Copy
      }
      if (deref != nullptr) {
        require(deref->getPtr(), index, "element");
      } else {
        requireOn(index->getBase(), index, CopyRequirement::Self,
                  FunctionEffectSummaries::TakesElement,
                  "index a formal parameter directly");
      }
      return;
    }
    if (OwnershipClassifier::classifyType(element.get()) !=
        OwnershipClass::Own) {
      return;
    }
    std::ostringstream oss;
    oss << "Ownership error on line " << index->getLine() << ": '"
        << repr(index) << "' ";
    if (deref != nullptr) {
      oss << "moves an owned value out of the borrow; reborrow it with &"
          << repr(index) << " instead.";
    } else {
      oss << "is an owned element, and an owned element may not be taken by "
             "value; borrow it with &"
          << repr(index) << " instead.";
    }
    RuleToggles::reject("owned-element", oss.str());
  }

  /* `s[a:b]` copies the selected elements into a new sequence (D3-R10):
   * defined only when they are Copy. */
  void checkSliceCopies(ASTSliceExpr *slice) {
    auto seq = std::dynamic_pointer_cast<TopSeq>(types->getInferredType(slice));
    if (seq == nullptr) {
      return; // LCOV_EXCL_LINE -- defensive: a slice always solves to Seq(T)
    }
    auto element = seq->getElementType();
    if (OwnershipTypeRules::classDependsOnInstantiation(element.get())) {
      if (!decidedByCalls(element.get())) {
        return; // never instantiated: Copy
      }
      if (auto *deref = dynamic_cast<ASTDeRefExpr *>(slice->getBase())) {
        require(deref->getPtr(), slice, "element");
      } else {
        requireOn(slice->getBase(), slice, CopyRequirement::Self,
                  FunctionEffectSummaries::TakesElement,
                  "slice a formal parameter directly");
      }
      return;
    }
    if (OwnershipClassifier::classifyType(element.get()) !=
        OwnershipClass::Own) {
      return;
    }
    std::ostringstream oss;
    oss << "Ownership error on line " << slice->getLine() << ": '"
        << repr(slice) << "' has owned elements, and a copying slice would "
           "duplicate owned elements; index or borrow them instead.";
    RuleToggles::reject("copying-slice", oss.str());
  }

  /* Record that the body needs the value behind formal \p operand to be Copy
   * (or, for "element", the elements of the sequence behind it). */
  using CopyRequirement = FunctionEffectSummaries::CopyRequirement;

  void require(ASTExpr *operand, ASTExpr *at, const char *what) {
    unsigned reasons = FunctionEffectSummaries::MovesOutOfBorrow;
    if (std::string(what) == "overwrite") {
      reasons = FunctionEffectSummaries::OverwritesThroughBorrow;
    } else if (std::string(what) == "element") {
      reasons |= FunctionEffectSummaries::ReadsElementThroughBorrow;
    }
    requireOn(operand, at, CopyRequirement::Referent, reasons,
              "dereference a formal parameter directly");
  }

  /* Record that formal \p operand's actual must satisfy \p kind (the value
   * itself, or what it points at, must be Copy) for \p reasons: the type is
   * still a variable here, so each call decides. An operand that is not a
   * formal cannot be decided by anyone later, so it is rejected now; \p repair
   * says what to write instead. */
  void requireOn(ASTExpr *operand, ASTExpr *at, CopyRequirement kind,
                 unsigned reasons, const char *repair) {
    auto *var = dynamic_cast<ASTVariableExpr *>(operand);
    // The declaration this use resolved to: a lambda parameter is not the
    // enclosing function's formal of the same name, and is never decided by
    // a call of that function.
    auto *decl = var != nullptr ? declOf(var) : nullptr;
    auto formals = current->getFormals();
    for (std::size_t i = 0; i < formals.size(); ++i) {
      if (formals[i] == decl) {
        auto &requirement = requirements[current->getDecl()][i];
        if (requirement.kind == CopyRequirement::None) {
          requirement.kind = kind;
        } else if (requirement.kind != kind) {
          requirement.kind = CopyRequirement::Both;
        }
        requirement.reasons |= reasons;
        SEMANTIC_LOG(2, "alias-check")
            << "function=" << current->getName() << " formal=" << i
            << " requires="
            << (kind == CopyRequirement::Self ? "self-copy" : "referent-copy")
            << " reasons=" << reasons << " line=" << at->getLine();
        return;
      }
    }
    // Not a formal: nobody can decide this later, so decide now.
    std::ostringstream oss;
    oss << "Ownership error on line " << at->getLine()
        << ": cannot tell whether '" << repr(at)
        << "' is an owned value; " << repair
        << " so the decision can be made where the function is called.";
    RuleToggles::reject("alias-undecidable", oss.str());
  }

  /* A type whose class a call could still decide: a variable (or a mode
   * variable) that occurs in the enclosing function's type. One that does not
   * is never instantiated, so it is Copy. */
  bool decidedByCalls(const TopType *type) const {
    if (!OwnershipTypeRules::classDependsOnInstantiation(type)) {
      return false;
    }
    auto fnType = types->getInferredType(current->getDecl());
    return OwnershipTypeRules::instantiableBy(type, fnType.get());
  }
};

BorrowChecker::Requirements
BorrowChecker::checkPositions(ASTProgram *p, SymbolTable *sym,
                              TypeInference *types, OwnershipClassifier *,
                              FunctionEffectSummaries *effects) {
  SEMANTIC_LOG(1, "borrow-positions") << "start";
  PositionWalk walk(sym, types, effects);
  for (auto *f : p->getFunctions()) {
    walk.checkFunction(f);
  }
  publish(std::move(walk.trace), std::move(walk.provenance));
  SEMANTIC_LOG(1, "borrow-positions")
      << "complete events=" << lastTrace.size();
  return std::move(walk.requirements);
}

// ===========================================================================
// Results
// ===========================================================================

void BorrowChecker::addProvenance(std::vector<BorrowProvenanceEvent> &events,
                                  BorrowProvenanceEvent event) {
  for (const auto &existing : events) {
    if (existing.kind == event.kind && existing.originLine == event.originLine &&
        existing.originColumn == event.originColumn &&
        existing.hop == event.hop && existing.useLine == event.useLine &&
        existing.useColumn == event.useColumn &&
        existing.argumentIndex == event.argumentIndex &&
        existing.expression == event.expression &&
        existing.callee == event.callee) {
      return; // LCOV_EXCL_LINE -- defensive: one pass produces no exact-duplicate event
    }
  }
  events.push_back(std::move(event));
}

void BorrowChecker::publish(std::vector<BorrowTraceEvent> trace,
                            std::vector<BorrowProvenanceEvent> provenance) {
  std::sort(provenance.begin(), provenance.end(),
            [](const auto &left, const auto &right) {
              return std::tie(left.originLine, left.originColumn, left.hop,
                              left.useLine, left.useColumn, left.argumentIndex,
                              left.callee) <
                     std::tie(right.originLine, right.originColumn, right.hop,
                              right.useLine, right.useColumn,
                              right.argumentIndex, right.callee);
            });
  lastTrace = std::move(trace);
  lastProvenance = std::move(provenance);
}

const std::vector<BorrowChecker::BorrowTraceEvent> &
BorrowChecker::getLastTrace() {
  return lastTrace;
}

const std::vector<BorrowChecker::BorrowProvenanceEvent> &
BorrowChecker::getLastProvenance() {
  return lastProvenance;
}
