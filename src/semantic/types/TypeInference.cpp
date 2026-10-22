#include <cassert>
#include <unordered_set>
#include "TypeInference.h"
#include "SymbolTable.h"
#include "ASTExpr.h"
#include "ASTLambdaExpr.h"
#include "ASTSeqForStmt.h"
#include "ASTVariableExpr.h"
#include "ASTVisitor.h"
#include "PolyTypeConstraintCollectVisitor.h"
#include "ReferenceMode.h"
#include "ReferenceType.h"
#include "TopBorrowRef.h"
#include "TopModeVar.h"
#include "TopMu.h"
#include "TopSumType.h"
#include "Unifier.h"
#include "TypeConstraint.h"
#include "TypeConstraintCollectVisitor.h"
#include "TypeConstraintVisitor.h"
#include "../SemanticLogging.h"
#include <memory>

/* Local name space for DFS visit variables */
namespace {
std::deque<ASTFunction *> sorted;
std::vector<ASTFunction *> unmarked;
} // namespace

/* DFS to compute call dependence assuming that the graph
 * does not have cycles.  The DFS updates the unmarked vector
 * which records the functions whose dependences have been computed.
 */
void topoVisit(CallGraph *cg, ASTFunction *f) {
  // If f is marked, i.e., not in unmarked, then backtrack DFS
  if (std::find(unmarked.begin(), unmarked.end(), f) == unmarked.end()) {
    return;
  }

  // remove it from unmarked
  auto fPosition = std::find(unmarked.begin(), unmarked.end(), f);
  assert(fPosition != unmarked.end()); // f must be in the unmarked list
  unmarked.erase(fPosition);

  // visit called functions
  for (auto c : cg->getCallees(f)) {
    topoVisit(cg, c);
  }

  // add it to sorted
  sorted.push_back(f);
}

/* Determine whether there is a call chain from function f to g.
 * To determine if a function is recursive call with f==g.
 * Uses a visited set to avoid infinite recursion on cyclic call graphs.
 */
static bool mayIndirectlyCallHelper(CallGraph *cg, ASTFunction *f,
                                    ASTFunction *g,
                                    std::unordered_set<ASTFunction *> &visited) {
  if (!visited.insert(f).second)
    return false; // already explored from f
  for (auto c : cg->getCallees(f)) {
    if (c == g)
      return true;
    if (mayIndirectlyCallHelper(cg, c, g, visited))
      return true;
  }
  return false;
}

bool mayIndirectlyCall(CallGraph *cg, ASTFunction *f, ASTFunction *g) {
  std::unordered_set<ASTFunction *> visited;
  return mayIndirectlyCallHelper(cg, f, g, visited);
}

// Topologically sort the set of functions based on the call graph.
std::deque<ASTFunction *> topoSort(CallGraph *cg,
                                   std::vector<ASTFunction *> funcs) {
  /* Initialize globals for sort DFS */
  sorted = std::deque<ASTFunction *>();
  unmarked = funcs;

  while (!unmarked.empty()) {
    auto f = unmarked.back();
    topoVisit(cg, f);
  }
  return sorted;
}

std::vector<ASTFunction *> recursiveFuncs(CallGraph *cg) {
  auto funcs = cg->getVertices();
  auto recursiveFuncs = std::vector<ASTFunction *>();
  for (auto f : funcs) {
    if (mayIndirectlyCall(cg, f, f)) {
      recursiveFuncs.push_back(f);
    }
  }
  return recursiveFuncs;
}

/* Filters the call graph to eliminate any functions that call, either
 * directly or indirectly, a recursive function.
 * Returns a topological ordering of functions in the filtered graph.
 */
std::deque<ASTFunction *> topoSortNonRecursive(CallGraph *cg) {
  auto recFuncs = recursiveFuncs(cg);

  // Filter functions that directly or indirectly call a recursive function
  auto nonRecursiveFuncs = std::vector<ASTFunction *>();
  for (auto f : cg->getVertices()) {
    bool filter = false;
    for (auto r : recFuncs) {
      if (f == r) {
        filter = true;
      } else {
        filter = mayIndirectlyCall(cg, f, r);
      }
      if (filter)
        break;
    }

    if (!filter) {
      nonRecursiveFuncs.push_back(f);
    }
  }

  // Topologically sort the graph comprised of the non-recursive functions.
  return topoSort(cg, nonRecursiveFuncs);
}

/*
 * Decide the binder of each sequence for in f, once f's constraints are
 * solved (D3-R16).  With T the solved element type and E the binder's type:
 * when T's class is known, E = borrow&T if T is Own and E = T if it is Copy.
 * While T is still a variable, the body decides: E = borrow&T if E is already
 * a reference, otherwise E = T (a generic body that keeps E is then judged at
 * each call, BorrowChecker). This must happen in f's round, before a caller
 * copies f's type.
 */
