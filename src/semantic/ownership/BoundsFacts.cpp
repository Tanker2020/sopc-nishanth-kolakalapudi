#include "BoundsFacts.h"

#include "AST.h"
#include "RuleToggles.h"

#include <set>
#include <sstream>

namespace {

std::string render(ASTNode *node) {
  std::ostringstream out;
  out << *node;
  return out.str();
}

//! `s` for a base `s`, `*p` for a base `*p` (the printer adds parentheses).
std::string baseName(ASTExpr *base) {
  if (auto *deref = dynamic_cast<ASTDeRefExpr *>(base)) {
    return "*" + render(deref->getPtr());
  }
  return render(base);
}

//! The variable a base names: `s` for `s`, `p` for `*p`.
std::string varName(ASTExpr *base) {
  if (auto *deref = dynamic_cast<ASTDeRefExpr *>(base)) {
    return render(deref->getPtr());
  }
  return render(base);
}

} // namespace

/*! Builds one BoundsFacts. Kept out of the header: it is only the walk. */
class BoundsFactsBuilder {
public:
  BoundsFactsBuilder(SymbolTable *sym, BoundsFacts &facts)
      : sym(sym), facts(facts) {}

  void run(ASTProgram *ast) {
    for (auto *fn : ast->getFunctions()) {
      fnName = fn->getName();
      std::vector<ASTRangeForStmt *> loops;
      for (auto *stmt : fn->getStmts()) {
        walk(stmt, loops, false);
      }
    }
  }

private:
  //! The first write to a variable inside a loop body (Conventions).
  struct Write {
    std::string how;
    int line = 0;
  };
  //! Keyed by variable name, not declaration. Code generation finds
  //! variables by name, but a case arm binder that reuses a local's name
  //! can make later uses of that name resolve to the binder's declaration.
  //! Keying by name counts every write that could reach the variable; it
  //! can only make the analysis more cautious.
  using Writes = std::map<std::string, Write>;

  SymbolTable *sym;
  BoundsFacts &facts;
  std::string fnName;
  std::map<ASTRangeForStmt *, Writes> writesMemo;
  std::set<ASTIndexExpr *> slotBorrows; // accesses written as &b[e]

  ASTDeclNode *resolve(ASTExpr *expr) {
    auto *var = dynamic_cast<ASTVariableExpr *>(expr);
    return var != nullptr ? sym->resolve(var) : nullptr;
  }

  void noteWrite(Writes &out, ASTDeclNode *decl, const std::string &how,
                 int line) {
    if (decl != nullptr && out.count(decl->getName()) == 0) {
      out[decl->getName()] = Write{how, line};
    }
  }

