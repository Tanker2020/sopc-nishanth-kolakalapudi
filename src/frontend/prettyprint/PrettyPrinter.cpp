#include "PrettyPrinter.h"

#include "ASTCtorPattern.h"
#include "ASTVarPattern.h"
#include "ASTWildcardPattern.h"

#include <algorithm>
#include <iostream>
#include <sstream>

// ---------------------------------------------------------------------------
// Parentheses from precedence (D2-R47). The AST records no source parentheses,
// so the printer adds one pair wherever the grammar would otherwise parse the
// printed text into a different tree.
//
// The levels follow the order of the expr alternatives in TOP.g4, loosest
// first. ANTLR parses the operand of a prefix form (and a lambda body) only
// at that form's own level, so the operand extends over every operator at
// least as tight that is printed after it: `*p(1)` is `*(p(1))`, and
// `alloc 1 + 2` is `alloc (1 + 2)`. The three prefix operators sit between
// the binaries and postfix, so one level serves them all.
// ---------------------------------------------------------------------------
namespace {

enum Level {
  LAMBDA,
  ALLOC,
  EQUALITY,
  RELATIONAL,
  ADDITIVE,
  MULTIPLICATIVE,
  PREFIX,  // # * &
  POSTFIX, // call, index, slice
  CLOSED
};

Level binaryLevel(const std::string &op) {
  if (op == "*" || op == "/")
    return MULTIPLICATIVE;
  if (op == "+" || op == "-")
    return ADDITIVE;
  if (op == ">")
    return RELATIONAL;
  return EQUALITY;
}

// The loosest operator that, printed right after e, would be parsed into e.
// Binaries print their own parentheses and postfix forms end in ) or ], so
// only a lambda, an alloc, or a prefix form ending in one is open.
Level openLevel(ASTExpr *e) {
  if (dynamic_cast<ASTLambdaExpr *>(e))
    return LAMBDA;
  if (auto *alloc = dynamic_cast<ASTAllocExpr *>(e))
    return std::min(ALLOC, openLevel(alloc->getInitializer()));
  if (auto *deref = dynamic_cast<ASTDeRefExpr *>(e))
    return std::min(PREFIX, openLevel(deref->getPtr()));
  if (auto *length = dynamic_cast<ASTLengthExpr *>(e))
    return std::min(PREFIX, openLevel(length->getOperand()));
  if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(e))
    return std::min(PREFIX, openLevel(borrow->getVar()));
  return CLOSED;
}

// The text of `child`, parenthesized if an operator at `level` printed right
// after it would otherwise be parsed into it.
std::string operand(ASTExpr *child, const std::string &text, Level level) {
  return openLevel(child) <= level ? "(" + text + ")" : text;
}

} // namespace

// ---------------------------------------------------------------------------
// Non-visitor helper: convert a pattern subtree to its source-text string.
// Used by endVisit(ASTCaseArm*) to reconstruct arm payloads without relying
// on the visitResults stack (which only has the flat DeclNode strings).
// ---------------------------------------------------------------------------
static std::string patternToString(ASTPattern *p) {
  if (dynamic_cast<ASTWildcardPattern *>(p)) {
    return "_";
  }
  if (auto *vp = dynamic_cast<ASTVarPattern *>(p)) {
    return vp->getName();
  }
  if (auto *cp = dynamic_cast<ASTCtorPattern *>(p)) {
    std::string s = cp->getTag();
    auto subs = cp->getSubPatterns();
    if (!subs.empty()) {
      s += "(";
      bool first = true;
      for (auto *sub : subs) {
        if (!first)
          s += ", ";
        s += patternToString(sub);
        first = false;
      }
      s += ")";
    }
    return s;
  }
  return "?"; // unreachable
}

void PrettyPrinter::print(ASTProgram *p, std::ostream &os, char c, int n) {
  PrettyPrinter visitor(os, c, n);
  p->accept(&visitor);
}

std::string PrettyPrinter::printExpr(ASTExpr *expr) {
  std::ostringstream output;
  PrettyPrinter visitor(output, ' ', 2);
  expr->accept(&visitor);
  return visitor.visitResults.back();
}

/**
 * join last sz items from the visitedResults with delimiter delim. Then, remove
 * these items from the stack
 *
 * the delimiter before the last skip items are not appended (e.g. to not add
 * trailing commas)
 *
 * returns the joined string
 */