void decideLoopBinders(ASTFunction *f, SymbolTable *symbols,
                       Unifier &unifier,
                       const TypeInference::OwnPredicate &isOwn) {
  struct Loops : public ASTVisitor {
    std::vector<ASTSeqForStmt *> found;
    bool visit(ASTSeqForStmt *element) override {
      found.push_back(element);
      return true;
    }
  } loops;
  f->accept(&loops);

  for (auto *loop : loops.found) {
    auto *binder =
        symbols->getLocal(loop->getBinder()->getName(), f->getDecl());
    if (binder == nullptr) {
      continue; // LCOV_EXCL_LINE -- the symbol table declares every binder
    }
    auto binderVar = std::make_shared<TopVar>(binder);
    auto elementVar = TypeConstraintVisitor::elementVar(loop);

    auto element = unifier.inferred(elementVar);
    auto binderType =
        std::dynamic_pointer_cast<ReferenceType>(unifier.inferred(binderVar));
    bool alreadyReference =
        binderType != nullptr &&
        !(std::dynamic_pointer_cast<ReferenceMode>(binderType->getMode()) &&
          std::dynamic_pointer_cast<ReferenceMode>(binderType->getMode())
                  ->getMode() == ReferenceMode::Mode::Own);

    // T's class is unknown while T is a variable or a reference whose mode
    // is still a variable.
    auto elementRef = std::dynamic_pointer_cast<ReferenceType>(element);
    bool elementUnknown =
        std::dynamic_pointer_cast<TopVar>(element) != nullptr ||
        (elementRef != nullptr &&
         std::dynamic_pointer_cast<TopModeVar>(elementRef->getMode()) != nullptr);
    bool borrowBinder = elementUnknown ? alreadyReference
                                       : (isOwn && isOwn(element.get()));
    if (borrowBinder) {
      unifier.unify(binderVar, std::make_shared<TopBorrowRef>(elementVar));
    } else {
      unifier.unify(binderVar, elementVar);
    }
  }
}

/*
 * The returned unifier accounts for all of the program that is NOT
 * handled within the elements of the unifier map, i.e., is not
 * subjected to polymorphic type inference.
 */
std::shared_ptr<TypeInference> runPoly(ASTProgram *ast, SymbolTable *symbols,
                                       CallGraph *cg,
                                       const TypeInference::OwnPredicate &isOwn) {
  SEMANTIC_LOG(2, "type-inference") << "stage=polymorphic start";

  /* A single unifier is used for the staged polymorphic inference
   * and then the final monomorphic inference process.  The unifier
   * is solved after each stage, which corresponds to processing the
   * constraints of a non-recursive function.
   */
  auto unifier = std::make_shared<Unifier>();

  /* Generate and solve constraints for the non-recursive functions
   * in topological order for the call graph.
   */
  auto nonRecursiveFuncs = topoSortNonRecursive(cg);

  /* Auto-generalize: mark every non-recursive singleton-SCC function as
   * polymorphic so that call sites instantiate fresh type variables.
   */
  for (auto f : nonRecursiveFuncs)
    symbols->setPoly(f->getName());

  for (auto f : nonRecursiveFuncs) {
    SEMANTIC_LOG(2, "type-inference")
      << "function=" << f->getName() << " stage=polymorphic";

    PolyTypeConstraintCollectVisitor polyVisitor(symbols, cg, unifier);
    f->accept(&polyVisitor);

    unifier->add(polyVisitor.getCollectedConstraints());
    unifier->solve();
    decideLoopBinders(f, symbols, *unifier, isOwn);
  }

  SEMANTIC_LOG(2, "type-inference") << "stage=residual-monomorphic start";

  /* Iterate over functions those that are recursive, or that may directly
   * or indirectly call a recursive function, generate their constraints.
   */
  for (auto f : cg->getVertices()) {
    // Skip the functions for which polymorphic inference was applied
    if (std::find(nonRecursiveFuncs.begin(), nonRecursiveFuncs.end(), f) ==
        nonRecursiveFuncs.end()) {
      TypeConstraintCollectVisitor monoVisitor(symbols);
      f->accept(&monoVisitor);
      unifier->add(monoVisitor.getCollectedConstraints());
    }
  }

  /* Solve monomorphic constraints in combination with the
   * previously collected polymorphic constraints.
   */
  unifier->solve();
  for (auto f : cg->getVertices()) {
    if (std::find(nonRecursiveFuncs.begin(), nonRecursiveFuncs.end(), f) ==
        nonRecursiveFuncs.end()) {
      decideLoopBinders(f, symbols, *unifier, isOwn);
    }
  }

  return std::make_shared<TypeInference>(symbols, unifier);
}

/*
 * Performs monomorphic type inference on the entire program.
 */
