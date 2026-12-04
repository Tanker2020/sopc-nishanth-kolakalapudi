#pragma once

#include "ASTDeclNode.h"
#include "ASTExpr.h"
#include "ASTIndexExpr.h"
#include "ASTProgram.h"
#include "ASTRangeForStmt.h"
#include "SymbolTable.h"

#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

/*! \brief Deliverable 5 code-generation switches (REQUIREMENTS5 D5-R1, R14).
 *  hoist: apply T2 (stable-sequence hoisting); on in the default build only.
 *  countChecks: route index failures through _top_bounds_error so the
 *  SOPCheckCounter pass can find the checks that survive optimization. */
struct SOPOptOptions {
  bool hoist = false;
  bool countChecks = false;
};

/*! \class BoundsFacts
 *  \brief Deliverable 5: what the optimizer may assume about index checks
 *  and sequence handles inside numeric-range loops (REQUIREMENTS5).
 *
 * T1 (D5-R4 to D5-R7): an access b[i] or &b[i] is *proven* when it sits in
 * the body of `for (i : lo .. #b [by k])`, lo is an integer literal >= 0,
 * k (if written) is a positive integer literal, the index is exactly the
 * binder, and the body writes neither the binder nor b's variable. Then
 * 0 <= i < #b whenever the access runs, so its check can never fail.
 *
 * T2 (D5-R9): in any range loop whose body does not write a base's
 * variable, that base's handle cannot change during the loop, so it may be
 * read once before the loop.
 *
 * The analysis only reads the AST and the symbol table. It decides nothing
 * about ownership: the facts it relies on (a borrow cannot overwrite or move
 * an owned value; a sequence's length never changes) are enforced by the
 * earlier deliverables.
 */
class BoundsFacts {
public:
  /*! A base `s` or `*p`: the variable's declaration, and whether it is
   *  dereferenced. */
  using BaseKey = std::pair<ASTDeclNode *, bool>;

  //! The decision for one index access.
  struct Verdict {
    bool proven = false;
    std::string text; //!< the fact (proven) or the first failing condition
  };

  //! A base T2 reads once before a loop.
  struct Hoist {
    BaseKey key;
    ASTExpr *base = nullptr; //!< one occurrence, used to generate the read
    bool isBoundBase = false; //!< the loop's bound is #base
    std::string text;
  };

  //! Analyze every function of \p ast.
  static std::shared_ptr<BoundsFacts> build(ASTProgram *ast, SymbolTable *sym);

  //! The verdict for \p access, or nullptr if it was not analyzed.
  const Verdict *verdictFor(ASTIndexExpr *access) const;

  //! True when the check on \p access can never fail.
  bool isProven(ASTIndexExpr *access) const;

  //! The bases T2 hoists out of \p loop (empty if none).
  const std::vector<Hoist> &hoistsFor(ASTRangeForStmt *loop) const;

  //! The key of \p base when it is `s` or `*p`; nothing otherwise.
  static std::optional<BaseKey> baseKey(ASTExpr *base, SymbolTable *sym);

  //! The --pbounds report (D5-R12).
  void print(std::ostream &out) const;

private:
  BoundsFacts() = default;

  std::map<ASTIndexExpr *, Verdict> verdicts;
  std::map<ASTRangeForStmt *, std::vector<Hoist>> hoists;
  std::vector<std::string> reportLines;

  friend class BoundsFactsBuilder;
};