std::string joinWithDelim(std::vector<std::string> &visitResults,
                          std::string delim, int sz, int skip) {
  std::string out;
  int i;
  for (i = visitResults.size() - sz; i < visitResults.size() - skip; i++) {
    out += visitResults[i];
    out += delim;
  }
  // skip the delimiter for the last several tokens
  for (; i < visitResults.size(); i++)
    out += visitResults[i];
  visitResults.erase(visitResults.begin() + visitResults.size() - sz,
                     visitResults.end());
  return out;
}

void PrettyPrinter::endVisit(ASTProgram *element) {
  int total = static_cast<int>(element->getTypedecls().size()) +
              static_cast<int>(element->getFunctions().size());
  os << joinWithDelim(visitResults, "\n", total, 1);
  os.flush();
}

/*
 * General approach taken by visit methods.
 * - visit() is used to increase indentation (decrease should happen in
 * endVisit).
 * - endVisit() should expect a string for all of its AST nodes in reverse order
 * in visitResults. Communicate the single string for the visited node by
 * pushing to the back of visitedResults.
 */

/*
 * Before visiting function, record string for signature and setup indentation
 * for body. This visit method pushes a string result, that the endVisit method
 * should extend.
 */
bool PrettyPrinter::visit(ASTFunction *element) {
  indentLevel++;
  return true;
}

/*
 * After visiting function, collect the string representations for the:
 *   statements, declarations, formals, and then function name
 * they are on the visit stack in that order.
 */
void PrettyPrinter::endVisit(ASTFunction *element) {
  auto bodyString =
      joinWithDelim(visitResults, "\n", element->getStmts().size(), 0);
  auto declString =
      joinWithDelim(visitResults, "\n", element->getDeclarations().size(), 0);
  auto formalsString =
      joinWithDelim(visitResults, ", ", element->getFormals().size(), 1);
  auto polyString = element->isPoly() ? " poly" : "";

  // function name is last element on stack, we modify it in place
  visitResults.back() += "(" + formalsString + ")" + polyString + "\n{\n" +
                         declString + bodyString + "}\n";
  indentLevel--;
}

void PrettyPrinter::endVisit(ASTNumberExpr *element) {
  visitResults.push_back(std::to_string(element->getValue()));
}

void PrettyPrinter::endVisit(ASTVariableExpr *element) {
  visitResults.push_back(element->getName());
}

void PrettyPrinter::endVisit(ASTBinaryExpr *element) {
  std::string rightString = visitResults.back();
  visitResults.pop_back();
  std::string leftString = visitResults.back();
  visitResults.pop_back();

  // A left operand ending in a lambda or alloc would absorb the operator into
  // its body when reparsed (D2-R36, D2-R47).
  leftString = operand(element->getLeft(), leftString,
                       binaryLevel(element->getOp()));

  visitResults.push_back("(" + leftString + " " + element->getOp() + " " +
                         rightString + ")");
}

void PrettyPrinter::endVisit(ASTInputExpr *element) {
  visitResults.push_back("input");
}

void PrettyPrinter::endVisit(ASTFunAppExpr *element) {
  auto actualsString =
      joinWithDelim(visitResults, ", ", element->getActuals().size(), 1);
  visitResults.back() =
      operand(element->getFunction(), visitResults.back(), POSTFIX) + "(" +
      actualsString + ")";
}

void PrettyPrinter::endVisit(ASTAllocExpr *element) {
  std::string init = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back("alloc " + init);
}

void PrettyPrinter::endVisit(ASTBorrowExpr *element) {
  std::string var = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back("&" + var);
}

void PrettyPrinter::endVisit(ASTDeRefExpr *element) {
  std::string base = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back("*" + base);
}

void PrettyPrinter::endVisit(ASTDeclNode *element) {
  visitResults.push_back(element->getName());
}

void PrettyPrinter::endVisit(ASTDeclStmt *element) {
  visitResults.push_back(
      indent() + "var " +
      joinWithDelim(visitResults, ", ", element->getVars().size(), 1) + ";");
}

void PrettyPrinter::endVisit(ASTAssignStmt *element) {
  std::string rhsString = visitResults.back();
  visitResults.pop_back();
  std::string lhsString = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back(indent() + lhsString + " = " + rhsString + ";");
}

