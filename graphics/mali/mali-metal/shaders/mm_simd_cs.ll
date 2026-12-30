; mm_simd_cs: the kernel of System Check's metal.simd (its lanes, groups and width with it).
; Hand-written, ours, MIT; the metadata's shape is Apple's convention, as in mm_ballot_cs.ll.
source_filename = "mm_simd_cs"
target datalayout = "e-p:64:64:64-i1:8:8-i8:8:8-i16:16:16-i32:32:32-i64:64:64-f32:32:32-f64:64:64-v16:16:16-v24:32:32-v32:32:32-v48:64:64-v64:64:64-v96:128:128-v128:128:128-v192:256:256-v256:256:256-v512:512:512-v1024:1024:1024-n8:16:32"
target triple = "air64-apple-ios16.5.0"

declare float @air.quad_min.f32(float)
declare float @air.simd_max.f32(float)
declare i1 @air.simd_is_first()
declare i16 @air.get_simdgroup_size.i16()
declare i32 @air.quad_broadcast.u.i32(i32, i16)
declare i32 @air.quad_max.u.i32(i32)
declare i32 @air.quad_shuffle_down.u.i32(i32, i16)
declare i32 @air.quad_shuffle_up.u.i32(i32, i16)
declare i32 @air.quad_sum.u.i32(i32)
declare i32 @air.simd_and.u.i32(i32)
declare i32 @air.simd_broadcast.u.i32(i32, i16)
declare i32 @air.simd_max.u.i32(i32)
declare i32 @air.simd_min.u.i32(i32)
declare i32 @air.simd_or.u.i32(i32)
declare i32 @air.simd_prefix_exclusive_sum.u.i32(i32)
declare i32 @air.simd_prefix_inclusive_sum.u.i32(i32)
declare i32 @air.simd_product.u.i32(i32)
declare i32 @air.simd_shuffle_xor.u.i32(i32, i16)
declare i32 @air.simd_xor.u.i32(i32)

