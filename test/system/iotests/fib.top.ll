; ModuleID = 'test/system/iotests/fib.top'
source_filename = "test/system/iotests/fib.top"
target datalayout = "e-m:o-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-n32:64-S128-Fn32"
target triple = "arm64-apple-darwin27.0.0"

@_top_num_inputs = local_unnamed_addr constant i64 1
@_top_input_array = common local_unnamed_addr global [1 x i64] zeroinitializer

; Function Attrs: nofree norecurse nosync nounwind memory(read, argmem: none, inaccessiblemem: none, target_mem0: none, target_mem1: none)
define i64 @_top_main() local_unnamed_addr #0 {
entry:
  %topinput0 = load i64, ptr @_top_input_array, align 8
  %compare.gt13.i = icmp sgt i64 %topinput0, 1
  br i1 %compare.gt13.i, label %body1.i, label %fib.exit

body1.i:                                          ; preds = %entry, %body1.i
  %f1.016.i = phi i64 [ %f2.015.i, %body1.i ], [ 1, %entry ]
  %f2.015.i = phi i64 [ %add.i, %body1.i ], [ 1, %entry ]
  %i.014.i = phi i64 [ %subtract.i, %body1.i ], [ %topinput0, %entry ]
  %add.i = add i64 %f2.015.i, %f1.016.i
  %subtract.i = add nsw i64 %i.014.i, -1
  %compare.gt.i = icmp samesign ugt i64 %i.014.i, 2
  br i1 %compare.gt.i, label %body1.i, label %fib.exit

fib.exit:                                         ; preds = %body1.i, %entry
  %f2.0.lcssa.i = phi i64 [ 1, %entry ], [ %add.i, %body1.i ]
  ret i64 %f2.0.lcssa.i
}

attributes #0 = { nofree norecurse nosync nounwind memory(read, argmem: none, inaccessiblemem: none, target_mem0: none, target_mem1: none) }
