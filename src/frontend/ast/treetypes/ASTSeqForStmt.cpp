#include "ASTSeqForStmt.h"
#include "ASTVisitor.h"

ASTSeqForStmt::ASTSeqForStmt(std::shared_ptr<ASTVariableExpr> BINDER,
                             std::shared_ptr<ASTExpr> SEQ,
                             std::shared_ptr<ASTStmt> BODY)
    : BINDER(std::move(BINDER)), SEQ(std::move(SEQ)), BODY(std::move(BODY)) {}

ASTVariableExpr *ASTSeqForStmt::getBinder() const { return BINDER.get(); }

ASTExpr *ASTSeqForStmt::getSequence() const { return SEQ.get(); }

ASTStmt *ASTSeqForStmt::getBody() const { return BODY.get(); }

void ASTSeqForStmt::accept(ASTVisitor *visitor) {
  if (visitor->visit(this)) {
    getBinder()->accept(visitor);
    getSequence()->accept(visitor);
    getBody()->accept(visitor);
  }
  visitor->endVisit(this);
}

std::ostream &ASTSeqForStmt::print(std::ostream &out) const {
  out << "for (" << *getBinder() << " : " << *getSequence() << ") "
      << *getBody();
  return out;
}

std::vector<std::shared_ptr<ASTNode>> ASTSeqForStmt::getChildren() {
  std::vector<std::shared_ptr<ASTNode>> children;
  children.push_back(BINDER);
  children.push_back(SEQ);
  children.push_back(BODY);
  return children;
}
