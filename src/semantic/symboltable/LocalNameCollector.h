#pragma once

#include "ASTVisitor.h"
#include <map>
#include <set>
#include <string>
#include <vector>

/*! \class LocalNameCollector
 *  \brief Records the names declared in each function, resolves every
 *  variable use, and checks for symbol errors.
 *
 * Function locals are flat: a function's parameters, `var` locals, and case
 * arm bindings share one map. Lambdas are SOP's only nested scope (D2-R37):
 * \sa Function starts a new, empty local map and makes it current.
 * \sa DeclNode installs a declared name in the current local map, checking
 * that it is declared at most once and is not a function name.
 * \sa LambdaExpr checks its parameter list for repeats (D2-R38), pushes the
 * parameters as a scope, walks the body, and pops the scope. The parameters
 * never enter the function's local map.
 * \sa VariableExpr resolves the use: the lambda scopes innermost first, then
 * the function's locals, then the functions (D2-R37, D2-R39). An unmatched
 * name is undeclared.
 * \sa RangeForStmt and SeqForStmt reject a loop binder that names a function
 * (D2-R24, D2-R30).
 * Errors are reported by throwing SemanticError exceptions.
 * \sa SemanticError
 */
class LocalNameCollector : public ASTVisitor {
  std::map<std::string, ASTDeclNode *> curMap;
  std::map<std::string, std::pair<ASTDeclNode *, bool>> fMap;
  // Parameters of the lambdas enclosing the current node, outermost first.
  std::vector<std::map<std::string, ASTDeclNode *>> lambdaStack;
  std::string funName;
  bool first = true;
  // Case-arm names have the existing TOP overwrite rule.
  std::set<std::string> caseArmBindingNames;
  void checkLoopBinder(ASTVariableExpr *binder);

public:
  //! Everything the pass records, handed to the SymbolTable.
  struct Result {
    //! Each function's locals and parameters, by name.
    std::map<ASTDeclNode *, std::map<std::string, ASTDeclNode *>> locals;
    //! Every lambda, in source order (outer before inner).
    std::vector<ASTLambdaExpr *> lambdaOrder;
    //! The declaration each variable use resolved to.
    std::map<ASTVariableExpr *, ASTDeclNode *> resolvedUses;
  };

  LocalNameCollector(std::map<std::string, std::pair<ASTDeclNode *, bool>> fMap)
      : fMap(fMap) {}

  Result result;

  static Result build(
      ASTProgram *p,
      std::map<std::string, std::pair<ASTDeclNode *, bool>> fMap);

  bool visit(ASTLambdaExpr *element) override;
  virtual bool visit(ASTFunction *element) override;
  virtual void endVisit(ASTFunction *element) override;
  virtual void endVisit(ASTDeclNode *element) override;
  virtual void endVisit(ASTVariableExpr *element) override;
  bool visit(ASTRangeForStmt *element) override;
  bool visit(ASTSeqForStmt *element) override;

  // Skip sum type declarations — their DeclNode children are not local variables
  virtual bool visit(ASTSumTypeDecl *element) override { return false; }

  // Case arm binding scoping
  virtual bool visit(ASTCaseArm *element) override;
  virtual void endVisit(ASTCaseArm *element) override;
};
