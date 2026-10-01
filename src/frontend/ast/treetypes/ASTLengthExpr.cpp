#include "ASTLengthExpr.h"
#include "ASTVisitor.h"

ASTLengthExpr::ASTLengthExpr(std::shared_ptr<ASTExpr> OPERAND)
    : OPERAND(std::move(OPERAND)) {}

ASTExpr *ASTLengthExpr::getOperand() const { return OPERAND.get(); }

void ASTLengthExpr::accept(ASTVisitor *visitor) {
  if (visitor->visit(this)) {
    getOperand()->accept(visitor);
  }
  visitor->endVisit(this);
}

std::ostream &ASTLengthExpr::print(std::ostream &out) const {
  out << "#" << *getOperand();
  return out;
}

std::vector<std::shared_ptr<ASTNode>> ASTLengthExpr::getChildren() {
  std::vector<std::shared_ptr<ASTNode>> children;
  children.push_back(OPERAND);
  return children;
}
