#include "CheckAssignable.h"
#include "ASTIndexExpr.h"
#include "PrettyPrinter.h"
#include "SemanticError.h"
#include "../SemanticLogging.h"

#include <sstream>

#include "loguru.hpp"

namespace {

bool isAssignmentTarget(ASTExpr *e) {
  return dynamic_cast<ASTVariableExpr *>(e) != nullptr ||
         dynamic_cast<ASTDeRefExpr *>(e) != nullptr;
}

// An indexed element is borrowable only when its base ultimately names
// existing storage. This does not make the index an assignment target.
bool isIndexBasePlace(ASTExpr *e) {
  if (isAssignmentTarget(e))
    return true;
  if (auto *index = dynamic_cast<ASTIndexExpr *>(e))
    return isIndexBasePlace(index->getBase());
  return false;
}

bool isBorrowTarget(ASTExpr *e) {
  if (dynamic_cast<ASTVariableExpr *>(e))
    return true;
  if (auto *index = dynamic_cast<ASTIndexExpr *>(e))
    return isIndexBasePlace(index->getBase());
  return false;
}

} // namespace

void CheckAssignable::endVisit(ASTAssignStmt *element) {
  SEMANTIC_LOG(3, "assignability") << "assignment=" << *element;

  if (isAssignmentTarget(element->getLHS()))
    return;

  std::ostringstream oss;
  oss << "Assignment error on line " << element->getLine() << ": ";
  oss << *element->getLHS() << " not an l-value\n";
  throw SemanticError(oss.str());
}

void CheckAssignable::endVisit(ASTBorrowExpr *element) {
  SEMANTIC_LOG(3, "assignability") << "borrow=" << *element;

  if (isBorrowTarget(element->getVar()))
    return;

  std::ostringstream oss;
  oss << "Address of error on line " << element->getLine() << ": ";
  oss << *element->getVar() << " not an l-value\n";
  throw SemanticError(oss.str());
}

void CheckAssignable::check(ASTProgram *p) {
  SEMANTIC_LOG(1, "assignability") << "start";
  CheckAssignable visitor;
  p->accept(&visitor);
  SEMANTIC_LOG(1, "assignability") << "complete";
}