  //! Every write in \p node (D5-R7): an assignment, a nested for binder, a
  //! borrow of the whole variable, a destroy, or a declaration. Lambda
  //! bodies are included, which only makes the analysis more cautious.
  void collectWrites(ASTNode *node, Writes &out) {
    // RuleToggles: each kind of write can be ignored for adequacy testing.
    if (auto *assign = dynamic_cast<ASTAssignStmt *>(node)) {
      if (RuleToggles::enabled("d5-assign"))
        noteWrite(out, resolve(assign->getLHS()), "assigns it",
                  assign->getLine());
    } else if (auto *range = dynamic_cast<ASTRangeForStmt *>(node)) {
      if (RuleToggles::enabled("d5-nested-binder"))
        noteWrite(out, resolve(range->getBinder()),
                  "rebinds it in a nested for", range->getLine());
    } else if (auto *seqFor = dynamic_cast<ASTSeqForStmt *>(node)) {
      if (RuleToggles::enabled("d5-nested-binder"))
        noteWrite(out, resolve(seqFor->getBinder()),
                  "rebinds it in a nested for", seqFor->getLine());
    } else if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(node)) {
      if (RuleToggles::enabled("d5-whole-borrow"))
        noteWrite(out, resolve(borrow->getVar()), "borrows it whole",
                  borrow->getLine());
    } else if (auto *destroy = dynamic_cast<ASTDestroyStmt *>(node)) {
      noteWrite(out, destroy->getVar(), "destroys it", destroy->getLine());
    } else if (auto *decl = dynamic_cast<ASTDeclNode *>(node)) {
      // A variable declared in the body (a case arm binder, for example)
      // does not exist before the loop and is bound anew on every
      // iteration, so its handle can never be read once up front.
      if (RuleToggles::enabled("d5-declared"))
        noteWrite(out, decl, "declares it inside the loop", decl->getLine());
    }
    for (auto &child : node->getChildren()) {
      if (child != nullptr) {
        collectWrites(child.get(), out);
      }
    }
  }

  const Writes &writesIn(ASTRangeForStmt *loop) {
    auto it = writesMemo.find(loop);
    if (it == writesMemo.end()) {
      Writes w;
      collectWrites(loop->getBody(), w);
      it = writesMemo.emplace(loop, std::move(w)).first;
    }
    return it->second;
  }

  //! Bases of b[e], &b[e] and #b in \p node, outside lambdas, first first.
  void collectBases(ASTNode *node,
                    std::vector<std::pair<BoundsFacts::BaseKey, ASTExpr *>> &out) {
    if (dynamic_cast<ASTLambdaExpr *>(node) != nullptr) {
      return;
    }
    ASTExpr *base = nullptr;
    if (auto *index = dynamic_cast<ASTIndexExpr *>(node)) {
      base = index->getBase();
    } else if (auto *length = dynamic_cast<ASTLengthExpr *>(node)) {
      base = length->getOperand();
    }
    if (base != nullptr) {
      if (auto key = BoundsFacts::baseKey(base, sym)) {
        bool seen = false;
        for (auto &entry : out) {
          seen = seen || entry.first == *key;
        }
        if (!seen) {
          out.emplace_back(*key, base);
        }
      }
    }
    for (auto &child : node->getChildren()) {
      if (child != nullptr) {
        collectBases(child.get(), out);
      }
    }
  }

  //! T2 (D5-R9, D5-R10): hoist every base whose variable the body does not
  //! write. A base *p is hoisted only when it is also the bound's base: the
  //! bound #*p has then already read through p before the loop. Otherwise p
  //! may be an unassigned borrow that the unoptimized program never reads
  //! through (the loop runs zero times, or the access is never reached).
  void planHoists(ASTRangeForStmt *loop) {
    std::vector<std::pair<BoundsFacts::BaseKey, ASTExpr *>> bases;
    collectBases(loop->getBody(), bases);
    const Writes &writes = writesIn(loop);
    std::optional<BoundsFacts::BaseKey> boundKey;
    if (auto *length = dynamic_cast<ASTLengthExpr *>(loop->getHigh())) {
      boundKey = BoundsFacts::baseKey(length->getOperand(), sym);
    }
    for (auto &[key, base] : bases) {
      bool isBoundBase = boundKey && *boundKey == key;
      if (writes.count(key.first->getName()) > 0 ||
          (key.second && !isBoundBase)) {
        continue;
      }
      BoundsFacts::Hoist hoist;
      hoist.key = key;
      hoist.base = base;
      hoist.isBoundBase = isBoundBase;
      hoist.text = "hoisted: " + baseName(base) + "; the loop does not write " +
                   varName(base);
      facts.hoists[loop].push_back(hoist);
      facts.reportLines.push_back(fnName + " line " +
                                  std::to_string(loop->getLine()) + ": " +
                                  hoist.text);
    }
  }

  static bool isLiteralAtLeast(ASTExpr *expr, int64_t min) {
    auto *num = dynamic_cast<ASTNumberExpr *>(expr);
    return num != nullptr && num->getValue() >= min;
  }

  //! T1 (D5-R4 to D5-R7): the first condition that fails, or the fact.
  BoundsFacts::Verdict judge(ASTIndexExpr *access,
                             const std::vector<ASTRangeForStmt *> &loops,
                             bool inLambda) {
    auto kept = [](const std::string &why) {
      return BoundsFacts::Verdict{false, why};
    };
    if (loops.empty()) {
      return kept("not in the body of a range loop");
    }
    // Defense in depth: a lambda captures only Copy, borrow-free values
    // (D3-R28), so it cannot name the loop's sequence and the bound rule
    // below would keep the access anyway.
    if (inLambda) {
      return kept("inside a lambda");
    }
    auto key = BoundsFacts::baseKey(access->getBase(), sym);
    if (!key) {
      return kept("the base is not a variable or *p");
    }
    ASTDeclNode *indexDecl = resolve(access->getIndex());
    ASTRangeForStmt *loop = nullptr;
    for (auto it = loops.rbegin(); it != loops.rend() && indexDecl; ++it) {
      if (resolve((*it)->getBinder()) == indexDecl) {
        loop = *it;
        break;
      }
    }
    if (loop == nullptr && !RuleToggles::enabled("d5-index-binder")) {
      // Adequacy mutant: treat any index as the innermost loop's binder.
      loop = loops.back();
      indexDecl = resolve(loop->getBinder());
    }
    if (loop == nullptr) {
      return kept("the index is not a loop variable");
    }
    std::string i = render(loop->getBinder());
    if (!isLiteralAtLeast(loop->getLow(), 0) &&
        RuleToggles::enabled("d5-lower-bound")) {
      return kept("the lower bound is not an integer literal >= 0");
    }
    if (loop->getStep() != nullptr && !isLiteralAtLeast(loop->getStep(), 1) &&
        RuleToggles::enabled("d5-step")) {
      return kept("the step is not a positive integer literal");
    }
    auto *bound = dynamic_cast<ASTLengthExpr *>(loop->getHigh());
    if ((bound == nullptr ||
         BoundsFacts::baseKey(bound->getOperand(), sym) != key) &&
        RuleToggles::enabled("d5-same-bound")) {
      return kept("the bound is not #" + baseName(access->getBase()));
    }
    const Writes &writes = writesIn(loop);
    auto binderWrite = writes.find(indexDecl->getName());
    if (binderWrite != writes.end()) {
      return kept("the loop writes " + i + ": " + binderWrite->second.how +
                  " on line " + std::to_string(binderWrite->second.line));
    }
    auto baseWrite = writes.find(key->first->getName());
    if (baseWrite != writes.end()) {
      return kept("the loop writes " + varName(access->getBase()) + ": " +
                  baseWrite->second.how + " on line " +
                  std::to_string(baseWrite->second.line));
    }
    return BoundsFacts::Verdict{
        true, i + " in [" + render(loop->getLow()) + ", #" +
                  baseName(access->getBase()) + "); the loop writes neither " +
                  i + " nor " + varName(access->getBase())};
  }

  void walk(ASTNode *node, std::vector<ASTRangeForStmt *> &loops,
            bool inLambda) {
    if (auto *loop = dynamic_cast<ASTRangeForStmt *>(node)) {
      walk(loop->getLow(), loops, inLambda);
      walk(loop->getHigh(), loops, inLambda);
      if (loop->getStep() != nullptr) {
        walk(loop->getStep(), loops, inLambda);
      }
      planHoists(loop);
      loops.push_back(loop);
      walk(loop->getBody(), loops, inLambda);
      loops.pop_back();
      return;
    }
    if (auto *borrow = dynamic_cast<ASTBorrowExpr *>(node)) {
      if (auto *slot = dynamic_cast<ASTIndexExpr *>(borrow->getVar())) {
        slotBorrows.insert(slot);
      }
    }
    if (auto *access = dynamic_cast<ASTIndexExpr *>(node)) {
      auto verdict = judge(access, loops, inLambda);
      std::string shown = (slotBorrows.count(access) ? "&" : "") + render(access);
      facts.reportLines.push_back(
          fnName + " line " + std::to_string(access->getLine()) + ": " + shown +
          (verdict.proven ? " removed: " : " kept: ") + verdict.text);
      facts.verdicts[access] = verdict;
    }
    bool lambda = inLambda || dynamic_cast<ASTLambdaExpr *>(node) != nullptr;
    for (auto &child : node->getChildren()) {
      if (child != nullptr) {
        walk(child.get(), loops, lambda);
      }
    }
  }
};

