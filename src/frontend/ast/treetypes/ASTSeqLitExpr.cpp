#include "ASTSeqLitExpr.h"
#include "ASTVisitor.h"
#include "ASTinternal.h"

std::vector<std::shared_ptr<ASTNode>> ASTSeqLitExpr::getChildren()
{
    std::vector<std::shared_ptr<ASTNode>> children;
    for (auto &e : ELEMS)
        children.push_back(e);
    return children;
}

std::vector<ASTExpr *> ASTSeqLitExpr::getElements() const
{
    return rawRefs(ELEMS);
}

void ASTSeqLitExpr::accept(ASTVisitor *visitor)
{
    if (visitor->visit(this)) {
        for (auto *elem : getElements()) {
            elem->accept(visitor);
        }
    }
    visitor->endVisit(this);
}

std::ostream &ASTSeqLitExpr::print(std::ostream &out) const
{
    out << "[";
    bool first = true;
    for (auto *elem : getElements()) {
        if (!first)
            out << ", ";
        out << *elem;
        first = false;
    }
    out << "]";
    return out;
}


