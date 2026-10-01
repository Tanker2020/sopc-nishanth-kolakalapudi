#pragma once

#include "ASTExpr.h"

/*! \brief Class for a length expression #operand (D2-R17).
 */
class ASTLengthExpr : public ASTExpr {
  std::shared_ptr<ASTExpr> OPERAND;

public:
  std::vector<std::shared_ptr<ASTNode>> getChildren() override;
  ASTLengthExpr(std::shared_ptr<ASTExpr> OPERAND);
  ASTExpr *getOperand() const;
  void accept(ASTVisitor *visitor) override;

  bool replaceChild(ASTNode *oldChild,
                    std::shared_ptr<ASTNode> newChild) override {
    return astReplaceSlot(OPERAND, oldChild, newChild);
  }

protected:
  std::ostream &print(std::ostream &out) const override;
};
