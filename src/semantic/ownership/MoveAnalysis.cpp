#include "ASTSumCtorExpr.h"
#include "MoveAnalysis.h"
#include "RuleToggles.h"
#include "../SemanticLogging.h"

#include "ASTAssignStmt.h"
#include "ASTAllocExpr.h"
#include "ASTBorrowExpr.h"
#include "ASTBlockStmt.h"
#include "ASTCaseArm.h"
#include "ASTCaseStmt.h"
#include "ASTCtorPattern.h"
#include "ASTSumTypeDecl.h"
#include "ASTSumVariant.h"
#include "ASTWildcardPattern.h"
#include "ASTDeRefExpr.h"
#include "ASTErrorStmt.h"
#include "ASTFunction.h"
#include "ASTFunAppExpr.h"
#include "ASTIfStmt.h"
#include "ASTIndexExpr.h"
#include "ASTLambdaExpr.h"
#include "ASTVisitor.h"
#include "ASTOutputStmt.h"
#include "ASTProgram.h"
#include "ASTRangeForStmt.h"
#include "ASTReturnStmt.h"
#include "ASTSeqLitExpr.h"
#include "ASTSeqForStmt.h"
#include "ASTVariableExpr.h"
#include "ASTWhileStmt.h"
#include "SemanticError.h"

#include <algorithm>
#include <optional>
#include <set>
#include <sstream>

std::vector<MoveAnalysis::MoveTraceEvent> MoveAnalysis::lastTrace;

// ---------------------------------------------------------------------------
// Constructor: run analysis over every function.
// ---------------------------------------------------------------------------

MoveAnalysis::MoveAnalysis(ASTProgram *ast, SymbolTable *sym,
                           OwnershipClassifier *oc,
                           FunctionEffectSummaries *effects)
  : sym(sym), classifier(oc), functionEffects(effects) {
  SEMANTIC_LOG(1, "move-analysis") << "start";
  for (auto *f : ast->getFunctions()) {
    analyzeFunction(f);
  }
  lastTrace = trace;
  SEMANTIC_LOG(1, "move-analysis")
      << "complete events=" << trace.size();
}

const std::vector<MoveAnalysis::MoveTraceEvent> &MoveAnalysis::getLastTrace() {
  return lastTrace;
}

// ---------------------------------------------------------------------------
// Per-function analysis
// ---------------------------------------------------------------------------

const char *MoveAnalysis::siteKindName(DestructionPlan::SiteKind kind) {
  switch (kind) {
  case DestructionPlan::SiteKind::AtExit:
    return "at exit";
  case DestructionPlan::SiteKind::AtArmEnd:
    return "end of arm";
  case DestructionPlan::SiteKind::FreeAfterUse:
    return "free after use";
  case DestructionPlan::SiteKind::MatchBox:
    return "match box";
  case DestructionPlan::SiteKind::DiscardedPayload:
    return "discarded payload";
  }
  return "?"; // LCOV_EXCL_LINE
}

namespace {
const char *siteReason(MoveAnalysis::DestructionPlan::SiteKind kind) {
  using Kind = MoveAnalysis::DestructionPlan::SiteKind;
  switch (kind) {
  case Kind::AtExit:
    return "still Owned at the return";
  case Kind::AtArmEnd:
    return "binder still Owned at the end of the arm";
  case Kind::FreeAfterUse:
    return "owning result of a call or alloc, never bound";
  case Kind::MatchBox:
    return "consumed by the match; freed after the arm";
  case Kind::DiscardedPayload:
    return "dropped by _; destroyed when the arm is taken";
  }
  return "?"; // LCOV_EXCL_LINE
}

// FreeAfterUse and MatchBox are one call to free; the rest destroy by type.
const char *siteLabel(MoveAnalysis::DestructionPlan::SiteKind kind) {
  using Kind = MoveAnalysis::DestructionPlan::SiteKind;
  return (kind == Kind::FreeAfterUse || kind == Kind::MatchBox) ? "free"
                                                                 : "destroy";
}

std::string render(const ASTNode *node) {
  std::ostringstream oss;
  oss << *node;
  return oss.str();
}
} // namespace

void MoveAnalysis::recordSite(DestructionPlan::SiteKind kind, int line,
                              int column, std::string what) {
  plan.sites.push_back({kind, currentFunction, line, column, what});
  trace.push_back({siteKindName(kind), what, line, siteReason(kind),
                   siteLabel(kind), column});
}

