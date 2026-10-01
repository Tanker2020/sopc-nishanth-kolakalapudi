#include "ASTRangeForStmt.h"
#include "ASTVisitor.h"

ASTRangeForStmt::ASTRangeForStmt(std::shared_ptr<ASTVariableExpr> BINDER,
                                 std::shared_ptr<ASTExpr> LOW,
                                 std::shared_ptr<ASTExpr> HIGH,
                                 std::shared_ptr<ASTExpr> STEP,
                                 std::shared_ptr<ASTStmt> BODY)
    : BINDER(std::move(BINDER)), LOW(std::move(LOW)), HIGH(std::move(HIGH)),
      STEP(std::move(STEP)), BODY(std::move(BODY)) {}

ASTVariableExpr *ASTRangeForStmt::getBinder() const { return BINDER.get(); }

ASTExpr *ASTRangeForStmt::getLow() const { return LOW.get(); }

ASTExpr *ASTRangeForStmt::getHigh() const { return HIGH.get(); }

ASTExpr *ASTRangeForStmt::getStep() const { return STEP.get(); }

ASTStmt *ASTRangeForStmt::getBody() const { return BODY.get(); }

void ASTRangeForStmt::accept(ASTVisitor *visitor) {
  if (visitor->visit(this)) {
    getBinder()->accept(visitor);
    getLow()->accept(visitor);
    getHigh()->accept(visitor);
    if (getStep() != nullptr)
      getStep()->accept(visitor);
    getBody()->accept(visitor);
  }
  visitor->endVisit(this);
}

std::ostream &ASTRangeForStmt::print(std::ostream &out) const {
  out << "for (" << *getBinder() << " : " << *getLow() << " .. " << *getHigh();
  if (getStep() != nullptr)
    out << " by " << *getStep();
  out << ") " << *getBody();
  return out;
}

// An absent step is left out, so a range-for without by has four children.
std::vector<std::shared_ptr<ASTNode>> ASTRangeForStmt::getChildren() {
  std::vector<std::shared_ptr<ASTNode>> children;
  children.push_back(BINDER);
  children.push_back(LOW);
  children.push_back(HIGH);
  if (STEP != nullptr)
    children.push_back(STEP);
  children.push_back(BODY);
  return children;
}
