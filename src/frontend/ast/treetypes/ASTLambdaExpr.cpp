#include "ASTLambdaExpr.h"
#include "ASTVisitor.h"
#include "ASTinternal.h"

ASTLambdaExpr::ASTLambdaExpr(std::vector<std::shared_ptr<ASTDeclNode>> PARAMS,
                             std::shared_ptr<ASTExpr> BODY)
    : PARAMS(std::move(PARAMS)), BODY(std::move(BODY)) {}

std::vector<ASTDeclNode *> ASTLambdaExpr::getParams() const {
  return rawRefs(PARAMS);
}

ASTExpr *ASTLambdaExpr::getBody() const { return BODY.get(); }

void ASTLambdaExpr::accept(ASTVisitor *visitor) {
  if (visitor->visit(this)) {
    for (auto p : getParams()) {
      p->accept(visitor);
    }
    getBody()->accept(visitor);
  }
  visitor->endVisit(this);
}

std::ostream &ASTLambdaExpr::print(std::ostream &out) const {
  out << "(";
  bool first = true;
  for (auto p : getParams()) {
    if (!first)
      out << ", ";
    out << *p;
    first = false;
  }
  out << ") => " << *getBody();
  return out;
}

std::vector<std::shared_ptr<ASTNode>> ASTLambdaExpr::getChildren() {
  std::vector<std::shared_ptr<ASTNode>> children;
  for (auto &p : PARAMS)
    children.push_back(p);
  children.push_back(BODY);
  return children;
}