void MoveAnalysis::analyzeFunction(ASTFunction *f) {
  currentFuncDecl = f->getDecl();
  currentFunction = f;

  // Initial state: Own locals start uninitialized (no entry in the map). An
  // owned formal is owned by the callee (the caller moved it in by value), so
  // it starts Owned and is subject to the same checks as a local.
  StateMap state;
  for (auto *param : f->getFormals()) {
    if (classifier->classify(param) == OwnershipClass::Own) {
      state[param] = OwnershipState::Owned;
    }
  }

  // Analyse each statement in the function body.
  for (auto *stmt : f->getStmts()) {
    state = analyzeStmt(stmt, std::move(state));
  }

  // Whatever is still Owned at the exit is destroyed there, in name order.
  std::vector<ASTDeclNode *> owned;
  for (auto &[decl, s] : state) {
    if (s == OwnershipState::Owned) {
      owned.push_back(decl);
    }
  }
  std::sort(owned.begin(), owned.end(), [](ASTDeclNode *a, ASTDeclNode *b) {
    return a->getName() < b->getName();
  });
  // The destroys go before the function's final return.
  auto stmts = f->getStmts();
  ASTStmt *ret = stmts.empty() ? nullptr : stmts.back();
  for (auto *decl : owned) {
    recordSite(DestructionPlan::SiteKind::AtExit,
               ret != nullptr ? ret->getLine() : f->getLine(),
               ret != nullptr ? ret->getColumn() : f->getColumn(),
               decl->getName());
  }
  plan.atExit.push_back({f, std::move(owned)});

  // Each lambda in f runs when it is called, not where it is written, so its
  // body is checked separately (evalExpr skips it).
  struct Lambdas : public ASTVisitor {
    std::vector<ASTLambdaExpr *> found;
    bool visit(ASTLambdaExpr *element) override {
      found.push_back(element);
      return true;
    }
  } lambdas;
  f->accept(&lambdas);
  for (auto *lambda : lambdas.found) {
    analyzeLambda(lambda);
  }
}

void MoveAnalysis::analyzeLambda(ASTLambdaExpr *lambda) {
  StateMap state;
  lambdaParams.clear();
  for (auto *param : lambda->getParams()) {
    lambdaParams[param->getName()] = param;
    if (classifier->classify(param) == OwnershipClass::Own) {
      state[param] = OwnershipState::Owned;
    }
  }
  // A parameter whose type a call of the enclosing function still decides
  // (a lambda made by a generic factory) may be an owner at some instance,
  // and nothing judges that instance later: allow it one use, which is all
  // an owner allows. Uses under `&` only borrow it.
  struct Uses : public ASTVisitor {
    SymbolTable *sym = nullptr;
    std::map<ASTDeclNode *, int> counts;
    bool visit(ASTBorrowExpr *) override { return false; }
    void endVisit(ASTVariableExpr *element) override {
      counts[sym->resolve(element)]++;
    }
  } uses;
  uses.sym = sym;
  lambda->getBody()->accept(&uses);
  for (auto *param : lambda->getParams()) {
    if (uses.counts[param] > 1 &&
        classifier->decidedByCalls(param, currentFuncDecl)) {
      std::ostringstream oss;
      oss << "Ownership error on line " << lambda->getLine()
          << ": lambda parameter '" << param->getName()
          << "' has a generic type and is used more than once, so at an "
             "owned argument the second use would be a use after move; use it "
             "once, or borrow it";
      RuleToggles::reject("use-after-move", oss.str());
    }
  }

  // The body is the lambda's result: an owned parameter it names is returned.
  auto *body = lambda->getBody();
  auto *bodyVar = dynamic_cast<ASTVariableExpr *>(body);
  ASTDeclNode *decl = bodyVar ? resolveVar(bodyVar->getName()) : nullptr;
  if (decl != nullptr && classifier->classify(decl) == OwnershipClass::Own) {
    consumeVar(bodyVar, decl, state, "ownership moved by return", "return");
  } else {
    evalExpr(body, state);
  }

  // D4: an owned parameter the body did not move on (return it, pass it by
  // value, or place it in a literal or constructor) is released by the
  // lambda when it returns (D3-R27). Record it so code generation frees it.
  std::vector<ASTDeclNode *> stillOwned;
  for (auto *param : lambda->getParams()) {
    auto it = state.find(param);
    if (it != state.end() && it->second == OwnershipState::Owned) {
      stillOwned.push_back(param);
    }
  }
  plan.lambdaAtExit[lambda] = stillOwned;
  lambdaParams.clear();
}

