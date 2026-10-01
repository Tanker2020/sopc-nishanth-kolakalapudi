#pragma once

#include "ASTExpr.h"

/*! \brief Class for a slice expression base[start:end].
 *
 * The base is always present. An omitted start or end is nullptr, never a
 * placeholder expression, so s[:] is still a slice and not an index (D2-R12).
 */
class ASTSliceExpr : public ASTExpr {
  std::shared_ptr<ASTExpr> BASE;
  std::shared_ptr<ASTExpr> START; // nullptr when omitted
  std::shared_ptr<ASTExpr> END;   // nullptr when omitted

public:
  //! Present children only: base, then start and end if present.
  std::vector<std::shared_ptr<ASTNode>> getChildren() override;
  ASTSliceExpr(std::shared_ptr<ASTExpr> BASE, std::shared_ptr<ASTExpr> START,
               std::shared_ptr<ASTExpr> END);
  ASTExpr *getBase() const;
  ASTExpr *getStart() const;
  ASTExpr *getEnd() const;
  void accept(ASTVisitor *visitor) override;

  bool replaceChild(ASTNode *oldChild,
                    std::shared_ptr<ASTNode> newChild) override {
    return astReplaceSlot(BASE, oldChild, newChild) ||
           astReplaceSlot(START, oldChild, newChild) ||
           astReplaceSlot(END, oldChild, newChild);
  }

protected:
  std::ostream &print(std::ostream &out) const override;
};
