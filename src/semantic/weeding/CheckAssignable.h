#pragma once

#include "ASTVisitor.h"

/*! \class CheckAssignable
 *  \brief Check assignment targets and borrow targets.
 *
 * An assignment targets a variable or dereference. An index is not an
 * assignment target, but it can be borrowed when its base ultimately names a
 * variable or dereferenced location.
 *
 * The "&E" expression requires a borrowable target: a variable or a qualifying
 * index. Other expressions such as literals, slices, and lengths are rejected.
 *
 * This weeding pass checks target shape and throws a SemanticError on failure.
 */
class CheckAssignable : public ASTVisitor {
public:
  CheckAssignable() = default;
  static void check(ASTProgram *p);
  virtual void endVisit(ASTAssignStmt *element) override;
  virtual void endVisit(ASTBorrowExpr *element) override;
};