// ---------------------------------------------------------------------------
// Statement transfer function
// ---------------------------------------------------------------------------

MoveAnalysis::StateMap MoveAnalysis::analyzeStmt(ASTStmt *stmt, StateMap state) {
  movedInStmt.clear();

  // Assignment
  if (auto *assign = dynamic_cast<ASTAssignStmt *>(stmt)) {
    return analyzeAssign(assign, std::move(state));
  }

  // Block: sequential composition
  if (auto *block = dynamic_cast<ASTBlockStmt *>(stmt)) {
    for (auto *s : block->getStmts()) {
      state = analyzeStmt(s, std::move(state));
    }
    return state;
  }

  // If statement: both branches start from the state after the condition and
  // must agree, at the join, on which Own variables are Owned.
  if (auto *ifStmt = dynamic_cast<ASTIfStmt *>(stmt)) {
    evalExpr(ifStmt->getCondition(), state);
    auto thenState = analyzeStmt(ifStmt->getThen(), state);
    StateMap elseState =
        (ifStmt->getElse() != nullptr)
            ? analyzeStmt(ifStmt->getElse(), state)
            : state; // implicit else: state unchanged
    return joinStates({thenState, elseState});
  }

  // While loop: the condition runs once more than the body, so neither may
  // change any Own variable's state.
  if (auto *whileStmt = dynamic_cast<ASTWhileStmt *>(stmt)) {
    StateMap condState = state;
    evalExpr(whileStmt->getCondition(), condState);
    if (condState != state) {
      std::ostringstream oss;
      oss << "move in while-loop condition on line " << whileStmt->getLine();
      RuleToggles::reject("loop-condition", oss.str());
    }
    auto bodyState = analyzeStmt(whileStmt->getBody(), state);
    assertLoopInvariant(state, bodyState, whileStmt->getLine(), "while");
    return state;
  }

  // Range for: the bounds and step are ints, evaluated once; the body follows
  // the while rule.
  if (auto *rangeFor = dynamic_cast<ASTRangeForStmt *>(stmt)) {
    evalExpr(rangeFor->getLow(), state);
    evalExpr(rangeFor->getHigh(), state);
    if (rangeFor->getStep() != nullptr) {
      evalExpr(rangeFor->getStep(), state);
    }
    auto bodyState = analyzeStmt(rangeFor->getBody(), state);
    assertLoopInvariant(state, bodyState, rangeFor->getLine(), "for");
    return state;
  }

  // Sequence for: `&s` borrows s for the whole loop, so the body may not move
  // it (D3-R17); otherwise the body follows the while rule. The binder is
  // Copy (an element copy or a borrow), so it has no state of its own.
  if (auto *seqFor = dynamic_cast<ASTSeqForStmt *>(stmt)) {
    evalExpr(seqFor->getSequence(), state);
    std::set<ASTDeclNode *> borrowed;
    collectBorrowedOwners(seqFor->getSequence(), borrowed);
    loopBorrows.push_back({seqFor, std::move(borrowed)});
    auto bodyState = analyzeStmt(seqFor->getBody(), state);
    loopBorrows.pop_back();
    assertLoopInvariant(state, bodyState, seqFor->getLine(), "for");
    return state;
  }

  // Return: evaluate the expression; a directly returned Own variable moves.
  if (auto *retStmt = dynamic_cast<ASTReturnStmt *>(stmt)) {
    auto *retVar = dynamic_cast<ASTVariableExpr *>(retStmt->getArg());
    ASTDeclNode *decl = retVar ? resolveVar(retVar->getName()) : nullptr;
    if (decl && classifier->classify(decl) == OwnershipClass::Own) {
      consumeVar(retVar, decl, state, "ownership moved by return", "return");
    } else {
      evalExpr(retStmt->getArg(), state);
    }
    return state;
  }

  // Output / Error: evaluate, no ownership state change of their own
  if (auto *outputStmt = dynamic_cast<ASTOutputStmt *>(stmt)) {
    evalExpr(outputStmt->getArg(), state);
    return state;
  }
  if (auto *errorStmt = dynamic_cast<ASTErrorStmt *>(stmt)) {
    evalExpr(errorStmt->getArg(), state);
    return state;
  }

  // Case statement: pattern-match on sum type
  if (auto *caseStmt = dynamic_cast<ASTCaseStmt *>(stmt)) {
    // Matching an owned by-value scrutinee consumes it: its payloads are moved
    // out into the arm bindings and its box is freed by the match. A borrowed
    // scrutinee (`case *p`) is not consumed.
    auto *scrutVar =
        dynamic_cast<ASTVariableExpr *>(caseStmt->getCaseExpr());
    ASTDeclNode *scrutDecl =
        scrutVar ? resolveVar(scrutVar->getName()) : nullptr;
    if (scrutDecl && classifier->classify(scrutDecl) == OwnershipClass::Own) {
      consumeVar(scrutVar, scrutDecl, state, "ownership consumed by case",
                 "case-scrutinee");
    } else {
      evalExpr(caseStmt->getCaseExpr(), state);
    }
    bool byValue =
        dynamic_cast<ASTDeRefExpr *>(caseStmt->getCaseExpr()) == nullptr;
    if (byValue) {
      plan.consumingMatches.insert(caseStmt);
      recordSite(DestructionPlan::SiteKind::MatchBox, caseStmt->getLine(),
                 caseStmt->getColumn(),
                 "case " + render(caseStmt->getCaseExpr()));
      for (auto *arm : caseStmt->getArms()) {
        std::vector<ASTDeclNode *> params;
        if (auto *owner = sym->getConstructorOwner(arm->getTag())) {
          for (auto *variant : owner->getVariants()) {
            if (variant->getTag() == arm->getTag()) {
              params = variant->getParams();
            }
          }
        }
        auto patterns = arm->getPatterns();
        for (std::size_t i = 0; i < patterns.size(); ++i) {
          collectDiscardedPayloads(patterns[i],
                                   i < params.size() ? params[i] : nullptr,
                                   arm->getTag(), i + 1, arm);
        }
      }
    }
    std::vector<StateMap> armStates;
    for (auto *arm : caseStmt->getArms()) {
      armStates.push_back(analyzeArm(arm, byValue, state));
    }
    if (armStates.empty()) {
      return state; // LCOV_EXCL_LINE -- the parser requires at least one arm
    }
    return joinStates(armStates);
  }

  // Unknown statement type: no ownership state change.
  return state;
}

