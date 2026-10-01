#pragma once

#include "ASTExpr.h"

/*! \brief Class for an index expression base[index].
 *
 * Both children are always present. Chains nest left: the base of s[0][1] is
 * the index s[0] (D2-R6).
 */
class ASTIndexExpr : public ASTExpr {
  std::shared_ptr<ASTExpr> BASE;
  std::shared_ptr<ASTExpr> INDEX;

public:
  std::vector<std::shared_ptr<ASTNode>> getChildren() override;
  ASTIndexExpr(std::shared_ptr<ASTExpr> BASE, std::shared_ptr<ASTExpr> INDEX);
  ASTExpr *getBase() const;
  ASTExpr *getIndex() const;
  void accept(ASTVisitor *visitor) override;

  bool replaceChild(ASTNode *oldChild,
                    std::shared_ptr<ASTNode> newChild) override {
    return astReplaceSlot(BASE, oldChild, newChild) ||
           astReplaceSlot(INDEX, oldChild, newChild);
  }

protected:
  std::ostream &print(std::ostream &out) const override;
};
