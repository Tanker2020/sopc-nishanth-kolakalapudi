// ===========================================================================
// CodeGenSOP.cpp -- Deliverable 4: code generation for SOP.
//
// Everything SOP adds to TOP's code generator lives in this file:
//   sequences      [a, b, c]   #s   s[i]   s[lo:hi]
//   loops          for (i : lo .. hi by k)     for (e : &s)
//   lambdas        (x) => body   and calls through lambda values
//   release        destroying sequences, including unnamed ones
//
// SEQUENCE LAYOUT (shared by every function below and the runtime):
//
//   a sequence value is an i64 holding the address of one heap block of
//   (1 + n) 8-byte words:
//
//       word 0      word 1   word 2        word n
//     +--------+--------+--------+ ... +--------+
//     |   n    |   e0   |   e1   |     | e(n-1) |
//     +--------+--------+--------+ ... +--------+
//
//   The length lives in the block itself, so every row of a nested sequence
//   carries its own length. An element that owns something (a row, an
//   alloc'd box) is stored as its own i64 address.
//
// LAMBDA VALUES:
//
//   A named function used as a value is its index in _top_ftable (as in
//   TOP). A lambda value is the address of a CLOSURE RECORD:
//
//     +-----------+--------+-----+--------+
//     | code ptr  | cap 1  | ... | cap k  |
//     +-----------+--------+-----+--------+
//
//   The code is a generated function  i64 _top_lambdaN(i64 env, args...)
//   that reads its captured values from env. A call through a value tells
//   the two apart at run time: an index is smaller than the number of
//   named functions, an address never is.
// ===========================================================================

#include "CodeGenVisitor.h"
#include "RuleToggles.h"

#include "AST.h"
#include "ASTVisitor.h"
#include "CodeGenContext.h"
#include "InternalError.h"
#include "OwnershipClassifier.h"
#include "OwnershipTypeRules.h"
#include "ReferenceMode.h"
#include "ReferenceType.h"
#include "SemanticAnalysis.h"
#include "TopMu.h"
#include "TopSeq.h"

#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Intrinsics.h"
#include "llvm/IR/Module.h"

#include "loguru.hpp"

#include <set>
#include <sstream>

namespace {

// A stack slot in the function's entry block (same helper as
// CodeGenVisitor.cpp; allocas belong in the entry block so LLVM can turn
// them into registers).
llvm::AllocaInst *entryAlloca(llvm::Function *fn, const std::string &name,
                              CodeGenContext &ctx) {
  llvm::IRBuilder<> tmp(&fn->getEntryBlock(), fn->getEntryBlock().begin());
  return tmp.CreateAlloca(llvm::Type::getInt64Ty(ctx.llvmContext), nullptr,
                          name);
}

llvm::ConstantInt *i64c(int64_t v, CodeGenContext &ctx) {
  return llvm::ConstantInt::get(llvm::Type::getInt64Ty(ctx.llvmContext), v,
                                true);
}

// Seq(T) behind a TopMu wrapper, or null.
TopSeq *asSeqType(TopType *t) {
  if (t == nullptr)
    return nullptr;
  if (auto *s = dynamic_cast<TopSeq *>(t))
    return s;
  if (auto *mu = dynamic_cast<TopMu *>(t))
    return asSeqType(mu->getT().get());
  return nullptr;
}

// True for a borrow&T type.
bool isBorrowType(TopType *t) {
  auto *ref = dynamic_cast<ReferenceType *>(t);
  if (ref == nullptr)
    return false;
  auto mode = std::dynamic_pointer_cast<ReferenceMode>(ref->getMode());
  return mode != nullptr && mode->getMode() == ReferenceMode::Mode::Borrow;
}

// An expression whose value is a fresh owner that no variable will hold
// when it is the operand of #, [i], or [lo:hi] (D3-R12): a literal, a
// slice (always a new copy), or a call returning an owner.
bool makesFreshOwner(ASTExpr *e) {
  return dynamic_cast<ASTSeqLitExpr *>(e) != nullptr ||
         dynamic_cast<ASTSliceExpr *>(e) != nullptr ||
         dynamic_cast<ASTFunAppExpr *>(e) != nullptr;
}

// Run `gen` with lValueGen off, then restore it. Sub-expressions of SOP
// nodes are always values, even when the node itself is an l-value
// (&s[i] needs s's VALUE, not s's stack slot).
template <typename F> auto asRValue(CodeGenContext &ctx, F gen) {
  bool saved = ctx.lValueGen;
  ctx.lValueGen = false;
  auto *v = gen();
  ctx.lValueGen = saved;
  return v;
}

} // namespace

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