// ---------------------------------------------------------------------------
// Case arms: owned binders of a by-value match are arm-scoped owners
// ---------------------------------------------------------------------------

std::vector<ASTDeclNode *>
MoveAnalysis::ownedBinders(ASTCaseArm *arm, bool byValue) const {
  std::vector<ASTDeclNode *> binders;
  if (!byValue) {
    return binders; // `case *p` binders are aliases, owned by the scrutinee
  }
  for (auto *binding : arm->getBindings()) {
    if (classifier->classify(binding) == OwnershipClass::Own) {
      binders.push_back(binding);
    }
  }
  return binders;
}

MoveAnalysis::StateMap MoveAnalysis::analyzeArm(ASTCaseArm *arm, bool byValue,
                                                StateMap state) {
  // Uses of a binder resolve by name to the function's declaration of that
  // name, so the binder's state is kept under that declaration for the arm and
  // the previous entry (an enclosing binder or local of the same name) is
  // restored when the arm ends.
  std::vector<std::pair<ASTDeclNode *, std::optional<OwnershipState>>> saved;
  auto binders = ownedBinders(arm, byValue);
  for (auto *binder : binders) {
    ASTDeclNode *key = resolveVar(binder->getName());
    if (key == nullptr) {
      key = binder; // LCOV_EXCL_LINE -- every binding is registered by name
    }
    auto it = state.find(key);
    saved.push_back({key, it != state.end()
                              ? std::optional<OwnershipState>(it->second)
                              : std::nullopt});
    state[key] = OwnershipState::Owned;
    trace.push_back({"own", binder->getName(), arm->getLine(),
                     "ownership received from the matched payload"});
  }
  state = analyzeStmt(arm->getBody(), std::move(state));
  // A binder goes out of scope at the end of its arm: if it is still Owned it
  // is destroyed there, and it takes no part in the join. The destroy names
  // the arm's own binding, whose storage and type code generation has in scope.
  std::vector<ASTDeclNode *> owned;
  for (std::size_t i = 0; i < binders.size(); ++i) {
    auto it = state.find(saved[i].first);
    if (it != state.end() && it->second == OwnershipState::Owned) {
      owned.push_back(binders[i]);
    }
  }
  if (!owned.empty()) {
    for (auto *binder : owned) {
      recordSite(DestructionPlan::SiteKind::AtArmEnd, arm->getLine(),
                 arm->getColumn(), binder->getName());
    }
    plan.atArmEnd.push_back({arm, std::move(owned)});
  }
  for (auto &[key, previous] : saved) {
    if (previous.has_value()) {
      state[key] = *previous;
    } else {
      state.erase(key);
    }
  }
  return state;
}

