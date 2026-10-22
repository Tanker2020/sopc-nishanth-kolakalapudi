#pragma once

#include "ASTVisitor.h"
#include "LocalNameCollector.h"

#include <map>
#include <vector>

/*! \class SymbolTable
 *  \brief Performs symbol analysis and records results for subsequent phases.
 *
 * The symbol table maps names of identifiers to declaration nodes.
 * There is a global map of for function names and a local map for
 * each function.  SOP adds the program's lambdas and, for every variable use,
 * the declaration it resolved to (see resolve()).  Errors are reported by
 * raising a SemanticError exception.
 * \sa SemanticError
 */
class SymbolTable {
  std::map<std::string, std::pair<ASTDeclNode *, bool>> functionNames;
  std::map<ASTDeclNode *, std::map<std::string, ASTDeclNode *>> localNames;
  // SOP extensions: lambdas in source order, and each use's declaration
  std::vector<ASTLambdaExpr *> lambdaOrder;
  std::map<ASTVariableExpr *, ASTDeclNode *> resolvedUses;
  // TOP extensions: sum types and constructors
  std::map<std::string, ASTSumTypeDecl *> typeNames;
  std::map<std::string, ASTSumVariant *> constructorNames;

public:
  SymbolTable(std::map<std::string, std::pair<ASTDeclNode *, bool>> fMap,
              LocalNameCollector::Result locals,
              std::map<std::string, ASTSumTypeDecl *> tMap = {},
              std::map<std::string, ASTSumVariant *> cMap = {})
      : functionNames(std::move(fMap)), localNames(std::move(locals.locals)),
        lambdaOrder(std::move(locals.lambdaOrder)),
        resolvedUses(std::move(locals.resolvedUses)),
        typeNames(std::move(tMap)), constructorNames(std::move(cMap)) {}

  /*! \brief Return the declaration node for a given function name.
   * \param s The Function name
   * \return The declaration node of the function
   */
  ASTDeclNode *getFunction(std::string s);

  /*! \brief Return an indication of whether the function was declared as
   * polymorphic \param s The Function name \return True if the function is
   * declared polymorphic
   */
  bool getPoly(std::string s);

  /*! \brief Mark a function as polymorphic (called by auto-generalization).
   * \param s The function name
   */
  void setPoly(std::string s);

  /*! \brief Return the declaration nodes for functions in the program.
   */
  std::vector<ASTDeclNode *> getFunctions();

  /*! \brief Return the declaration node for local or a parameter in a function.
   * \param s The local or parameter name
   * \param f The declaration node of the function
   * \return The declaration node of the local or parameter
   */
  ASTDeclNode *getLocal(std::string s, ASTDeclNode *f);

  /*! \brief Return the declaration nodes for locals and parameters in a
   * function. \param f The declaration node of the function.
   */
  std::vector<ASTDeclNode *> getLocals(ASTDeclNode *f);

  /*! \brief Return the parameters of one lambda, in declaration order.
   *
   * These are the lambda's own ASTDeclNodes, so they compare equal to what
   * resolve() returns for a use of a parameter. They are never locals of the
   * enclosing function: getLocal() does not find them (D2-R37).
   * \param lambda A lambda in this program.
   */
  std::vector<ASTDeclNode *> getLambdaParams(ASTLambdaExpr *lambda);

  /*! \brief Every lambda in the program, in source order. */
  const std::vector<ASTLambdaExpr *> &getLambdas() const { return lambdaOrder; }

  /*! \brief How the views designate a lambda: its normalized text and
   *  position, e.g. `(x) => (x + 1) @4:6` (D2-R40). */
  static std::string lambdaLabel(ASTLambdaExpr *lambda);

  /*! \brief Return the declaration that one particular variable use refers to.
   *
   * Why it exists: getLocal(name, function) answers by name, which is enough
   * for TOP because each function has one flat scope. SOP's lambda
   * parameters may shadow an outer name (D2-R39), so the same name can mean
   * two declarations in one function:
   * \code
   *   var x, f, y;
   *   f = (x) => x + 1;   // this use of x is the lambda's parameter
   *   y = x;              // this use of x is main's local
   * \endcode
   * Both uses are named "x" in "main", so only the use node itself can tell
   * them apart. resolve() takes that node.
   *
   * What it returns: the declaration chosen while the table was built, found
   * by the first match in (D2-R37):
   *   1. the parameters of the lambda whose body contains the use;
   *   2. the parameters of enclosing lambdas, innermost first;
   *   3. the enclosing function's parameters and `var` locals;
   *   4. the functions (the function's ASTDeclNode, as getFunction() gives).
   * A loop binder is a use too, and resolves by step 3 (D2-R24, D2-R30).
   *
   * When it returns nullptr: for a node that was not a variable use in the
   * AST when build() ran, e.g. the variable inside an ASTDestroyStmt that
   * DestructionPass creates later. Every use in the source is resolved, since
   * build() rejects an undeclared name.
   *
   * Lifetime: the table stores raw pointers into the AST, keyed by the use
   * node's address, so the AST must outlive the table, and a pass that
   * replaces a use node must not expect the replacement to resolve.
   * \param use A variable use (an ASTVariableExpr) in the analyzed program.
   * \return The declaration it refers to, or nullptr as described above.
   */
  ASTDeclNode *resolve(ASTVariableExpr *use);

  /*! \brief Return the declaration node for a sum type by name.
   * \param name The type name (must start with uppercase).
   * \return The ASTSumTypeDecl, or nullptr if not found.
   */
  ASTSumTypeDecl *getSumType(std::string name);

  /*! \brief Return the variant declaration for a constructor tag.
   * \param tag The constructor name (must start with uppercase).
   * \return The ASTSumVariant, or nullptr if not found.
   */
  ASTSumVariant *getConstructor(std::string tag);

  /*! \brief Return all declared sum type names.
   */
  std::vector<std::string> getSumTypes();

  /*! \brief Return the sum type declaration that owns the given constructor tag.
   * \param tag The constructor name.
   * \return The ASTSumTypeDecl that declares it, or nullptr if not found.
   */
  ASTSumTypeDecl *getConstructorOwner(std::string tag);

  /*! \fn build
   *  \brief Perform symbol analysis and construct symbol table.
   *
   * Errors are reported by raising a SemanticError exception.
   * \param p The AST for the program.
   * \return The symbol table.
   */
  static std::shared_ptr<SymbolTable> build(ASTProgram *p);

  //! Print symbol table contents to output stream
  void print(std::ostream &os);
};