llvm::Function *CodeGenVisitor::getErrorFn(CodeGenContext &ctx) {
  // Same declaration the `error` statement makes: i64 _top_error(i64).
  if (ctx.errorIntrinsic == nullptr) {
    auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);
    auto *FT = llvm::FunctionType::get(i64Ty, {i64Ty}, false);
    ctx.errorIntrinsic = llvm::Function::Create(
        FT, llvm::Function::ExternalLinkage, "_top_error", ctx.module.get());
  }
  return ctx.errorIntrinsic;
}

llvm::Function *CodeGenVisitor::getBoundsErrorFn(CodeGenContext &ctx) {
  // D5-R14: i64 _top_bounds_error(i64), declared exactly like _top_error so a
  // --count-checks build optimizes the same way. SOPCheckCounter finds the
  // index checks that survive optimization by this callee.
  if (auto *f = ctx.module->getFunction("_top_bounds_error"))
    return f;
  auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);
  auto *FT = llvm::FunctionType::get(i64Ty, {i64Ty}, false);
  return llvm::Function::Create(FT, llvm::Function::ExternalLinkage,
                                "_top_bounds_error", ctx.module.get());
}

llvm::Value *CodeGenVisitor::hoistedHandleFor(ASTExpr *base) {
  if (hoistedHandle_.empty())
    return nullptr;
  auto key = BoundsFacts::baseKey(base, semanticAnalysis_->getSymbolTable());
  if (!key)
    return nullptr;
  auto it = hoistedHandle_.find(*key);
  return it == hoistedHandle_.end() ? nullptr : it->second;
}

llvm::Value *CodeGenVisitor::hoistedLengthFor(ASTExpr *base) {
  if (hoistedLength_.empty())
    return nullptr;
  auto key = BoundsFacts::baseKey(base, semanticAnalysis_->getSymbolTable());
  if (!key)
    return nullptr;
  auto it = hoistedLength_.find(*key);
  return it == hoistedLength_.end() ? nullptr : it->second;
}

llvm::Function *CodeGenVisitor::getClosureAllocFn(CodeGenContext &ctx) {
  // ptr _top_closure_alloc(i64 words) -- in rtlib/top_rtlib.c.
  if (auto *f = ctx.module->getFunction("_top_closure_alloc"))
    return f;
  auto *FT = llvm::FunctionType::get(llvm::PointerType::get(ctx.llvmContext, 0),
                                     {llvm::Type::getInt64Ty(ctx.llvmContext)},
                                     false);
  return llvm::Function::Create(FT, llvm::Function::ExternalLinkage,
                                "_top_closure_alloc", ctx.module.get());
}

llvm::BranchInst *CodeGenVisitor::emitRuntimeCheck(llvm::Value *ok,
                                                   const std::string &what,
                                                   CodeGenContext &ctx,
                                                   llvm::Function *failFn) {
  // Same shape as the division check:
  //   br ok, what.ok, what.fail
  //   what.fail:  call _top_error(-1) ; unreachable    (exits with 255)
  //   what.ok:    ...code continues here
  auto &b = ctx.irBuilder;
  llvm::Function *fn = b.GetInsertBlock()->getParent();
  auto *failBB = llvm::BasicBlock::Create(ctx.llvmContext, what + ".fail", fn);
  auto *okBB = llvm::BasicBlock::Create(ctx.llvmContext, what + ".ok", fn);
  auto *branch = b.CreateCondBr(ok, okBB, failBB);

  b.SetInsertPoint(failBB);
  b.CreateCall(failFn != nullptr ? failFn : getErrorFn(ctx), {i64c(-1, ctx)});
  b.CreateUnreachable();

  b.SetInsertPoint(okBB);
  return branch;
}