// ---------------------------------------------------------------------------
// Assignment transfer function
// ---------------------------------------------------------------------------

MoveAnalysis::StateMap MoveAnalysis::analyzeAssign(ASTAssignStmt *stmt,
                                                    StateMap state) {
  ASTExpr *lhs = stmt->getLHS();
  ASTExpr *rhs = stmt->getRHS();

  // Code generation evaluates a `*e = v` target before the right-hand side,
  // so its operand is a use that comes first: a moved owning pointer cannot
  // be written through, and a move in the target is seen by the right side.
  auto *lhsDeref = dynamic_cast<ASTDeRefExpr *>(lhs);
  if (lhsDeref != nullptr) {
    evalExpr(lhsDeref->getPtr(), state);
    noteUnboundReference(lhsDeref);
  }

  auto *rhsVar = dynamic_cast<ASTVariableExpr *>(rhs);
  ASTDeclNode *rhsDecl = rhsVar ? resolveVar(rhsVar->getName()) : nullptr;
  bool rhsIsOwn =
      rhsDecl && classifier->classify(rhsDecl) == OwnershipClass::Own;

  if (rhsIsOwn) {
    // A direct Own variable on the right is a move.
    auto rhsIt = state.find(rhsDecl);
    if (rhsIt != state.end() && rhsIt->second == OwnershipState::Moved) {
      std::ostringstream oss;
      oss << "variable '" << rhsVar->getName()
          << "' moved more than once on line " << stmt->getLine();
      RuleToggles::reject("use-after-move", oss.str());
    }
    checkNotLoopBorrowed(rhsVar, rhsDecl);
    state[rhsDecl] = OwnershipState::Moved;
    trace.push_back({"move", rhsVar->getName(), stmt->getLine(),
                     "ownership moved from RHS variable"});
    SEMANTIC_LOG(2, "move-analysis")
      << "line=" << stmt->getLine() << " event=move variable="
      << rhsVar->getName() << " reason=rhs-variable";
  } else {
    evalExpr(rhs, state);
  }

  // Determine if the LHS is a direct Own variable reference.
  auto *lhsVar = dynamic_cast<ASTVariableExpr *>(lhs);
  if (lhsVar == nullptr) {
    return state; // `*e = v`: the target was evaluated above
  }
  ASTDeclNode *lhsDecl = resolveVar(lhsVar->getName());
  bool lhsIsOwn =
      lhsDecl && classifier->classify(lhsDecl) == OwnershipClass::Own;

  bool rhsIsBorrowExpr = dynamic_cast<ASTBorrowExpr *>(rhs) != nullptr;

  if (lhsIsOwn) {
    if (rhsIsBorrowExpr) {
      // Borrow expressions do not transfer heap ownership to the destination.
      state.erase(lhsDecl);
      return state;
    }

    // Trust the solved type: an owning-typed binding receives ownership here.
    auto lhsIt = state.find(lhsDecl);
    if (lhsIt != state.end() && lhsIt->second == OwnershipState::Owned) {
      // Assign-over-live-own: hard error.
      std::ostringstream oss;
      oss << "variable '" << lhsVar->getName()
          << "' assigned while still owned on line " << stmt->getLine()
          << " — free or move first";
      RuleToggles::reject("assign-over-live", oss.str());
    }
    // LHS becomes Owned.
    state[lhsDecl] = OwnershipState::Owned;
    trace.push_back({"own", lhsVar->getName(), stmt->getLine(),
                     rhsIsOwn ? "ownership received via move"
                              : "ownership established by assignment"});
    SEMANTIC_LOG(2, "move-analysis")
      << "line=" << stmt->getLine() << " event=own variable="
      << lhsVar->getName();
  }

  return state;
}

