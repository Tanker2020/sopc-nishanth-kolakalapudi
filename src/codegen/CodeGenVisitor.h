#pragma once

#include "CodeGenContext.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Value.h"
#include <map>
#include <utility>

#include <memory>
#include <string>

// Forward-declare all AST node types to avoid pulling in AST headers.
class ASTAllocExpr;
class ASTAssignStmt;
class ASTBinaryExpr;
class ASTBlockStmt;
class ASTCaseArm;
class ASTCaseStmt;
class ASTDeclNode;
class ASTDeclStmt;
class ASTDeRefExpr;
 class ASTDestroyStmt;
class ASTErrorStmt;
class ASTExpr;
class ASTFunAppExpr;
class ASTFunction;
class ASTIfStmt;
class ASTInputExpr;
class ASTNode;
class ASTNumberExpr;
class ASTOutputStmt;
class ASTPattern;
class ASTProgram;
class ASTBorrowExpr;
class ASTReturnStmt;
class ASTSumCtorExpr;
class ASTVariableExpr;
class ASTWhileStmt;
class ASTSeqLitExpr;
class ASTIndexExpr;
class ASTSliceExpr;
class ASTLengthExpr;
class ASTRangeForStmt;
class ASTSeqForStmt;
class ASTLambdaExpr;
class SemanticAnalysis;
class TopType;

/*! \class CodeGenVisitor
 *  \brief Walks an AST and emits LLVM IR into a CodeGenContext.
 *
 *  All LLVM-specific code generation logic lives here.  The AST node
 *  hierarchy is kept clean of LLVM dependencies; this visitor provides the
 *  only bridge between the two.
 */
class CodeGenVisitor {
public:
  CodeGenVisitor() = default;

  /*! \brief Set the context for use during unit testing.
   *
   *  In normal operation the context is created by the top-level generate().
   *  Unit tests that call dispatch() directly need to supply a context first.
   */
  void setContext(CodeGenContext *ctx) { ctx_ = ctx; }

  /*! \brief Top-level entry point: compile an entire TOP program.
   *
   *  Initialises the CodeGenContext, visits every function, verifies the
   *  module, and returns it.
   */
  std::shared_ptr<llvm::Module> generate(ASTProgram *program,
                                         SemanticAnalysis *semanticAnalysis,
                                         const std::string &programName);

  /*! \brief Dispatch to the correct generate() overload for any AST node. */
  llvm::Value *dispatch(ASTNode *node);

  // -------------------------------------------------------------------------
  // Per-node generate() overloads — one per concrete AST node type.
  // -------------------------------------------------------------------------
  llvm::Value *generate(ASTFunction     *node);
  llvm::Value *generate(ASTNumberExpr   *node);
  llvm::Value *generate(ASTBinaryExpr   *node);
  llvm::Value *generate(ASTVariableExpr *node);
  llvm::Value *generate(ASTInputExpr    *node);
  llvm::Value *generate(ASTFunAppExpr   *node);
  llvm::Value *generate(ASTAllocExpr    *node);
  llvm::Value *generate(ASTBorrowExpr     *node);
  llvm::Value *generate(ASTDeRefExpr    *node);

  llvm::Value *generate(ASTDeclNode     *node);
  llvm::Value *generate(ASTDeclStmt     *node);
  llvm::Value *generate(ASTAssignStmt   *node);
  llvm::Value *generate(ASTBlockStmt    *node);
  llvm::Value *generate(ASTWhileStmt    *node);
  llvm::Value *generate(ASTIfStmt       *node);
  llvm::Value *generate(ASTOutputStmt   *node);
  llvm::Value *generate(ASTErrorStmt    *node);
  llvm::Value *generate(ASTReturnStmt   *node);
  llvm::Value *generate(ASTDestroyStmt  *node);
  llvm::Value *generate(ASTSumCtorExpr  *node);
  llvm::Value *generate(ASTCaseStmt     *node);

  // SOP (Deliverable 4): sequences, range/sequence loops, lambdas.
  llvm::Value *generate(ASTSeqLitExpr   *node);
  llvm::Value *generate(ASTIndexExpr    *node);
  llvm::Value *generate(ASTSliceExpr    *node);
  llvm::Value *generate(ASTLengthExpr   *node);
  llvm::Value *generate(ASTRangeForStmt *node);
  llvm::Value *generate(ASTSeqForStmt   *node);
  llvm::Value *generate(ASTLambdaExpr   *node);

private:
  // The context is created fresh for each top-level generate() call.
  CodeGenContext *ctx_ = nullptr;
  // Set during the top-level generate(); used by generate(ASTDestroyStmt*).
  SemanticAnalysis *semanticAnalysis_ = nullptr;

  /*! \brief Lazily declare free() in the module if not yet declared. */
  void ensureFreeDecl(CodeGenContext &ctx);