llvm::Value *CodeGenVisitor::seqPtr(llvm::Value *seqInt, CodeGenContext &ctx) {
  return ctx.irBuilder.CreateIntToPtr(
      seqInt, llvm::PointerType::get(ctx.llvmContext, 0), "seq.ptr");
}

llvm::Value *CodeGenVisitor::seqElemAddr(llvm::Value *ptr, llvm::Value *idx,
                                         CodeGenContext &ctx) {
  // Element i is word (i + 1): word 0 is the length.
  auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);
  auto *word = ctx.irBuilder.CreateAdd(idx, i64c(1, ctx), "seq.word");
  return ctx.irBuilder.CreateInBoundsGEP(i64Ty, ptr, {word}, "seq.elem.addr");
}

llvm::Value *CodeGenVisitor::emitSeqAlloc(llvm::Value *len,
                                          CodeGenContext &ctx) {
  // calloc(len + 1, 8): one word for the length plus one per element.
  auto *words = ctx.irBuilder.CreateAdd(len, i64c(1, ctx), "seq.words");
  auto *ptr =
      ctx.irBuilder.CreateCall(ctx.callocFun, {words, i64c(8, ctx)}, "seq.alloc");
  ctx.irBuilder.CreateStore(len, ptr); // word 0 = length
  return ptr;
}

void CodeGenVisitor::freeIfTemporary(ASTExpr *expr, llvm::Value *value,
                                     CodeGenContext &ctx) {
  if (!RuleToggles::enabled("free-unnamed-sequence") || !makesFreshOwner(expr))
    return;
  auto type = semanticAnalysis_->getTypeResults()->getInferredType(expr);
  emitDestroyValue(value, type.get(), ctx);
}

// ---------------------------------------------------------------------------
// Destroying a sequence whose elements own something
// ---------------------------------------------------------------------------

llvm::Function *CodeGenVisitor::getOrCreateSeqDestroyFn(TopType *seqType,
                                                        CodeGenContext &ctx) {
  TopSeq *seq = asSeqType(seqType);
  std::ostringstream key;
  key << "seq:" << *seq;
  auto cached = ctx.sumDestroyFns.find(key.str());
  if (cached != ctx.sumDestroyFns.end())
    return cached->second;

  auto *voidTy = llvm::Type::getVoidTy(ctx.llvmContext);
  auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);
  auto *fn = llvm::Function::Create(
      llvm::FunctionType::get(voidTy, {i64Ty}, false),
      llvm::Function::InternalLinkage,
      "_top_destroy_seq" + std::to_string(ctx.sumDestroyFns.size()),
      ctx.module.get());
  fn->addFnAttr(llvm::Attribute::NoUnwind);
  ctx.sumDestroyFns[key.str()] = fn; // cache first: Seq(Seq(..)) recurses

  auto savedIP = ctx.irBuilder.saveIP();
  ensureFreeDecl(ctx);
  auto &b = ctx.irBuilder;

  //   entry:  p = block; n = p[0]; k = 0
  //   head:   k < n ? body : done
  //   body:   destroy element k; k = k + 1; -> head
  //   done:   free(p); ret
  auto *entry = llvm::BasicBlock::Create(ctx.llvmContext, "entry", fn);
  auto *head = llvm::BasicBlock::Create(ctx.llvmContext, "head", fn);
  auto *body = llvm::BasicBlock::Create(ctx.llvmContext, "body", fn);
  auto *done = llvm::BasicBlock::Create(ctx.llvmContext, "done", fn);

  b.SetInsertPoint(entry);
  auto *k = entryAlloca(fn, "k", ctx);
  auto *p = seqPtr(fn->getArg(0), ctx);
  auto *n = b.CreateLoad(i64Ty, p, "len");
  b.CreateStore(i64c(0, ctx), k);
  b.CreateBr(head);

  b.SetInsertPoint(head);
  auto *kv = b.CreateLoad(i64Ty, k, "k.val");
  b.CreateCondBr(b.CreateICmpSLT(kv, n, "more"), body, done);

  b.SetInsertPoint(body);
  auto *elem = b.CreateLoad(i64Ty, seqElemAddr(p, kv, ctx), "elem");
  emitDestroyValue(elem, seq->getElementType().get(), ctx);
  b.CreateStore(b.CreateAdd(kv, i64c(1, ctx), "k.next"), k);
  b.CreateBr(head);

  b.SetInsertPoint(done);
  b.CreateCall(ctx.freeFun, {p});
  b.CreateRetVoid();

  ctx.irBuilder.restoreIP(savedIP);
  return fn;
}

