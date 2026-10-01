#include "LocalNameCollector.h"
#include "SemanticError.h"
#include "../SemanticLogging.h"

namespace {

// "Symbol error line L in column C: <what>", located at `at`.
SemanticError symbolError(ASTNode *at, const std::string &what) {
  return SemanticError("Symbol error line " + std::to_string(at->getLine()) +
                       " in column " + std::to_string(at->getColumn()) + ": " +
                       what + "\n");
}

} // namespace

LocalNameCollector::Result LocalNameCollector::build(
    ASTProgram *p, std::map<std::string, std::pair<ASTDeclNode *, bool>> fMap) {
  LocalNameCollector visitor(fMap);
  p->accept(&visitor);
  return std::move(visitor.result);
}

/*
 * The body is walked here, between the push and the pop, and false skips the
 * default traversal. The parameters are therefore never visited, so
 * endVisit(ASTDeclNode) never mistakes them for function locals.
 */
bool LocalNameCollector::visit(ASTLambdaExpr *element) {
  std::map<std::string, ASTDeclNode *> scope;
  for (auto *param : element->getParams()) {
    if (!scope.emplace(param->getName(), param).second)
      throw symbolError(param, param->getName() +
                                   " duplicated in lambda parameter list");
  }
  result.lambdaOrder.push_back(element);
  lambdaStack.push_back(std::move(scope));
  element->getBody()->accept(this);
  lambdaStack.pop_back();
  return false;
}

bool LocalNameCollector::visit(ASTFunction *element) {
  curMap.clear();
  caseArmBindingNames.clear();
  funName = element->getName();
  first = true;
  return true;
}

void LocalNameCollector::endVisit(ASTFunction *element) {
  auto decl = element->getDecl();
  SEMANTIC_LOG(2, "symbol-table")
      << "add function=" << decl->getName() << " line=" << decl->getLine()
      << " column=" << decl->getColumn();
  result.locals.emplace(decl, curMap);
}

void LocalNameCollector::endVisit(ASTDeclNode *element) {
  if (first) {
    // first declaration found in visiting a function is the function name which
    // is in the function map so we skip it
    first = false;
  } else {
    if (fMap.count(element->getName()) == 0) {
      if (curMap.count(element->getName()) == 0 ||
          caseArmBindingNames.count(element->getName()) != 0) {
        // Either first occurrence, or a case arm binding being re-bound by
        // a subsequent case arm — silently overwrite.
        SEMANTIC_LOG(2, "symbol-table")
          << "add local=" << element->getName()
          << " line=" << element->getLine()
          << " column=" << element->getColumn();
        curMap[element->getName()] = element;
      } else {
        throw symbolError(element, element->getName() +
                                       " redeclared in function " + funName);
      }
    } else {
      throw symbolError(element,
                        element->getName() + " already declared as function");
    }
  }
}

void LocalNameCollector::endVisit(ASTVariableExpr *element) {
  const auto &name = element->getName();
  for (auto it = lambdaStack.rbegin(); it != lambdaStack.rend(); ++it) {
    auto found = it->find(name);
    if (found != it->end()) {
      result.resolvedUses[element] = found->second;
      return;
    }
  }
  auto local = curMap.find(name);
  if (local != curMap.end()) {
    result.resolvedUses[element] = local->second;
    return;
  }
  auto function = fMap.find(name);
  if (function != fMap.end()) {
    result.resolvedUses[element] = function->second.first;
    return;
  }
  throw symbolError(element, name + " undeclared in function " + funName);
}

// No local may share a function's name (endVisit(ASTDeclNode)), so a binder
// found among the functions cannot also be a local.
void LocalNameCollector::checkLoopBinder(ASTVariableExpr *binder) {
  const auto &name = binder->getName();
  if (fMap.count(name) != 0)
    throw symbolError(binder, name + " is a function, not a loop binder");
}

bool LocalNameCollector::visit(ASTRangeForStmt *element) {
  checkLoopBinder(element->getBinder());
  return true;
}

bool LocalNameCollector::visit(ASTSeqForStmt *element) {
  checkLoopBinder(element->getBinder());
  return true;
}

// ---- Case arm binding scoping ----

bool LocalNameCollector::visit(ASTCaseArm *element) {
  // Register binding names so they may be overwritten by a subsequent arm.
  for (auto b : element->getBindings())
    caseArmBindingNames.insert(b->getName());
  return true;
}

void LocalNameCollector::endVisit(ASTCaseArm *element) {
  // Arm bindings stay in curMap (and thus in localNames) for type inference.
  // The caseArmBindingNames set allows subsequent arms with the same binding
  // name to overwrite without a "redeclared" error.
}