// ---------------------------------------------------------------------------
// Expressions, in evaluation order
// ---------------------------------------------------------------------------

void MoveAnalysis::evalExpr(ASTNode *node, StateMap &state) {
  if (node == nullptr) {
    return;
  }

  if (auto *varExpr = dynamic_cast<ASTVariableExpr *>(node)) {
    checkUse(varExpr, state);
    return;
  }

  if (auto *call = dynamic_cast<ASTFunAppExpr *>(node)) {
    evalExpr(call->getFunction(), state);

    // Which actuals this call consumes was decided once, from solved types
    // and callee summaries (FunctionEffectSummaries::callEffect).
    const FunctionEffectSummaries::CallEffect *effect =
        functionEffects != nullptr ? functionEffects->callEffect(call) : nullptr;
    auto actuals = call->getActuals();

    // A borrow in any actual is live until the call returns, so no actual of
    // the same call may consume the borrowed owner.
    std::set<ASTDeclNode *> borrowed;
    for (auto *actual : actuals) {
      collectBorrowedOwners(actual, borrowed);
    }
    heldBorrows.push_back({call, std::move(borrowed)});

    for (std::size_t i = 0; i < actuals.size(); ++i) {
      bool consumes = effect != nullptr && i < effect->consumes.size() &&
                      effect->consumes[i];
      auto *argVar = dynamic_cast<ASTVariableExpr *>(actuals[i]);
      ASTDeclNode *decl = argVar ? resolveVar(argVar->getName()) : nullptr;
      if (consumes && decl != nullptr &&
          classifier->classify(decl) == OwnershipClass::Own) {
        consumeVar(argVar, decl, state,
                   "ownership moved via function argument", "function-argument");
      } else {
        // A temporary (the callee owns it) or a non-consuming actual.
        evalExpr(actuals[i], state);
      }
    }
    heldBorrows.pop_back();
    return;
  }

  if (auto *deref = dynamic_cast<ASTDeRefExpr *>(node)) {
    evalExpr(deref->getPtr(), state);
    noteUnboundReference(deref);
    return;
  }

  // Evaluating a lambda only makes a function value: its body runs when it
  // is called, on its own parameters, and what it captures is Copy (D3-R28).
  if (dynamic_cast<ASTLambdaExpr *>(node) != nullptr) {
    return;
  }

  // A constructor payload takes ownership of an Own variable: the box owns it
  // from here on, so the variable is moved exactly as if it were passed to a
  // consuming call. A sequence literal's elements are moved the same way: the
  // sequence owns them from here on (D3-R5).
  auto *ctor = dynamic_cast<ASTSumCtorExpr *>(node);
  auto *literal = dynamic_cast<ASTSeqLitExpr *>(node);
  if (ctor != nullptr || literal != nullptr) {
    bool isLiteral = literal != nullptr;
    auto ownedSlots = isLiteral ? literal->getElements() : ctor->getArgs();
    for (auto *payload : ownedSlots) {
      auto *payloadVar = dynamic_cast<ASTVariableExpr *>(payload);
      ASTDeclNode *decl =
          payloadVar ? resolveVar(payloadVar->getName()) : nullptr;
      if (decl != nullptr && classifier->classify(decl) == OwnershipClass::Own) {
        consumeVar(payloadVar, decl, state,
                   isLiteral ? "ownership moved into sequence literal"
                             : "ownership moved into constructor payload",
                   isLiteral ? "sequence-element" : "constructor-payload");
      } else {
        evalExpr(payload, state);
      }
    }
    return;
  }

  for (auto &child : node->getChildren()) {
    evalExpr(child.get(), state);
  }
}

void MoveAnalysis::checkUse(ASTVariableExpr *varExpr,
                            const StateMap &state) const {
  ASTDeclNode *decl = resolveVar(varExpr->getName());
  if (decl && classifier->classify(decl) == OwnershipClass::Own) {
    auto it = state.find(decl);
    if (it != state.end() && it->second == OwnershipState::Moved) {
      std::ostringstream oss;
      oss << "variable '" << varExpr->getName()
          << "' used after move on line " << varExpr->getLine();
      RuleToggles::reject("use-after-move", oss.str());
    }
  }
}