// ---------------------------------------------------------------------------
// [e1, ..., en]
// ---------------------------------------------------------------------------

llvm::Value *CodeGenVisitor::generate(ASTSeqLitExpr *node) {
  LOG_S(1) << "Generating code for " << *node;
  auto &ctx = *ctx_;

  // 1. Evaluate the elements left to right (each exactly once) ...
  std::vector<llvm::Value *> vals;
  for (auto *e : node->getElements()) {
    vals.push_back(asRValue(ctx, [&] { return dispatch(e); }));
  }
  // 2. ... then allocate the block and fill it.
  auto *ptr = emitSeqAlloc(i64c(static_cast<int64_t>(vals.size()), ctx), ctx);
  for (std::size_t i = 0; i < vals.size(); ++i) {
    ctx.irBuilder.CreateStore(
        vals[i], seqElemAddr(ptr, i64c(static_cast<int64_t>(i), ctx), ctx));
  }
  return ctx.irBuilder.CreatePtrToInt(
      ptr, llvm::Type::getInt64Ty(ctx.llvmContext), "seq.value");
}

// ---------------------------------------------------------------------------
// #e
// ---------------------------------------------------------------------------

llvm::Value *CodeGenVisitor::generate(ASTLengthExpr *node) {
  LOG_S(1) << "Generating code for " << *node;
  auto &ctx = *ctx_;
  // D5-R10: inside a loop bounded by #b, #b is the bound already computed.
  if (auto *len = hoistedLengthFor(node->getOperand()))
    return len;
  // D5-R9: a hoisted base uses the handle read before the loop.
  llvm::Value *seq = hoistedHandleFor(node->getOperand());
  if (seq == nullptr)
    seq = asRValue(ctx, [&] { return dispatch(node->getOperand()); });
  auto *len = ctx.irBuilder.CreateLoad(llvm::Type::getInt64Ty(ctx.llvmContext),
                                       seqPtr(seq, ctx), "seq.len");
  freeIfTemporary(node->getOperand(), seq, ctx); // #mk(), #[1,2], #s[1:3]
  return len;
}

// ---------------------------------------------------------------------------
// e[i]       (an l-value too: &s[i] passes the element's address)
// ---------------------------------------------------------------------------

llvm::Value *CodeGenVisitor::generate(ASTIndexExpr *node) {
  LOG_S(1) << "Generating code for " << *node;
  auto &ctx = *ctx_;
  auto &b = ctx.irBuilder;
  auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);
  bool wantAddress = ctx.lValueGen;

  // Base first, then index; each once. D5-R9: a hoisted base uses the
  // handle read before the loop.
  llvm::Value *seq = hoistedHandleFor(node->getBase());
  if (seq == nullptr)
    seq = asRValue(ctx, [&] { return dispatch(node->getBase()); });
  auto *idx = asRValue(ctx, [&] { return dispatch(node->getIndex()); });

  auto *p = seqPtr(seq, ctx);
  if (RuleToggles::enabled("bounds-check")) {
    // 0 <= i < n in ONE unsigned compare: a negative i, read as unsigned,
    // is larger than any length. D5-R10: under a bound #b, n is the bound.
    llvm::Value *len = hoistedLengthFor(node->getBase());
    if (len == nullptr)
      len = b.CreateLoad(i64Ty, p, "seq.len");
    const auto &opts = semanticAnalysis_->getSOPOptOptions();
    auto *branch = emitRuntimeCheck(
        b.CreateICmpULT(idx, len, "index.inbounds"), "index", ctx,
        opts.countChecks ? getBoundsErrorFn(ctx) : nullptr);
    // D5-R13: mark a check T1 proved can never fail; SOPBoundsCheckElim
    // removes marked branches in the default build.
    const auto *facts = semanticAnalysis_->getBoundsFacts();
    if (facts != nullptr && facts->isProven(node)) {
      auto &llctx = ctx.llvmContext;
      branch->setMetadata(
          "sop.bce",
          llvm::MDNode::get(llctx, llvm::MDString::get(
                                       llctx, facts->verdictFor(node)->text)));
    }
  }
  auto *addr = seqElemAddr(p, idx, ctx);
  if (wantAddress) {
    return addr; // &s[i]: the caller turns this into an i64 address
  }
  auto *val = b.CreateLoad(i64Ty, addr, "seq.elem");
  freeIfTemporary(node->getBase(), seq, ctx); // [7,8,9][0], mk()[0]
  return val;
}