bool PrettyPrinter::visit(ASTBlockStmt *element) {
  indentLevel++;
  return true;
}

void PrettyPrinter::endVisit(ASTBlockStmt *element) {
  indentLevel--;
  visitResults.push_back(
      indent() + "{\n" +
      joinWithDelim(visitResults, "\n", element->getStmts().size(), 0) +
      indent() + "}");
}

/*
 * For a while the body should be indented, but not the condition.
 * Since conditions are expressions and their visit methods never indent
 * incrementing here works.
 */
bool PrettyPrinter::visit(ASTWhileStmt *element) {
  indentLevel++;
  return true;
}

void PrettyPrinter::endVisit(ASTWhileStmt *element) {
  std::string bodyString = visitResults.back();
  visitResults.pop_back();
  std::string condString = visitResults.back();
  visitResults.pop_back();

  indentLevel--;

    std::string whileString =
      indent() + "while (" + condString + ")\n" + bodyString;
  visitResults.push_back(whileString);
}

bool PrettyPrinter::visit(ASTIfStmt *element) {
  indentLevel++;
  return true;
}

void PrettyPrinter::endVisit(ASTIfStmt *element) {
  std::string elseString;
  if (element->getElse() != nullptr) {
    elseString = visitResults.back();
    visitResults.pop_back();
  }

  std::string thenString = visitResults.back();
  visitResults.pop_back();

  std::string condString = visitResults.back();
  visitResults.pop_back();

  indentLevel--;

  std::string ifString = indent() + "if (" + condString + ")\n" + thenString;

  if (element->getElse() != nullptr) {
    ifString += "\n" + indent() + "else\n" + elseString;
  }

  visitResults.push_back(ifString);
}

void PrettyPrinter::endVisit(ASTOutputStmt *element) {
  std::string argString = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back(indent() + "output " + argString + ";");
}

void PrettyPrinter::endVisit(ASTErrorStmt *element) {
  std::string argString = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back(indent() + "error " + argString + ";");
}

void PrettyPrinter::endVisit(ASTReturnStmt *element) {
  std::string argString = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back(indent() + "return " + argString + ";");
}

std::string PrettyPrinter::indent() const {
  return std::string(indentLevel * indentSize, indentChar);
}

// TOP/SOP pretty-printer implementations

void PrettyPrinter::endVisit(ASTSumCtorExpr *element) {
  if (element->getArgs().empty()) {
    visitResults.push_back(element->getTag());
  } else {
    std::string argsStr =
        joinWithDelim(visitResults, ", ", element->getArgs().size(), 1);
    visitResults.push_back(element->getTag() + "(" + argsStr + ")");
  }
}

void PrettyPrinter::endVisit(ASTSumVariant *element) {
  if (element->getParams().empty()) {
    visitResults.push_back(element->getTag());
  } else {
    std::string paramsStr =
        joinWithDelim(visitResults, ", ", element->getParams().size(), 1);
    visitResults.push_back(element->getTag() + "(" + paramsStr + ")");
  }
}

void PrettyPrinter::endVisit(ASTSumTypeDecl *element) {
  std::string variantsStr =
      joinWithDelim(visitResults, " | ", element->getVariants().size(), 1);
  visitResults.push_back("type " + element->getName() + " = " + variantsStr +
                         ";");
}

bool PrettyPrinter::visit(ASTCaseStmt *element) {
  indentLevel++;
  return true;
}

void PrettyPrinter::endVisit(ASTCaseStmt *element) {
  indentLevel--;
  // Arms are on top of the stack; the case expression is below them.
  std::string armsStr =
      joinWithDelim(visitResults, "\n", element->getArms().size(), 1);
  std::string scrutStr = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back(indent() + "case " + scrutStr + " of {\n" + armsStr +
                         "\n" + indent() + "}");
}

void PrettyPrinter::endVisit(ASTCaseArm *element) {
  std::string bodyStr = visitResults.back();
  visitResults.pop_back();
  // strip leading whitespace so the body is inline after "->"
  bodyStr.erase(0, bodyStr.find_first_not_of(" \t"));

  // Discard the flat DeclNode strings pushed by visiting BINDINGS
  // (they exist for LocalNameCollector backward compat, not for pretty-print).
  for (size_t i = 0; i < element->getBindings().size(); i++) {
    visitResults.pop_back();
  }

  // Reconstruct the payload string using the actual pattern tree.
  std::string bindingsStr;
  auto patterns = element->getPatterns();
  if (!patterns.empty()) {
    bindingsStr = "(";
    bool first = true;
    for (auto *p : patterns) {
      if (!first)
        bindingsStr += ", ";
      bindingsStr += patternToString(p);
      first = false;
    }
    bindingsStr += ")";
  }
  visitResults.push_back(indent() + element->getTag() + bindingsStr + " -> " +
                         bodyStr);
}

