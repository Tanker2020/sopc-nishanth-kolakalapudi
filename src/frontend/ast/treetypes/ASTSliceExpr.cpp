#include "ASTSliceExpr.h"
#include "ASTVisitor.h"

ASTSliceExpr::ASTSliceExpr(std::shared_ptr<ASTExpr> BASE,
                           std::shared_ptr<ASTExpr> START,
                           std::shared_ptr<ASTExpr> END)
    : BASE(std::move(BASE)), START(std::move(START)), END(std::move(END)) {}

ASTExpr *ASTSliceExpr::getBase() const { return BASE.get(); }

ASTExpr *ASTSliceExpr::getStart() const { return START.get(); }

ASTExpr *ASTSliceExpr::getEnd() const { return END.get(); }

void ASTSliceExpr::accept(ASTVisitor *visitor) {
  if (visitor->visit(this)) {
    getBase()->accept(visitor);
    if (getStart() != nullptr)
      getStart()->accept(visitor);
    if (getEnd() != nullptr)
      getEnd()->accept(visitor);
  }
  visitor->endVisit(this);
}

std::ostream &ASTSliceExpr::print(std::ostream &out) const {
  out << *getBase() << "[";
  if (getStart() != nullptr)
    out << *getStart();
  out << ":";
  if (getEnd() != nullptr)
    out << *getEnd();
  out << "]";
  return out;
}

// Absent bounds are left out, so s[:] has one child.
std::vector<std::shared_ptr<ASTNode>> ASTSliceExpr::getChildren() {
  std::vector<std::shared_ptr<ASTNode>> children;
  children.push_back(BASE);
  if (START != nullptr)
    children.push_back(START);
  if (END != nullptr)
    children.push_back(END);
  return children;
}
