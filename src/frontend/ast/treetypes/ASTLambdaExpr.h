#pragma once

#include "ASTDeclNode.h"
#include "ASTExpr.h"

/*! \brief Class for a lambda (p1, ..., pn) => body, n >= 1.
 *
 * Represented directly, not lifted to a function (D2-R34). Parameters are
 * declaration nodes scoped to this lambda, never locals of the enclosing
 * function (D2-R37).
 */
class ASTLambdaExpr : public ASTExpr {
  std::vector<std::shared_ptr<ASTDeclNode>> PARAMS;
  std::shared_ptr<ASTExpr> BODY;

public:
  //! Parameters in order, then the body.
  std::vector<std::shared_ptr<ASTNode>> getChildren() override;
  ASTLambdaExpr(std::vector<std::shared_ptr<ASTDeclNode>> PARAMS,
                std::shared_ptr<ASTExpr> BODY);
  std::vector<ASTDeclNode *> getParams() const;
  ASTExpr *getBody() const;
  void accept(ASTVisitor *visitor) override;

  bool replaceChild(ASTNode *oldChild,
                    std::shared_ptr<ASTNode> newChild) override {
    return astReplaceSlot(BODY, oldChild, newChild);
  }

protected:
  std::ostream &print(std::ostream &out) const override;
};