std::shared_ptr<BoundsFacts> BoundsFacts::build(ASTProgram *ast,
                                                SymbolTable *sym) {
  std::shared_ptr<BoundsFacts> facts(new BoundsFacts());
  BoundsFactsBuilder(sym, *facts).run(ast);
  return facts;
}

const BoundsFacts::Verdict *BoundsFacts::verdictFor(ASTIndexExpr *access) const {
  auto it = verdicts.find(access);
  return it == verdicts.end() ? nullptr : &it->second;
}

bool BoundsFacts::isProven(ASTIndexExpr *access) const {
  const Verdict *v = verdictFor(access);
  return v != nullptr && v->proven;
}

const std::vector<BoundsFacts::Hoist> &
BoundsFacts::hoistsFor(ASTRangeForStmt *loop) const {
  static const std::vector<Hoist> none;
  auto it = hoists.find(loop);
  return it == hoists.end() ? none : it->second;
}

std::optional<BoundsFacts::BaseKey> BoundsFacts::baseKey(ASTExpr *base,
                                                         SymbolTable *sym) {
  if (auto *var = dynamic_cast<ASTVariableExpr *>(base)) {
    if (auto *decl = sym->resolve(var)) {
      return BaseKey{decl, false};
    }
  }
  if (auto *deref = dynamic_cast<ASTDeRefExpr *>(base)) {
    if (auto *var = dynamic_cast<ASTVariableExpr *>(deref->getPtr())) {
      if (auto *decl = sym->resolve(var)) {
        return BaseKey{decl, true};
      }
    }
  }
  return std::nullopt;
}

void BoundsFacts::print(std::ostream &out) const {
  for (auto &line : reportLines) {
    out << line << "\n";
  }
}
