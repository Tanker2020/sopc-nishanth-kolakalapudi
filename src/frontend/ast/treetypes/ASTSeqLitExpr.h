#pragma once

#include "ASTExpr.h"

/*! \brief Class for a sequence literal [e1, ..., en], n >= 0.
 *
 * Owns its elements in source order; [] has no elements (D2-R1).
 */
class ASTSeqLitExpr : public ASTExpr {
  std::vector<std::shared_ptr<ASTExpr>> ELEMS;

public:
  std::vector<std::shared_ptr<ASTNode>> getChildren() override;
  ASTSeqLitExpr(std::vector<std::shared_ptr<ASTExpr>> ELEMS):ELEMS(std::move(ELEMS)) {}
  std::vector<ASTExpr *> getElements() const;
  void accept(ASTVisitor *visitor) override;

  bool replaceChild(ASTNode *oldChild,
                    std::shared_ptr<ASTNode> newChild) override {
    return astReplaceVec(ELEMS, oldChild, newChild);
  }

protected:
  std::ostream &print(std::ostream &out) const override;
};