// ---------------------------------------------------------------------------
// e[lo:hi]   (a new sequence holding a copy of the span)
// ---------------------------------------------------------------------------

llvm::Value *CodeGenVisitor::generate(ASTSliceExpr *node) {
  LOG_S(1) << "Generating code for " << *node;
  auto &ctx = *ctx_;
  auto &b = ctx.irBuilder;
  auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);

  // Base, then lo, then hi; each once. A missing lo is 0, a missing hi #e.
  auto *seq = asRValue(ctx, [&] { return dispatch(node->getBase()); });
  auto *p = seqPtr(seq, ctx);
  auto *len = b.CreateLoad(i64Ty, p, "seq.len");
  llvm::Value *lo =
      node->getStart() ? asRValue(ctx, [&] { return dispatch(node->getStart()); })
                       : static_cast<llvm::Value *>(i64c(0, ctx));
  llvm::Value *hi =
      node->getEnd() ? asRValue(ctx, [&] { return dispatch(node->getEnd()); })
                     : len;

  if (RuleToggles::enabled("bounds-check")) {
    // 0 <= lo <= hi <= n, as two unsigned compares:
    //   hi <=u n  gives 0 <= hi <= n,  then  lo <=u hi  gives 0 <= lo <= hi.
    auto *hiOk = b.CreateICmpULE(hi, len, "slice.hi.ok");
    auto *loOk = b.CreateICmpULE(lo, hi, "slice.lo.ok");
    emitRuntimeCheck(b.CreateAnd(hiOk, loOk, "slice.inbounds"), "slice", ctx);
  }

  // New block of (hi - lo) elements; copy the words over.
  auto *count = b.CreateSub(hi, lo, "slice.len");
  auto *out = emitSeqAlloc(count, ctx);
  b.CreateMemCpy(seqElemAddr(out, i64c(0, ctx), ctx), llvm::MaybeAlign(8),
                 seqElemAddr(p, lo, ctx), llvm::MaybeAlign(8),
                 b.CreateMul(count, i64c(8, ctx), "slice.bytes"));
  freeIfTemporary(node->getBase(), seq, ctx); // [1,2,3][0:2]
  return b.CreatePtrToInt(out, i64Ty, "slice.value");
}

// ---------------------------------------------------------------------------
// for (i : lo .. hi by step) body
// ---------------------------------------------------------------------------

