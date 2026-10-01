#pragma once

#include "ASTExpr.h"
#include "ASTStmt.h"
#include "ASTVariableExpr.h"

/*! \brief Class for a sequence loop for (binder : sequence).
 *
 * Represented directly (D2-R28). The binder is a use of an existing local or
 * parameter (D2-R30). A borrowed sequence &s stays an ASTBorrowExpr in the
 * sequence position.
 */
class ASTSeqForStmt : public ASTStmt {
  std::shared_ptr<ASTVariableExpr> BINDER;
  std::shared_ptr<ASTExpr> SEQ;
  std::shared_ptr<ASTStmt> BODY;

public:
  std::vector<std::shared_ptr<ASTNode>> getChildren() override;
  ASTSeqForStmt(std::shared_ptr<ASTVariableExpr> BINDER,
                std::shared_ptr<ASTExpr> SEQ, std::shared_ptr<ASTStmt> BODY);
  ASTVariableExpr *getBinder() const;
  ASTExpr *getSequence() const;
  ASTStmt *getBody() const;
  void accept(ASTVisitor *visitor) override;

  bool replaceChild(ASTNode *oldChild,
                    std::shared_ptr<ASTNode> newChild) override {
    return astReplaceSlot(BINDER, oldChild, newChild) ||
           astReplaceSlot(SEQ, oldChild, newChild) ||
           astReplaceSlot(BODY, oldChild, newChild);
  }

protected:
  std::ostream &print(std::ostream &out) const override;
};