void MoveAnalysis::consumeVar(ASTVariableExpr *varExpr, ASTDeclNode *decl,
                              StateMap &state, const char *reason,
                              const char *logReason) {
  auto it = state.find(decl);
  if (it != state.end() && it->second == OwnershipState::Moved) {
    std::ostringstream oss;
    oss << "variable '" << varExpr->getName() << "' "
        << (movedInStmt.count(decl) > 0 ? "moved more than once"
                                        : "used after move")
        << " on line " << varExpr->getLine();
    RuleToggles::reject("use-after-move", oss.str());
  }
  for (const auto &[call, owners] : heldBorrows) {
    if (owners.count(decl) > 0) {
      std::ostringstream oss;
      oss << "Ownership error on line " << varExpr->getLine() << ": variable '"
          << varExpr->getName() << "' is moved while the call " << *call
          << " borrows it; a borrowed owner must stay alive until the call "
             "returns";
      RuleToggles::reject("call-held-borrow", oss.str());
    }
  }
  checkNotLoopBorrowed(varExpr, decl);
  state[decl] = OwnershipState::Moved;
  movedInStmt.insert(decl);
  trace.push_back({"move", varExpr->getName(), varExpr->getLine(), reason});
  SEMANTIC_LOG(2, "move-analysis")
      << "line=" << varExpr->getLine() << " event=move variable="
      << varExpr->getName() << " reason=" << logReason;
}

void MoveAnalysis::checkNotLoopBorrowed(ASTVariableExpr *varExpr,
                                        ASTDeclNode *decl) const {
  for (const auto &[loop, owners] : loopBorrows) {
    if (owners.count(decl) > 0) {
      std::ostringstream oss;
      oss << "Ownership error on line " << varExpr->getLine() << ": variable '"
          << varExpr->getName() << "' is moved while the loop borrows it (for "
          << "on line " << loop->getLine()
          << "); a walked sequence must stay alive until the loop ends";
      RuleToggles::reject("loop-held-borrow", oss.str());
    }
  }
}

void MoveAnalysis::noteUnboundReference(ASTDeRefExpr *deref) {
  auto *operand = deref->getPtr();
  if ((dynamic_cast<ASTFunAppExpr *>(operand) != nullptr ||
       dynamic_cast<ASTAllocExpr *>(operand) != nullptr) &&
      classifier->classifyValue(operand) == OwnershipClass::Own &&
      RuleToggles::enabled("free-unbound-reference")) {
    // The referent of an owning reference is always Copy, so once it is read
    // or written nothing refers to the allocation.
    if (plan.freeAfterUse.insert(deref).second) {
      recordSite(DestructionPlan::SiteKind::FreeAfterUse, deref->getLine(),
                 deref->getColumn(), "*" + render(operand));
    }
  }
}

void MoveAnalysis::collectDiscardedPayloads(ASTPattern *pat,
                                           ASTDeclNode *payload,
                                           const std::string &tag,
                                           std::size_t index, ASTCaseArm *arm) {
  if (dynamic_cast<ASTWildcardPattern *>(pat) != nullptr) {
    if (payload != nullptr &&
        classifier->classify(payload) == OwnershipClass::Own) {
      plan.discardedPayloads.insert(pat);
      recordSite(DestructionPlan::SiteKind::DiscardedPayload, arm->getLine(),
                 arm->getColumn(), tag + " payload " + std::to_string(index));
    }
    return;
  }
  if (auto *ctor = dynamic_cast<ASTCtorPattern *>(pat)) {
    std::vector<ASTDeclNode *> params;
    if (auto *owner = sym->getConstructorOwner(ctor->getTag())) {
      for (auto *variant : owner->getVariants()) {
        if (variant->getTag() == ctor->getTag()) {
          params = variant->getParams();
        }
      }
    }
    auto subs = ctor->getSubPatterns();
    for (std::size_t i = 0; i < subs.size(); ++i) {
      collectDiscardedPayloads(subs[i], i < params.size() ? params[i] : nullptr,
                               ctor->getTag(), i + 1, arm);
    }
  }
}