llvm::Value *CodeGenVisitor::generate(ASTRangeForStmt *node) {
  LOG_S(1) << "Generating code for " << *node;
  auto &ctx = *ctx_;
  auto &b = ctx.irBuilder;
  auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);
  llvm::Function *fn = b.GetInsertBlock()->getParent();
  std::string n = std::to_string(++ctx.labelNum);

  // The binder's stack slot.
  ctx.lValueGen = true;
  llvm::Value *binder = dispatch(node->getBinder());
  ctx.lValueGen = false;

  // lo, hi, step: evaluated once each, in that order, before the loop.
  auto *lo = dispatch(node->getLow());
  auto *hi = dispatch(node->getHigh());
  llvm::Value *step = node->getStep() ? dispatch(node->getStep())
                                      : static_cast<llvm::Value *>(i64c(1, ctx));
  if (node->getStep() != nullptr && RuleToggles::enabled("range-step-check")) {
    emitRuntimeCheck(b.CreateICmpNE(step, i64c(0, ctx), "range.step.nonzero"),
                     "range.step", ctx);
  }
  auto *up = b.CreateICmpSGT(step, i64c(0, ctx), "range.up");

  // D5 T2 (D5-R9, D5-R10): read each stable base's handle once, here, after
  // lo/hi/step. Only the handle is read -- never through it -- so a loop that
  // runs zero times reads nothing new; the bound's length is `hi` itself.
  std::vector<std::pair<ASTDeclNode *, bool>> hoistedHere;
  const auto *facts = semanticAnalysis_->getBoundsFacts();
  if (facts != nullptr && semanticAnalysis_->getSOPOptOptions().hoist) {
    for (const auto &hoist : facts->hoistsFor(node)) {
      if (hoistedHandle_.count(hoist.key) > 0)
        continue; // an enclosing loop already holds it
      hoistedHandle_[hoist.key] =
          asRValue(ctx, [&] { return dispatch(hoist.base); });
      if (hoist.isBoundBase)
        hoistedLength_[hoist.key] = hi;
      hoistedHere.push_back(hoist.key);
    }
  }

  // A hidden counter drives the loop, so the body changing the binder (or
  // the variables lo/hi came from) cannot change how many times it runs.
  auto *counter = entryAlloca(fn, "range.counter" + n, ctx);
  b.CreateStore(lo, counter);

  auto *head = llvm::BasicBlock::Create(ctx.llvmContext, "range.head" + n, fn);
  auto *body = llvm::BasicBlock::Create(ctx.llvmContext, "range.body" + n, fn);
  auto *next = llvm::BasicBlock::Create(ctx.llvmContext, "range.next" + n, fn);
  auto *exit = llvm::BasicBlock::Create(ctx.llvmContext, "range.exit" + n, fn);
  b.CreateBr(head);

  // head: going up, continue while c < hi; going down, while c > hi.
  // (5 .. 0 going up runs zero times: a direction mismatch is not an error.)
  b.SetInsertPoint(head);
  auto *c = b.CreateLoad(i64Ty, counter, "range.c");
  auto *more = b.CreateSelect(up, b.CreateICmpSLT(c, hi, "range.below"),
                              b.CreateICmpSGT(c, hi, "range.above"),
                              "range.more");
  b.CreateCondBr(more, body, exit);

  // body: binder = counter, then the user's statements.
  b.SetInsertPoint(body);
  b.CreateStore(c, binder);
  dispatch(node->getBody());
  if (!b.GetInsertBlock()->getTerminator())
    b.CreateBr(next);

  // next: counter += step, but stop instead of wrapping past the largest
  // (or smallest) integer: llvm.sadd.with.overflow reports the wrap.
  b.SetInsertPoint(next);
  auto *cNow = b.CreateLoad(i64Ty, counter, "range.c.now");
  auto *res = b.CreateBinaryIntrinsic(llvm::Intrinsic::sadd_with_overflow, cNow,
                                      step, nullptr, "range.add");
  b.CreateStore(b.CreateExtractValue(res, 0, "range.c.next"), counter);
  b.CreateCondBr(b.CreateExtractValue(res, 1, "range.overflow"), exit, head);

  b.SetInsertPoint(exit);
  for (const auto &key : hoistedHere) {
    hoistedHandle_.erase(key);
    hoistedLength_.erase(key);
  }
  return b.CreateCall(ctx.nop);
}

// ---------------------------------------------------------------------------
// for (e : borrowed sequence) body
// ---------------------------------------------------------------------------

