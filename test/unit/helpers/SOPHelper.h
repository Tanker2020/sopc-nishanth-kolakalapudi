#pragma once

#include "ASTHelper.h"
#include "ASTVisualizer.h"
#include "BorrowChecker.h"
#include "CheckAssignable.h"
#include "CheckCaseCompleteness.h"
#include "CheckPatternTypes.h"
#include "CheckSumTypeNames.h"
#include "FrontEnd.h"
#include "SemanticError.h"
#include "SymbolTable.h"
#include "SyntaxTree.h"
#include "cfg/IntraproceduralCFGs.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <memory>
#include <sstream>
#include <string>
#include <typeinfo>
#include <vector>

/*
 * Helpers for the Deliverable 2 (SOP) tests: frontend/SOPASTTest.cpp,
 * frontend/SOPPrinterTest.cpp, semantic/SOPSymbolTest.cpp,
 * semantic/SOPWeedingTest.cpp, and semantic/SOPProgramsTest.cpp.
 */

//! The front end as REQUIREMENTS2.md (Conventions) defines it.
namespace SOPFrontEnd {

//! Parse and build the AST; throws ParseError on a syntax error.
inline std::shared_ptr<ASTProgram> build(const std::string &source) {
  std::stringstream stream(source);
  return FrontEnd::parse(stream);
}

//! The --psource text of a program.
inline std::string print(ASTProgram *program) {
  std::stringstream out;
  FrontEnd::prettyprint(program, out);
  return out.str();
}

//! An AST and the symbol table that points into it.
struct Checked {
  std::shared_ptr<ASTProgram> ast;
  std::shared_ptr<SymbolTable> symbols;
};

//! Build, then run symbol processing and weeding in topc's --psym order.
//! Throws on the first error.
inline Checked check(const std::string &source) {
  Checked result;
  result.ast = build(source);
  result.symbols = SymbolTable::build(result.ast.get());
  CheckAssignable::check(result.ast.get());
  BorrowChecker::check(result.ast.get());
  CheckSumTypeNames::check(result.ast.get());
  CheckCaseCompleteness::check(result.ast.get());
  CheckPatternTypes::check(result.ast.get());
  IntraproceduralCFGs::build(result.ast.get());
  return result;
}

} // namespace SOPFrontEnd

