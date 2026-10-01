#pragma once

#include "ASTExpr.h"
#include "ASTStmt.h"
#include "ASTVariableExpr.h"

/*! \brief Class for a numeric-range loop for (binder : low .. high by step).
 *
 * Represented directly, not rewritten into a while (D2-R22). The binder is a
 * use of an existing local or parameter, not a declaration (D2-R24). A missing
 * by clause leaves the step nullptr.
 */
class ASTRangeForStmt : public ASTStmt {
  std::shared_ptr<ASTVariableExpr> BINDER;
  std::shared_ptr<ASTExpr> LOW;
  std::shared_ptr<ASTExpr> HIGH;
  std::shared_ptr<ASTExpr> STEP; // nullptr when there is no by clause
  std::shared_ptr<ASTStmt> BODY;

public:
  //! Present children only: binder, low, high, step if present, body.
  std::vector<std::shared_ptr<ASTNode>> getChildren() override;
  ASTRangeForStmt(std::shared_ptr<ASTVariableExpr> BINDER,
                  std::shared_ptr<ASTExpr> LOW, std::shared_ptr<ASTExpr> HIGH,
                  std::shared_ptr<ASTExpr> STEP, std::shared_ptr<ASTStmt> BODY);
  ASTVariableExpr *getBinder() const;
  ASTExpr *getLow() const;
  ASTExpr *getHigh() const;
  ASTExpr *getStep() const;
  ASTStmt *getBody() const;
  void accept(ASTVisitor *visitor) override;

  bool replaceChild(ASTNode *oldChild,
                    std::shared_ptr<ASTNode> newChild) override {
    return astReplaceSlot(BINDER, oldChild, newChild) ||
           astReplaceSlot(LOW, oldChild, newChild) ||
           astReplaceSlot(HIGH, oldChild, newChild) ||
           astReplaceSlot(STEP, oldChild, newChild) ||
           astReplaceSlot(BODY, oldChild, newChild);
  }

protected:
  std::ostream &print(std::ostream &out) const override;
};