  /*! \brief Recursively emit free() calls for an owned value.
   *
   * \p ptrAsInt  An i64 holding the owning pointer value.
   * \p topType   The TopType of the owned value (expected to be TopOwningRef).
   */
  llvm::Value *emitCheckedDivision(llvm::Value *L, llvm::Value *R, int line,
                                   CodeGenContext &ctx);
  void emitDestroyValue(llvm::Value *ptrAsInt, TopType *topType,
                        CodeGenContext &ctx);

  // ---- SOP helpers (Deliverable 4) ---------------------------------------

  /*! \brief Fail the program unless \p ok holds: branch to a block that
   *  calls _top_error(-1) (which exits) and continue in a fresh block. */
  llvm::BranchInst *emitRuntimeCheck(llvm::Value *ok, const std::string &what,
                                     CodeGenContext &ctx,
                                     llvm::Function *failFn = nullptr);

  /*! \brief i64 sequence value -> pointer to its first word (the length). */
  llvm::Value *seqPtr(llvm::Value *seqInt, CodeGenContext &ctx);

  /*! \brief Address of element \p idx (0-based) of the sequence at \p ptr. */
  llvm::Value *seqElemAddr(llvm::Value *ptr, llvm::Value *idx,
                           CodeGenContext &ctx);

  /*! \brief Allocate a sequence of \p len elements (header word set). */
  llvm::Value *emitSeqAlloc(llvm::Value *len, CodeGenContext &ctx);

  /*! \brief Get or lazily generate the destroy function for a sequence type
   *  whose elements own something: destroy each element, then the block. */
  llvm::Function *getOrCreateSeqDestroyFn(TopType *seqType, CodeGenContext &ctx);

  /*! \brief If \p expr makes a fresh owned value that no variable will hold
   *  (a sequence literal, a slice, or a call), destroy \p value now. Used
   *  after the value has been read by #, [i], or [lo:hi]. */
  void freeIfTemporary(ASTExpr *expr, llvm::Value *value, CodeGenContext &ctx);

  /*! \brief Declare _top_error lazily (shared with the `error` statement). */
  llvm::Function *getErrorFn(CodeGenContext &ctx);

  /*! \brief D5: declare _top_bounds_error lazily. It behaves exactly like
   *  _top_error; only --count-checks builds call it (D5-R14). */
  llvm::Function *getBoundsErrorFn(CodeGenContext &ctx);

  /*! \brief D5 T2 (D5-R9, D5-R10): sequence handles read once before the
   *  innermost enclosing loop that hoists them, and the bound's length. Keyed
   *  by the base's variable and whether it is dereferenced. */
  std::map<std::pair<ASTDeclNode *, bool>, llvm::Value *> hoistedHandle_;
  std::map<std::pair<ASTDeclNode *, bool>, llvm::Value *> hoistedLength_;

  /*! \brief D5: the hoisted handle (and length, if any) for \p base. */
  llvm::Value *hoistedHandleFor(ASTExpr *base);
  llvm::Value *hoistedLengthFor(ASTExpr *base);

  /*! \brief Declare _top_closure_alloc lazily (runtime-owned closures). */
  llvm::Function *getClosureAllocFn(CodeGenContext &ctx);

  /*! \brief Number of named functions (entries of _top_ftable). A function
   *  value below this is a table index; anything else is a closure. */
  int64_t numNamedFunctions_ = 0;
  int lambdaCounter_ = 0;

  /*! \brief Get or lazily generate the recursive destroy function for a sum
   *         type, keyed by type name. Reads the tag, recursively destroys owned
   *         payload fields, then frees the box. Returns null for non-sum types.
   */
  llvm::Function *getOrCreateSumDestroyFn(TopType *sumType, CodeGenContext &ctx);

  /*! \brief Emit code to match a single pattern position within an arm.
   *
   * \p basePtr    Opaque pointer to the containing sum-type or record struct.
   * \p offset     GEP offset within basePtr (1 for first payload slot, etc.).
   * \p pat        The pattern to match.
   * \p paramDecl  The ASTDeclNode whose inferred type gives the slot's type
   *               (used for wildcard destruction on Own payloads; may be null).
   * \p failBB     Where to jump if the pattern test fails (nested-ctor only).
   * \p func       The containing LLVM function (for alloca / BB insertion).
   */
  /*! \brief Branch to \p failBB unless \p pat matches the payload at
   *  \p offset; no bindings, no frees. */
  void emitPatternTest(llvm::Value *basePtr, int64_t offset, ASTPattern *pat,
                       llvm::BasicBlock *failBB, llvm::Function *func,
                       CodeGenContext &ctx);

  /*! \brief Bind the variables of a pattern already known to match; in a
   *  \p consuming match, destroy discarded owned payloads and free nested
   *  boxes. */
  void emitPatternBind(llvm::Value *basePtr, int64_t offset, ASTPattern *pat,
                       ASTDeclNode *paramDecl, bool consuming,
                       llvm::Function *func, CodeGenContext &ctx);
};