llvm::Value *CodeGenVisitor::generate(ASTSeqForStmt *node) {
  LOG_S(1) << "Generating code for " << *node;
  auto &ctx = *ctx_;
  auto &b = ctx.irBuilder;
  auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);
  llvm::Function *fn = b.GetInsertBlock()->getParent();
  std::string n = std::to_string(++ctx.labelNum);

  ctx.lValueGen = true;
  llvm::Value *binder = dispatch(node->getBinder());
  ctx.lValueGen = false;

  // The operand is a borrow&Seq(T) (D3-R15): the address of the place that
  // holds the sequence. Load through it once to reach the block.
  auto *borrow = dispatch(node->getSequence());
  auto *seq = b.CreateLoad(i64Ty, seqPtr(borrow, ctx), "seqfor.seq");
  auto *p = seqPtr(seq, ctx);
  auto *len = b.CreateLoad(i64Ty, p, "seqfor.len");

  // Owned elements: the binder is borrow&T (D3-R16), so it holds the
  // ADDRESS of the element's slot. Copy elements: it holds a copy.
  auto *binderDecl = semanticAnalysis_->getSymbolTable()->resolve(node->getBinder());
  auto binderType = semanticAnalysis_->getTypeResults()->getInferredType(binderDecl);
  bool binderIsBorrow = isBorrowType(binderType.get());

  auto *k = entryAlloca(fn, "seqfor.k" + n, ctx);
  b.CreateStore(i64c(0, ctx), k);
  auto *head = llvm::BasicBlock::Create(ctx.llvmContext, "seqfor.head" + n, fn);
  auto *body = llvm::BasicBlock::Create(ctx.llvmContext, "seqfor.body" + n, fn);
  auto *next = llvm::BasicBlock::Create(ctx.llvmContext, "seqfor.next" + n, fn);
  auto *exit = llvm::BasicBlock::Create(ctx.llvmContext, "seqfor.exit" + n, fn);
  b.CreateBr(head);

  b.SetInsertPoint(head);
  auto *kv = b.CreateLoad(i64Ty, k, "seqfor.k.val");
  b.CreateCondBr(b.CreateICmpSLT(kv, len, "seqfor.more"), body, exit);

  b.SetInsertPoint(body);
  auto *addr = seqElemAddr(p, kv, ctx);
  llvm::Value *bound = binderIsBorrow
                           ? b.CreatePtrToInt(addr, i64Ty, "seqfor.elem.addr")
                           : static_cast<llvm::Value *>(
                                 b.CreateLoad(i64Ty, addr, "seqfor.elem"));
  b.CreateStore(bound, binder);
  dispatch(node->getBody());
  if (!b.GetInsertBlock()->getTerminator())
    b.CreateBr(next);

  b.SetInsertPoint(next);
  b.CreateStore(b.CreateAdd(kv, i64c(1, ctx), "seqfor.k.next"), k);
  b.CreateBr(head);

  b.SetInsertPoint(exit);
  return b.CreateCall(ctx.nop);
}

// ---------------------------------------------------------------------------
// (x1, ..., xn) => body
// ---------------------------------------------------------------------------