namespace SOPTest {

using Catch::Matchers::ContainsSubstring;

// ---- AST structure (symbols not checked) ----------------------------------

//! A program whose main runs `body` (starting on line 2) and returns 0.
inline std::shared_ptr<ASTProgram> parseMain(const std::string &body) {
  return SOPFrontEnd::build("main() {\n" + body + "\n  return 0;\n}\n");
}

inline ASTStmt *stmt(const std::shared_ptr<ASTProgram> &p, std::size_t i) {
  return p->getFunctions().at(0)->getStmts().at(i);
}

//! The right-hand side of main's i-th statement, which must be an assignment.
inline ASTExpr *rhs(const std::shared_ptr<ASTProgram> &p, std::size_t i) {
  auto *assign = dynamic_cast<ASTAssignStmt *>(stmt(p, i));
  REQUIRE(assign != nullptr);
  return assign->getRHS();
}

inline bool isVar(ASTNode *n, const std::string &name) {
  auto *v = dynamic_cast<ASTVariableExpr *>(n);
  return v != nullptr && v->getName() == name;
}

inline bool isNum(ASTNode *n, int64_t value) {
  auto *num = dynamic_cast<ASTNumberExpr *>(n);
  return num != nullptr && num->getValue() == value;
}

inline bool isBinary(ASTNode *n, const std::string &op) {
  auto *b = dynamic_cast<ASTBinaryExpr *>(n);
  return b != nullptr && b->getOp() == op;
}

//! Whether two subtrees have the same shape: the same node type at every
//! position, and the same names, values, and operators at the leaves. Built
//! from the AST alone, never from printed text. A slice also compares which
//! bounds are present, since s[1:] and s[:1] have the same children.
inline bool sameTree(ASTNode *a, ASTNode *b) {
  if (a == nullptr || b == nullptr)
    return a == b;
  if (typeid(*a) != typeid(*b))
    return false;
  if (auto *v = dynamic_cast<ASTVariableExpr *>(a))
    if (v->getName() != static_cast<ASTVariableExpr *>(b)->getName())
      return false;
  if (auto *d = dynamic_cast<ASTDeclNode *>(a))
    if (d->getName() != static_cast<ASTDeclNode *>(b)->getName())
      return false;
  if (auto *n = dynamic_cast<ASTNumberExpr *>(a))
    if (n->getValue() != static_cast<ASTNumberExpr *>(b)->getValue())
      return false;
  if (auto *op = dynamic_cast<ASTBinaryExpr *>(a))
    if (op->getOp() != static_cast<ASTBinaryExpr *>(b)->getOp())
      return false;
  if (auto *s = dynamic_cast<ASTSliceExpr *>(a)) {
    auto *t = static_cast<ASTSliceExpr *>(b);
    if ((s->getStart() == nullptr) != (t->getStart() == nullptr) ||
        (s->getEnd() == nullptr) != (t->getEnd() == nullptr))
      return false;
  }
  auto as = a->getChildren();
  auto bs = b->getChildren();
  if (as.size() != bs.size())
    return false;
  for (std::size_t i = 0; i < as.size(); ++i)
    if (!sameTree(as[i].get(), bs[i].get()))
      return false;
  return true;
}

//! Every node of type N, in pre-order.
template <class N> class Collect : public ASTVisitor {
public:
  std::vector<N *> found;
  bool visit(N *node) override {
    found.push_back(node);
    return true;
  }
};

template <class N> std::vector<N *> collect(ASTProgram *p) {
  Collect<N> visitor;
  p->accept(&visitor);
  return visitor.found;
}

//! Every use of `name`, in traversal order.
inline std::vector<ASTVariableExpr *> uses(ASTProgram *p,
                                           const std::string &name) {
  std::vector<ASTVariableExpr *> result;
  for (auto *v : collect<ASTVariableExpr>(p))
    if (v->getName() == name)
      result.push_back(v);
  return result;
}

// ---- Printing and visualization -------------------------------------------

inline std::string mainOf(const std::string &body) {
  return "main() {\n" + body + "\n  return 0;\n}\n";
}

//! --psource text of a program whose main runs `body`. Statements print at
//! indentation 2, a loop body 2 deeper.
inline std::string printed(const std::string &body) {
  auto ast = SOPFrontEnd::build(mainOf(body));
  return SOPFrontEnd::print(ast.get());
}

//! Parse `text` and print it; applied to printed text, this is the round trip.
inline std::string reprinted(const std::string &text) {
  auto ast = SOPFrontEnd::build(text);
  return SOPFrontEnd::print(ast.get());
}

inline std::string ascii(const std::string &source) {
  auto ast = SOPFrontEnd::build(source);
  SyntaxTree tree(ast);
  std::stringstream out;
  ASTVisualizer visualizer(out);
  visualizer.buildAscii(tree);
  return out.str();
}

inline std::string dot(const std::string &source) {
  auto ast = SOPFrontEnd::build(source);
  SyntaxTree tree(ast);
  std::stringstream out;
  ASTVisualizer visualizer(out);
  visualizer.buildGraph(tree);
  return out.str();
}

// ---- Symbols ---------------------------------------------------------------

inline std::string psym(const SOPFrontEnd::Checked &checked) {
  std::stringstream out;
  checked.symbols->print(out);
  return out.str();
}

//! The handout's symbols program; the lambda is at 3:8 and the binder e at
//! 6:7.
inline constexpr const char *HANDOUT = R"(main() {
  var add, s, x, r, e; // e is declared here
  add = (a, b) => a + b;
  s = [10, 20, 30];
  x = 0;
  for (e : s) { x = x + e; }
  r = add(x, 1);
  return r;
}
)";

//! The same program with e missing from the var list.
inline constexpr const char *HANDOUT_UNDECLARED = R"(main() {
  var add, s, x, r;
  add = (a, b) => a + b;
  s = [10, 20, 30];
  x = 0;
  for (e : s) { x = x + e; }
  r = add(x, 1);
  return r;
}
)";

// ---- Weeding ---------------------------------------------------------------

//! `statements` go on line 5 of a program that declares every name they use:
//! read and f are functions, the rest are main's locals.
inline std::string weedingProgram(const std::string &statements,
                                  const std::string &extraLocals = "") {
  return "read(p) { return *p; }\n"
         "f(q) { return q; }\n"
         "main() {\n"
         "  var s, x, r, p, i, e, k, lo, hi" +
         extraLocals + ";\n  " + statements + "\n  return 0;\n}\n";
}

//! The front end accepts `statements`, and the AST really contains an N (an
//! acceptance that silently dropped the construct would not count).
template <class N>
void accepted(const std::string &statements,
              const std::string &extraLocals = "") {
  CAPTURE(statements);
  SOPFrontEnd::Checked checked;
  REQUIRE_NOTHROW(
      checked = SOPFrontEnd::check(weedingProgram(statements, extraLocals)));
  REQUIRE(ASTHelper::find_node<N>(checked.ast) != nullptr);
}

//! The front end rejects `statements` with a diagnostic containing `message`.
inline void rejected(const std::string &statements,
                     const std::string &message) {
  CAPTURE(statements);
  REQUIRE_THROWS_WITH(SOPFrontEnd::check(weedingProgram(statements)),
                      ContainsSubstring(message));
}

inline constexpr const char *BORROW_POSITION =
    "Borrow error on line 5: borrow expression must be an immediate function "
    "argument";

} // namespace SOPTest