define void @mm_simd_cs(ptr addrspace(1) %out, i32 %gid, i32 %lane, i32 %sg, i32 %width) local_unnamed_addr {
  %f0 = uitofp i32 %gid to float
  %f = fmul float %f0, 7.812500e-03
  %first = icmp eq i32 %lane, 0
  %one = select i1 %first, i32 3, i32 1
  %l16 = and i32 %lane, 15
  %bit = shl i32 1, %l16
  %b = icmp ugt i32 %gid, 5
  %xy = insertelement <2 x i32> zeroinitializer, i32 %gid, i32 0
  %xyz = insertelement <3 x i32> zeroinitializer, i32 %gid, i32 0
  %r0 = tail call i32 @air.simd_min.u.i32(i32 %gid)
  %w0 = add i32 %r0, 0
  %p0 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 0
  store i32 %w0, ptr addrspace(1) %p0, align 4
  %r1 = tail call i32 @air.simd_max.u.i32(i32 %gid)
  %w1 = add i32 %r1, 0
  %p1 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 1
  store i32 %w1, ptr addrspace(1) %p1, align 4
  %r2 = tail call i32 @air.simd_product.u.i32(i32 %one)
  %w2 = add i32 %r2, 0
  %p2 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 2
  store i32 %w2, ptr addrspace(1) %p2, align 4
  %r3 = tail call i32 @air.simd_and.u.i32(i32 %gid)
  %w3 = add i32 %r3, 0
  %p3 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 3
  store i32 %w3, ptr addrspace(1) %p3, align 4
  %r4 = tail call i32 @air.simd_or.u.i32(i32 %bit)
  %w4 = add i32 %r4, 0
  %p4 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 4
  store i32 %w4, ptr addrspace(1) %p4, align 4
  %r5 = tail call i32 @air.simd_xor.u.i32(i32 %one)
  %w5 = add i32 %r5, 0
  %p5 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 5
  store i32 %w5, ptr addrspace(1) %p5, align 4
  %r6 = tail call i32 @air.simd_prefix_inclusive_sum.u.i32(i32 1)
  %w6 = add i32 %r6, 0
  %p6 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 6
  store i32 %w6, ptr addrspace(1) %p6, align 4
  %r7 = tail call i32 @air.simd_prefix_exclusive_sum.u.i32(i32 2)
  %w7 = add i32 %r7, 0
  %p7 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 7
  store i32 %w7, ptr addrspace(1) %p7, align 4
  %r8 = tail call i32 @air.quad_sum.u.i32(i32 %gid)
  %w8 = add i32 %r8, 0
  %p8 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 8
  store i32 %w8, ptr addrspace(1) %p8, align 4
  %r9 = tail call i32 @air.quad_max.u.i32(i32 %gid)
  %w9 = add i32 %r9, 0
  %p9 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 9
  store i32 %w9, ptr addrspace(1) %p9, align 4
  %r10 = tail call i32 @air.simd_broadcast.u.i32(i32 %gid, i16 0)
  %w10 = add i32 %r10, 0
  %p10 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 10
  store i32 %w10, ptr addrspace(1) %p10, align 4
  %r11 = tail call i32 @air.simd_shuffle_xor.u.i32(i32 %gid, i16 1)
  %w11 = add i32 %r11, 0
  %p11 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 11
  store i32 %w11, ptr addrspace(1) %p11, align 4
  %r12 = tail call i32 @air.quad_broadcast.u.i32(i32 %gid, i16 2)
  %w12 = add i32 %r12, 0
  %p12 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 12
  store i32 %w12, ptr addrspace(1) %p12, align 4
  %r13 = tail call i1 @air.simd_is_first()
  %w13 = zext i1 %r13 to i32
  %p13 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 13
  store i32 %w13, ptr addrspace(1) %p13, align 4
  %r14 = tail call float @air.simd_max.f32(float %f)
  %w14 = bitcast float %r14 to i32
  %p14 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 14
  store i32 %w14, ptr addrspace(1) %p14, align 4
  %r15 = tail call float @air.quad_min.f32(float %f)
  %w15 = bitcast float %r15 to i32
  %p15 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 15
  store i32 %w15, ptr addrspace(1) %p15, align 4
  %r16 = tail call i32 @air.quad_shuffle_down.u.i32(i32 %gid, i16 1)
  %w16 = add i32 %r16, 0
  %p16 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 16
  store i32 %w16, ptr addrspace(1) %p16, align 4
  %r17 = tail call i32 @air.quad_shuffle_up.u.i32(i32 %gid, i16 1)
  %w17 = add i32 %r17, 0
  %p17 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 17
  store i32 %w17, ptr addrspace(1) %p17, align 4
  %r18 = tail call i16 @air.get_simdgroup_size.i16()
  %w18 = zext i16 %r18 to i32
  %p18 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 18
  store i32 %w18, ptr addrspace(1) %p18, align 4
  %q0 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 40
  store i32 %sg, ptr addrspace(1) %q0, align 4
  %q1 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 41
  store i32 %width, ptr addrspace(1) %q1, align 4
  ret void
}

!air.version = !{!0}
!air.language_version = !{!1}
!air.kernel = !{!2}

!0 = !{i32 2, i32 5, i32 0}
!1 = !{!"Metal", i32 3, i32 0, i32 0}
!2 = !{ptr @mm_simd_cs, !3, !4}
!3 = !{}
!4 = !{!5, !6, !7, !8, !9}
!5 = !{i32 0, !"air.buffer", !"air.location_index", i32 0, i32 1, !"air.read_write", !"air.address_space", i32 1, !"air.arg_type_size", i32 4, !"air.arg_type_align_size", i32 4, !"air.arg_type_name", !"uint", !"air.arg_name", !"out"}
!6 = !{i32 1, !"air.thread_position_in_grid", !"air.arg_type_name", !"uint", !"air.arg_name", !"gid"}
!7 = !{i32 2, !"air.thread_index_in_simdgroup", !"air.arg_type_name", !"uint", !"air.arg_name", !"a0"}
!8 = !{i32 3, !"air.simdgroup_index_in_threadgroup", !"air.arg_type_name", !"uint", !"air.arg_name", !"a1"}
!9 = !{i32 4, !"air.threads_per_simdgroup", !"air.arg_type_name", !"uint", !"air.arg_name", !"a2"}
