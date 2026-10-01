#include "ASTIndexExpr.h"
#include "ASTVisitor.h"

ASTIndexExpr::ASTIndexExpr(std::shared_ptr<ASTExpr> BASE,
                           std::shared_ptr<ASTExpr> INDEX)
    : BASE(std::move(BASE)), INDEX(std::move(INDEX)) {}

ASTExpr *ASTIndexExpr::getBase() const { return BASE.get(); }

ASTExpr *ASTIndexExpr::getIndex() const { return INDEX.get(); }

void ASTIndexExpr::accept(ASTVisitor *visitor) {
  if (visitor->visit(this)) {
    getBase()->accept(visitor);
    getIndex()->accept(visitor);
  }
  visitor->endVisit(this);
}

std::ostream &ASTIndexExpr::print(std::ostream &out) const {
  out << *getBase() << "[" << *getIndex() << "]";
  return out;
}

std::vector<std::shared_ptr<ASTNode>> ASTIndexExpr::getChildren() {
  std::vector<std::shared_ptr<ASTNode>> children;
  children.push_back(BASE);
  children.push_back(INDEX);
  return children;
}