void MoveAnalysis::collectBorrowedOwners(ASTNode *node,
                                         std::set<ASTDeclNode *> &owners) const {
  if (node == nullptr) {
    return;
  }
  if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(node)) {
    // `&s[i]` (or `&s[i][j]`) borrows the whole sequence s (D3-R8).
    ASTExpr *borrowed = borrow->getVar();
    while (auto *index = dynamic_cast<ASTIndexExpr *>(borrowed)) {
      borrowed = index->getBase();
    }
    if (auto *var = dynamic_cast<ASTVariableExpr *>(borrowed)) {
      if (auto *decl = resolveVar(var->getName())) {
        owners.insert(decl);
      }
    }
  }
  for (auto &child : node->getChildren()) {
    collectBorrowedOwners(child.get(), owners);
  }
}

// ---------------------------------------------------------------------------
// Variable name resolver
// ---------------------------------------------------------------------------

ASTDeclNode *MoveAnalysis::resolveVar(const std::string &name) const {
  // Inside a lambda body its parameters come first.
  auto param = lambdaParams.find(name);
  if (param != lambdaParams.end()) {
    return param->second;
  }
  // Try local (parameter or var-declared) first.
  if (currentFuncDecl) {
    auto *local = sym->getLocal(name, currentFuncDecl);
    if (local)
      return local;
  }
  // Fall back to global function name.
  return sym->getFunction(name);
}

// ---------------------------------------------------------------------------
// Joins and loops
// ---------------------------------------------------------------------------

MoveAnalysis::StateMap
MoveAnalysis::joinStates(const std::vector<StateMap> &branches) {
  // A variable is Owned after the join only if it is Owned on every branch.
  // Destruction is decided statically, so it may not be Owned on some
  // branches and not others. Not Owned (never assigned, or Moved) on every
  // branch is fine: there is nothing to free either way.
  std::set<ASTDeclNode *> vars;
  for (const auto &branch : branches) {
    for (const auto &[decl, _] : branch) {
      vars.insert(decl);
    }
  }
  StateMap joined;
  for (auto *decl : vars) {
    std::size_t owned = 0;
    bool moved = false;
    for (const auto &branch : branches) {
      auto it = branch.find(decl);
      if (it == branch.end()) {
        continue;
      }
      if (it->second == OwnershipState::Owned) {
        ++owned;
      } else {
        moved = true;
      }
    }
    if (owned == branches.size()) {
      joined[decl] = OwnershipState::Owned;
      continue;
    }
    if (owned > 0) {
      std::ostringstream oss;
      oss << "ownership state disagreement at control-flow join for "
             "an Own variable: ";
      if (moved) {
        oss << "one path leaves it Moved and the other leaves it Owned";
      } else {
        oss << "variable '" << decl->getName()
            << "' is assigned on one path and not on another; initialize it "
               "on every path";
      }
      RuleToggles::reject("join-agreement", oss.str());
    }
    if (moved) {
      joined[decl] = OwnershipState::Moved;
    }
  }
  return joined;
}

void MoveAnalysis::assertLoopInvariant(const StateMap &preState,
                                       const StateMap &bodyState, int line,
                                       const char *loop) {
  auto lookup = [](const StateMap &m, ASTDeclNode *d) {
    auto it = m.find(d);
    return it != m.end() && it->second == OwnershipState::Owned;
  };
  std::set<ASTDeclNode *> vars;
  for (const auto &[decl, _] : preState) vars.insert(decl);
  for (const auto &[decl, _] : bodyState) vars.insert(decl);
  // Report a move out of the loop before an owner left at the end of an
  // iteration: vars is ordered by address, so a single pass would pick
  // between the two arbitrarily when a body does both.
  for (auto *decl : vars) {
    if (lookup(preState, decl) && !lookup(bodyState, decl)) {
      std::ostringstream oss;
      oss << "move inside " << loop << "-loop body on line " << line;
      RuleToggles::reject("loop-body-invariant", oss.str());
    }
  }
  for (auto *decl : vars) {
    if (!lookup(preState, decl) && lookup(bodyState, decl)) {
      std::ostringstream oss;
      oss << "variable '" << decl->getName()
          << "' is still owned at the end of a " << loop
          << "-loop iteration on line " << line
          << "; move it on or free it within the iteration";
      RuleToggles::reject("loop-body-invariant", oss.str());
    }
  }
}