llvm::Value *CodeGenVisitor::generate(ASTLambdaExpr *node) {
  LOG_S(1) << "Generating code for " << *node;
  auto &ctx = *ctx_;
  auto &b = ctx.irBuilder;
  auto *i64Ty = llvm::Type::getInt64Ty(ctx.llvmContext);
  auto *ptrTy = llvm::PointerType::get(ctx.llvmContext, 0);
  auto *symTab = semanticAnalysis_->getSymbolTable();

  // What the lambda captures: each enclosing local it names, once, in
  // source order. Captured values are Copy (D3-R28), so a copy is taken
  // now, when the lambda is evaluated.
  std::vector<ASTDeclNode *> caps;
  std::set<ASTDeclNode *> seen;
  for (auto &[use, decl] : OwnershipTypeRules::captures(symTab, node)) {
    if (seen.insert(decl).second)
      caps.push_back(decl);
  }

  // ---- 1. The lambda's code: i64 _top_lambdaN(i64 env, i64 x1, ...) ----
  std::vector<llvm::Type *> formals(1 + node->getParams().size(), i64Ty);
  auto *fn = llvm::Function::Create(
      llvm::FunctionType::get(i64Ty, formals, false),
      llvm::Function::InternalLinkage,
      "_top_lambda" + std::to_string(++lambdaCounter_), ctx.module.get());
  fn->getArg(0)->setName("env");

  // Generating another function: save where we were and what names meant.
  auto savedIP = b.saveIP();
  auto savedNames = ctx.namedValues;
  bool savedLValue = ctx.lValueGen;
  ctx.lValueGen = false;
  ctx.namedValues.clear();
  // D5: hoisted handles belong to the enclosing function's loop.
  auto savedHandles = std::move(hoistedHandle_);
  auto savedLengths = std::move(hoistedLength_);
  hoistedHandle_.clear();
  hoistedLength_.clear();

  b.SetInsertPoint(llvm::BasicBlock::Create(ctx.llvmContext, "entry", fn));
  // Captured values: word j+1 of the closure record (word 0 is the code).
  auto *env = b.CreateIntToPtr(fn->getArg(0), ptrTy, "env.ptr");
  for (std::size_t j = 0; j < caps.size(); ++j) {
    auto *slot = entryAlloca(fn, caps[j]->getName(), ctx);
    auto *addr = b.CreateInBoundsGEP(
        i64Ty, env, {i64c(static_cast<int64_t>(j + 1), ctx)}, "cap.addr");
    b.CreateStore(b.CreateLoad(i64Ty, addr, "cap." + caps[j]->getName()), slot);
    ctx.namedValues[caps[j]->getName()] = slot;
  }
  // Parameters: one stack slot each, as for a named function. A parameter
  // shadows a capture of the same name.
  unsigned ai = 1;
  for (auto *param : node->getParams()) {
    auto *arg = fn->getArg(ai++);
    arg->setName(param->getName());
    auto *slot = entryAlloca(fn, param->getName(), ctx);
    b.CreateStore(arg, slot);
    ctx.namedValues[param->getName()] = slot;
  }

  auto *result = dispatch(node->getBody());
  if (result == nullptr) {
    throw InternalError("failed to generate the body of a lambda"); // LCOV_EXCL_LINE
  }
  // D3-R27: an owned parameter the body did not move on is released when
  // the lambda returns -- after the result is computed (it may read it).
  const auto *plan = semanticAnalysis_->getDestructionPlan();
  if (plan != nullptr) {
    auto it = plan->lambdaAtExit.find(node);
    if (it != plan->lambdaAtExit.end()) {
      for (auto *param : it->second) {
        auto *v = b.CreateLoad(i64Ty, ctx.namedValues[param->getName()],
                               param->getName() + ".val");
        auto type = semanticAnalysis_->getTypeResults()->getInferredType(param);
        emitDestroyValue(v, type.get(), ctx);
      }
    }
  }
  b.CreateRet(result);

  // Back to the function that contains the lambda.
  b.restoreIP(savedIP);
  ctx.namedValues = savedNames;
  ctx.lValueGen = savedLValue;
  hoistedHandle_ = std::move(savedHandles);
  hoistedLength_ = std::move(savedLengths);

  // ---- 2. The lambda's value: the address of its closure record ----
  if (caps.empty()) {
    // Nothing captured: the record never changes, so it is a constant
    // global -- no allocation, nothing to release.
    auto *recTy = llvm::ArrayType::get(ptrTy, 1);
    auto *rec = new llvm::GlobalVariable(
        *ctx.module, recTy, true, llvm::GlobalValue::InternalLinkage,
        llvm::ConstantArray::get(recTy, {fn}), fn->getName() + ".closure");
    return b.CreatePtrToInt(rec, i64Ty, "lambda.value");
  }
  // Captures: a record made at run time by the runtime, which keeps it
  // until the program ends (a lambda is Copy, so it has no single owner
  // who could free it earlier).
  auto *rec = b.CreateCall(getClosureAllocFn(ctx),
                           {i64c(static_cast<int64_t>(1 + caps.size()), ctx)},
                           "closure");
  b.CreateStore(fn, rec); // word 0: the code
  for (std::size_t j = 0; j < caps.size(); ++j) {
    auto *capVal = b.CreateLoad(i64Ty, ctx.namedValues[caps[j]->getName()],
                                caps[j]->getName());
    b.CreateStore(capVal,
                  b.CreateInBoundsGEP(i64Ty, rec,
                                      {i64c(static_cast<int64_t>(j + 1), ctx)},
                                      "closure.cap.addr"));
  }
  return b.CreatePtrToInt(rec, i64Ty, "lambda.value");
}