// ASTDestroyStmt is a synthetic leaf inserted by DestructionPass.
// It is skipped in pretty-printed output (not part of source syntax).
bool PrettyPrinter::visit(ASTDestroyStmt *element) {
  return false; // no children to visit
}

void PrettyPrinter::endVisit(ASTDestroyStmt *element) {
  // Push a placeholder so endVisit(ASTFunction) pops the right number of results.
  visitResults.push_back(indent() + "/* destroy " + element->getVar()->getName() + " */");
}

// SOP pretty-printer implementations

void PrettyPrinter::endVisit(ASTSeqLitExpr *element) {
  auto n = element->getElements().size();
  std::string elemsString = n == 0 ? "" : joinWithDelim(visitResults, ", ", n, 1);
  visitResults.push_back("[" + elemsString + "]");
}

void PrettyPrinter::endVisit(ASTIndexExpr *element) {
  std::string indexString = visitResults.back();
  visitResults.pop_back();
  std::string baseString =
      operand(element->getBase(), visitResults.back(), POSTFIX);
  visitResults.pop_back();
  visitResults.push_back(baseString + "[" + indexString + "]");
}

/*
 * Only present bounds pushed a string, so pop the end, then the start, only if
 * they exist. The colon always prints, so a slice never prints as an index.
 */
void PrettyPrinter::endVisit(ASTSliceExpr *element) {
  std::string endString;
  if (element->getEnd() != nullptr) {
    endString = visitResults.back();
    visitResults.pop_back();
  }
  std::string startString;
  if (element->getStart() != nullptr) {
    startString = visitResults.back();
    visitResults.pop_back();
  }
  std::string baseString =
      operand(element->getBase(), visitResults.back(), POSTFIX);
  visitResults.pop_back();
  visitResults.push_back(baseString + "[" + startString + ":" + endString + "]");
}

void PrettyPrinter::endVisit(ASTLengthExpr *element) {
  std::string operandString = visitResults.back();
  visitResults.pop_back();
  visitResults.push_back("#" + operandString);
}

void PrettyPrinter::endVisit(ASTLambdaExpr *element) {
  std::string bodyString = visitResults.back();
  visitResults.pop_back();
  auto paramsString =
      joinWithDelim(visitResults, ", ", element->getParams().size(), 1);
  visitResults.push_back("(" + paramsString + ") => " + bodyString);
}

/*
 * As for while: the body is indented one level deeper, but the header
 * expressions are not, since expressions never indent.
 */
bool PrettyPrinter::visit(ASTRangeForStmt *element) {
  indentLevel++;
  return true;
}

void PrettyPrinter::endVisit(ASTRangeForStmt *element) {
  std::string bodyString = visitResults.back();
  visitResults.pop_back();
  std::string stepString;
  if (element->getStep() != nullptr) {
    stepString = " by " + visitResults.back();
    visitResults.pop_back();
  }
  std::string highString = visitResults.back();
  visitResults.pop_back();
  std::string lowString = visitResults.back();
  visitResults.pop_back();
  std::string binderString = visitResults.back();
  visitResults.pop_back();

  indentLevel--;

  visitResults.push_back(indent() + "for (" + binderString + " : " + lowString +
                         " .. " + highString + stepString + ")\n" + bodyString);
}

bool PrettyPrinter::visit(ASTSeqForStmt *element) {
  indentLevel++;
  return true;
}

void PrettyPrinter::endVisit(ASTSeqForStmt *element) {
  std::string bodyString = visitResults.back();
  visitResults.pop_back();
  std::string seqString = visitResults.back();
  visitResults.pop_back();
  std::string binderString = visitResults.back();
  visitResults.pop_back();

  indentLevel--;

  visitResults.push_back(indent() + "for (" + binderString + " : " + seqString +
                         ")\n" + bodyString);
}