std::shared_ptr<TypeInference> runMono(ASTProgram *ast, SymbolTable *symbols) {
  SEMANTIC_LOG(2, "type-inference") << "stage=monomorphic start";

  TypeConstraintCollectVisitor visitor(symbols);
  ast->accept(&visitor);

  SEMANTIC_LOG(2, "type-inference") << "stage=solve start";

  auto unifier = std::make_shared<Unifier>(visitor.getCollectedConstraints());
  unifier->solve();

  return std::make_shared<TypeInference>(symbols, unifier);
}

/*
 * This implementation collects the constraints and then solves them with a
 * unifier instance.  The unifier then records the inferred type results that
 * can be subsequently queried.
 */
std::shared_ptr<TypeInference> TypeInference::run(ASTProgram *ast,
                                                  CallGraph *cg,
                                                  SymbolTable *symbols,
                                                  OwnPredicate isOwn) {
  SEMANTIC_LOG(1, "type-inference") << "start";
  auto result = runPoly(ast, symbols, cg, isOwn);
  SEMANTIC_LOG(1, "type-inference")
      << "complete functions=" << symbols->getFunctions().size();
  return result;
}

std::shared_ptr<TopType> TypeInference::getInferredType(ASTDeclNode *node) {
  auto var = std::make_shared<TopVar>(node);
  return unifier->inferred(var);
};

std::shared_ptr<TopType> TypeInference::getInferredType(ASTExpr *node) {
  auto var = std::make_shared<TopVar>(node);
  return unifier->inferred(var);
};

/* A variable reference shares the type variable of its declaration (see
 * TypeConstraintVisitor::astToVar), so resolve it through the symbol table
 * in the given function scope before asking the unifier. */
std::shared_ptr<TopType> TypeInference::getInferredType(ASTExpr *node,
                                                        ASTDeclNode *scope) {
  if (auto *ve = dynamic_cast<ASTVariableExpr *>(node)) {
    if (auto *decl = symbols->resolve(ve)) {
      return getInferredType(decl); // a lambda parameter shadows a local
    }
    if (auto *decl = symbols->getLocal(ve->getName(), scope)) {
      return getInferredType(decl);
    }
    if (auto *decl = symbols->getFunction(ve->getName())) {
      return getInferredType(decl);
    }
  }
  return getInferredType(node);
};

std::string TypeInference::getInferredTypeDisplay(ASTSumTypeDecl *node) {
  std::ostringstream s;
  auto firstVariant = true;
  for (auto *variant : node->getVariants()) {
    if (!firstVariant)
      s << " | ";
    firstVariant = false;
    s << variant->getTag();

    auto params = variant->getParams();
    if (params.empty())
      continue;

    s << "(";
    for (std::size_t i = 0; i < params.size(); ++i) {
      if (i > 0)
        s << ", ";
      auto payload = getInferredType(params[i]);
      if (auto *sum = dynamic_cast<TopSumType *>(payload.get())) {
        s << sum->getTypeName();
      } else if (auto *mu = dynamic_cast<TopMu *>(payload.get())) {
        if (auto *sum = dynamic_cast<TopSumType *>(mu->getT().get()))
          s << sum->getTypeName();
        else
          s << *payload;
      } else {
        s << *payload;
      }
    }
    s << ")";
  }
  return s.str();
}

void TypeInference::print(std::ostream &s) {
  auto typeNames = symbols->getSumTypes();
  if (!typeNames.empty()) {
    s << "\nTypes : {\n";
    const char *sep = "  ";
    for (const auto &name : typeNames) {
      auto *type = symbols->getSumType(name);
      s << sep << name << " : " << getInferredTypeDisplay(type);
      sep = ",\n  ";
    }
    s << "\n}\n";
  }

  s << "\nFunctions : {\n";
  const char *sep = "  ";
  for (auto f : symbols->getFunctions()) {
    s << sep << f->getName() << " : " << *getInferredType(f);
    sep = ",\n  ";
  }
  s << "\n}\n";

  // Lambdas, designated as --psym designates them (D3-R23).
  const auto &lambdas = symbols->getLambdas();
  if (!lambdas.empty()) {
    s << "\nLambdas : {\n";
    sep = "  ";
    for (auto *lambda : lambdas) {
      s << sep << SymbolTable::lambdaLabel(lambda) << " : "
        << *getInferredType(lambda);
      sep = ",\n  ";
    }
    s << "\n}\n";
  }

  for (auto f : symbols->getFunctions()) {
    s << "\nLocals for function " + f->getName() + " : {\n";
    sep = "  ";
    for (auto l : symbols->getLocals(f)) {
      s << sep << l->getName() << " : " << *getInferredType(l);
      sep = ",\n  ";
    }
    s << "\n}\n";
  }

  for (auto *lambda : lambdas) {
    s << "\nParams for lambda " << SymbolTable::lambdaLabel(lambda)
      << " : {\n";
    sep = "  ";
    for (auto *param : lambda->getParams()) {
      s << sep << param->getName() << " : " << *getInferredType(param);
      sep = ",\n  ";
    }
    s << "\n}\n";
  }
}
