; mm_lanes_cs: every function of Metal's over the lanes of a SIMD group or a quad.
; Hand-written, ours, MIT; the metadata's shape is Apple's convention, as in mm_ballot_cs.ll.
source_filename = "mm_lanes_cs"
target datalayout = "e-p:64:64:64-i1:8:8-i8:8:8-i16:16:16-i32:32:32-i64:64:64-f32:32:32-f64:64:64-v16:16:16-v24:32:32-v32:32:32-v48:64:64-v64:64:64-v96:128:128-v128:128:128-v192:256:256-v256:256:256-v512:512:512-v1024:1024:1024-n8:16:32"
target triple = "air64-apple-ios16.5.0"

declare float @air.quad_max.f32(float)
declare float @air.quad_min.f32(float)
declare float @air.quad_prefix_exclusive_product.f32(float)
declare float @air.quad_prefix_exclusive_sum.f32(float)
declare float @air.quad_prefix_inclusive_product.f32(float)
declare float @air.quad_prefix_inclusive_sum.f32(float)
declare float @air.quad_product.f32(float)
declare float @air.quad_sum.f32(float)
declare float @air.simd_max.f32(float)
declare float @air.simd_min.f32(float)
declare float @air.simd_prefix_exclusive_product.f32(float)
declare float @air.simd_prefix_exclusive_sum.f32(float)
declare float @air.simd_prefix_inclusive_product.f32(float)
declare float @air.simd_prefix_inclusive_sum.f32(float)
declare float @air.simd_product.f32(float)
declare float @air.simd_sum.f32(float)
declare i1 @air.quad_all(i1)
declare i1 @air.quad_any(i1)
declare i1 @air.quad_is_first()
declare i1 @air.quad_vote_all.i16(i16)
declare i1 @air.quad_vote_any.i16(i16)
declare i1 @air.simd_all(i1)
declare i1 @air.simd_any(i1)
declare i1 @air.simd_is_first()
declare i1 @air.simd_vote_all.i64(i64)
declare i1 @air.simd_vote_any.i64(i64)
declare i16 @air.quad_active_threads_mask.i16()
declare i16 @air.quad_ballot.i16(i1)
declare i32 @air.quad_and.u.i32(i32)
declare i32 @air.quad_broadcast_first.u.i32(i32)
declare i32 @air.quad_max.u.i32(i32)
declare i32 @air.quad_min.u.i32(i32)
declare i32 @air.quad_or.u.i32(i32)
declare i32 @air.quad_prefix_exclusive_product.u.i32(i32)
declare i32 @air.quad_prefix_exclusive_sum.u.i32(i32)
declare i32 @air.quad_prefix_inclusive_product.u.i32(i32)
declare i32 @air.quad_prefix_inclusive_sum.u.i32(i32)
declare i32 @air.quad_product.u.i32(i32)
declare i32 @air.quad_shuffle_and_fill_down.i32(i32, i32, i16, i16)
declare i32 @air.quad_shuffle_and_fill_up.i32(i32, i32, i16, i16)
declare i32 @air.quad_shuffle_rotate_down.i32(i32, i16)
declare i32 @air.quad_shuffle_rotate_up.i32(i32, i16)
declare i32 @air.quad_sum.u.i32(i32)
declare i32 @air.quad_xor.u.i32(i32)
declare i32 @air.simd_and.u.i32(i32)
declare i32 @air.simd_broadcast_first.u.i32(i32)
declare i32 @air.simd_max.u.i32(i32)
declare i32 @air.simd_min.u.i32(i32)
declare i32 @air.simd_or.u.i32(i32)
declare i32 @air.simd_prefix_exclusive_product.u.i32(i32)
declare i32 @air.simd_prefix_exclusive_sum.u.i32(i32)
declare i32 @air.simd_prefix_inclusive_product.u.i32(i32)
declare i32 @air.simd_prefix_inclusive_sum.u.i32(i32)
declare i32 @air.simd_product.u.i32(i32)
declare i32 @air.simd_shuffle_and_fill_down.i32(i32, i32, i16, i16)
declare i32 @air.simd_shuffle_and_fill_up.i32(i32, i32, i16, i16)
declare i32 @air.simd_shuffle_rotate_down.i32(i32, i16)
declare i32 @air.simd_shuffle_rotate_up.i32(i32, i16)
declare i32 @air.simd_sum.u.i32(i32)
declare i32 @air.simd_xor.u.i32(i32)
declare i64 @air.simd_active_threads_mask.i64()
declare i64 @air.simd_ballot.i64(i1)

define void @mm_lanes_cs(ptr addrspace(1) %out, i32 %gid) local_unnamed_addr {
  %f0 = uitofp i32 %gid to float
  %f = fmul float %f0, 7.812500e-03
  %b = icmp ugt i32 %gid, 5
  %xy = insertelement <2 x i32> zeroinitializer, i32 %gid, i32 0
  %xyz = insertelement <3 x i32> zeroinitializer, i32 %gid, i32 0
  %r0 = tail call i32 @air.simd_sum.u.i32(i32 %gid)
  %w0 = add i32 %r0, 0
  %p0 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 0
  store i32 %w0, ptr addrspace(1) %p0, align 4
  %r1 = tail call float @air.simd_sum.f32(float %f)
  %w1 = bitcast float %r1 to i32
  %p1 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 1
  store i32 %w1, ptr addrspace(1) %p1, align 4
  %r2 = tail call i32 @air.simd_product.u.i32(i32 %gid)
  %w2 = add i32 %r2, 0
  %p2 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 2
  store i32 %w2, ptr addrspace(1) %p2, align 4
  %r3 = tail call float @air.simd_product.f32(float %f)
  %w3 = bitcast float %r3 to i32
  %p3 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 3
  store i32 %w3, ptr addrspace(1) %p3, align 4
  %r4 = tail call i32 @air.simd_min.u.i32(i32 %gid)
  %w4 = add i32 %r4, 0
  %p4 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 4
  store i32 %w4, ptr addrspace(1) %p4, align 4
  %r5 = tail call float @air.simd_min.f32(float %f)
  %w5 = bitcast float %r5 to i32
  %p5 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 5
  store i32 %w5, ptr addrspace(1) %p5, align 4
  %r6 = tail call i32 @air.simd_max.u.i32(i32 %gid)
  %w6 = add i32 %r6, 0
  %p6 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 6
  store i32 %w6, ptr addrspace(1) %p6, align 4
  %r7 = tail call float @air.simd_max.f32(float %f)
  %w7 = bitcast float %r7 to i32
  %p7 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 7
  store i32 %w7, ptr addrspace(1) %p7, align 4
  %r8 = tail call i32 @air.simd_and.u.i32(i32 %gid)
  %w8 = add i32 %r8, 0
  %p8 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 8
  store i32 %w8, ptr addrspace(1) %p8, align 4
  %r9 = tail call i32 @air.simd_or.u.i32(i32 %gid)
  %w9 = add i32 %r9, 0
  %p9 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 9
  store i32 %w9, ptr addrspace(1) %p9, align 4
  %r10 = tail call i32 @air.simd_xor.u.i32(i32 %gid)
  %w10 = add i32 %r10, 0
  %p10 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 10
  store i32 %w10, ptr addrspace(1) %p10, align 4
  %r11 = tail call i32 @air.simd_prefix_inclusive_sum.u.i32(i32 %gid)
  %w11 = add i32 %r11, 0
  %p11 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 11
  store i32 %w11, ptr addrspace(1) %p11, align 4
  %r12 = tail call float @air.simd_prefix_inclusive_sum.f32(float %f)
  %w12 = bitcast float %r12 to i32
  %p12 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 12
  store i32 %w12, ptr addrspace(1) %p12, align 4
  %r13 = tail call i32 @air.simd_prefix_exclusive_sum.u.i32(i32 %gid)
  %w13 = add i32 %r13, 0
  %p13 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 13
  store i32 %w13, ptr addrspace(1) %p13, align 4
  %r14 = tail call float @air.simd_prefix_exclusive_sum.f32(float %f)
  %w14 = bitcast float %r14 to i32
  %p14 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 14
  store i32 %w14, ptr addrspace(1) %p14, align 4
  %r15 = tail call i32 @air.simd_prefix_inclusive_product.u.i32(i32 %gid)
  %w15 = add i32 %r15, 0
  %p15 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 15
  store i32 %w15, ptr addrspace(1) %p15, align 4
  %r16 = tail call float @air.simd_prefix_inclusive_product.f32(float %f)
  %w16 = bitcast float %r16 to i32
  %p16 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 16
  store i32 %w16, ptr addrspace(1) %p16, align 4
  %r17 = tail call i32 @air.simd_prefix_exclusive_product.u.i32(i32 %gid)
  %w17 = add i32 %r17, 0
  %p17 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 17
  store i32 %w17, ptr addrspace(1) %p17, align 4
  %r18 = tail call float @air.simd_prefix_exclusive_product.f32(float %f)
  %w18 = bitcast float %r18 to i32
  %p18 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 18
  store i32 %w18, ptr addrspace(1) %p18, align 4
  %r19 = tail call i32 @air.simd_shuffle_and_fill_down.i32(i32 %gid, i32 7, i16 3, i16 4)
  %w19 = add i32 %r19, 0
  %p19 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 19
  store i32 %w19, ptr addrspace(1) %p19, align 4
  %r20 = tail call i32 @air.simd_shuffle_rotate_down.i32(i32 %gid, i16 3)
  %w20 = add i32 %r20, 0
  %p20 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 20
  store i32 %w20, ptr addrspace(1) %p20, align 4
  %r21 = tail call i32 @air.simd_shuffle_and_fill_up.i32(i32 %gid, i32 7, i16 3, i16 4)
  %w21 = add i32 %r21, 0
  %p21 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 21
  store i32 %w21, ptr addrspace(1) %p21, align 4
  %r22 = tail call i32 @air.simd_shuffle_rotate_up.i32(i32 %gid, i16 3)
  %w22 = add i32 %r22, 0
  %p22 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 22
  store i32 %w22, ptr addrspace(1) %p22, align 4
  %r23 = tail call i1 @air.simd_all(i1 %b)
  %w23 = zext i1 %r23 to i32
  %p23 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 23
  store i32 %w23, ptr addrspace(1) %p23, align 4
  %r24 = tail call i1 @air.simd_any(i1 %b)
  %w24 = zext i1 %r24 to i32
  %p24 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 24
  store i32 %w24, ptr addrspace(1) %p24, align 4
  %r25 = tail call i1 @air.simd_is_first()
  %w25 = zext i1 %r25 to i32
  %p25 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 25
  store i32 %w25, ptr addrspace(1) %p25, align 4
  %r26 = tail call i32 @air.simd_broadcast_first.u.i32(i32 %gid)
  %w26 = add i32 %r26, 0
  %p26 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 26
  store i32 %w26, ptr addrspace(1) %p26, align 4
  %r27 = tail call i32 @air.quad_sum.u.i32(i32 %gid)
  %w27 = add i32 %r27, 0
  %p27 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 27
  store i32 %w27, ptr addrspace(1) %p27, align 4
  %r28 = tail call float @air.quad_sum.f32(float %f)
  %w28 = bitcast float %r28 to i32
  %p28 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 28
  store i32 %w28, ptr addrspace(1) %p28, align 4
  %r29 = tail call i32 @air.quad_product.u.i32(i32 %gid)
  %w29 = add i32 %r29, 0
  %p29 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 29
  store i32 %w29, ptr addrspace(1) %p29, align 4
  %r30 = tail call float @air.quad_product.f32(float %f)
  %w30 = bitcast float %r30 to i32
  %p30 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 30
  store i32 %w30, ptr addrspace(1) %p30, align 4
  %r31 = tail call i32 @air.quad_min.u.i32(i32 %gid)
  %w31 = add i32 %r31, 0
  %p31 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 31
  store i32 %w31, ptr addrspace(1) %p31, align 4
  %r32 = tail call float @air.quad_min.f32(float %f)
  %w32 = bitcast float %r32 to i32
  %p32 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 32
  store i32 %w32, ptr addrspace(1) %p32, align 4
  %r33 = tail call i32 @air.quad_max.u.i32(i32 %gid)
  %w33 = add i32 %r33, 0
  %p33 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 33
  store i32 %w33, ptr addrspace(1) %p33, align 4
  %r34 = tail call float @air.quad_max.f32(float %f)
  %w34 = bitcast float %r34 to i32
  %p34 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 34
  store i32 %w34, ptr addrspace(1) %p34, align 4
  %r35 = tail call i32 @air.quad_and.u.i32(i32 %gid)
  %w35 = add i32 %r35, 0
  %p35 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 35
  store i32 %w35, ptr addrspace(1) %p35, align 4
  %r36 = tail call i32 @air.quad_or.u.i32(i32 %gid)
  %w36 = add i32 %r36, 0
  %p36 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 36
  store i32 %w36, ptr addrspace(1) %p36, align 4
  %r37 = tail call i32 @air.quad_xor.u.i32(i32 %gid)
  %w37 = add i32 %r37, 0
  %p37 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 37
  store i32 %w37, ptr addrspace(1) %p37, align 4
  %r38 = tail call i32 @air.quad_prefix_inclusive_sum.u.i32(i32 %gid)
  %w38 = add i32 %r38, 0
  %p38 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 38
  store i32 %w38, ptr addrspace(1) %p38, align 4
  %r39 = tail call float @air.quad_prefix_inclusive_sum.f32(float %f)
  %w39 = bitcast float %r39 to i32
  %p39 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 39
  store i32 %w39, ptr addrspace(1) %p39, align 4
  %r40 = tail call i32 @air.quad_prefix_exclusive_sum.u.i32(i32 %gid)
  %w40 = add i32 %r40, 0
  %p40 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 40
  store i32 %w40, ptr addrspace(1) %p40, align 4
  %r41 = tail call float @air.quad_prefix_exclusive_sum.f32(float %f)
  %w41 = bitcast float %r41 to i32
  %p41 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 41
  store i32 %w41, ptr addrspace(1) %p41, align 4
  %r42 = tail call i32 @air.quad_prefix_inclusive_product.u.i32(i32 %gid)
  %w42 = add i32 %r42, 0
  %p42 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 42
  store i32 %w42, ptr addrspace(1) %p42, align 4
  %r43 = tail call float @air.quad_prefix_inclusive_product.f32(float %f)
  %w43 = bitcast float %r43 to i32
  %p43 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 43
  store i32 %w43, ptr addrspace(1) %p43, align 4
  %r44 = tail call i32 @air.quad_prefix_exclusive_product.u.i32(i32 %gid)
  %w44 = add i32 %r44, 0
  %p44 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 44
  store i32 %w44, ptr addrspace(1) %p44, align 4
  %r45 = tail call float @air.quad_prefix_exclusive_product.f32(float %f)
  %w45 = bitcast float %r45 to i32
  %p45 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 45
  store i32 %w45, ptr addrspace(1) %p45, align 4
  %r46 = tail call i32 @air.quad_shuffle_and_fill_down.i32(i32 %gid, i32 7, i16 3, i16 4)
  %w46 = add i32 %r46, 0
  %p46 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 46
  store i32 %w46, ptr addrspace(1) %p46, align 4
  %r47 = tail call i32 @air.quad_shuffle_rotate_down.i32(i32 %gid, i16 3)
  %w47 = add i32 %r47, 0
  %p47 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 47
  store i32 %w47, ptr addrspace(1) %p47, align 4
  %r48 = tail call i32 @air.quad_shuffle_and_fill_up.i32(i32 %gid, i32 7, i16 3, i16 4)
  %w48 = add i32 %r48, 0
  %p48 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 48
  store i32 %w48, ptr addrspace(1) %p48, align 4
  %r49 = tail call i32 @air.quad_shuffle_rotate_up.i32(i32 %gid, i16 3)
  %w49 = add i32 %r49, 0
  %p49 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 49
  store i32 %w49, ptr addrspace(1) %p49, align 4
  %r50 = tail call i1 @air.quad_all(i1 %b)
  %w50 = zext i1 %r50 to i32
  %p50 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 50
  store i32 %w50, ptr addrspace(1) %p50, align 4
  %r51 = tail call i1 @air.quad_any(i1 %b)
  %w51 = zext i1 %r51 to i32
  %p51 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 51
  store i32 %w51, ptr addrspace(1) %p51, align 4
  %r52 = tail call i1 @air.quad_is_first()
  %w52 = zext i1 %r52 to i32
  %p52 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 52
  store i32 %w52, ptr addrspace(1) %p52, align 4
  %r53 = tail call i32 @air.quad_broadcast_first.u.i32(i32 %gid)
  %w53 = add i32 %r53, 0
  %p53 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 53
  store i32 %w53, ptr addrspace(1) %p53, align 4
  %r54 = tail call i64 @air.simd_active_threads_mask.i64()
  %w54 = trunc i64 %r54 to i32
  %p54 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 54
  store i32 %w54, ptr addrspace(1) %p54, align 4
  %r55 = tail call i64 @air.simd_ballot.i64(i1 %b)
  %w55 = trunc i64 %r55 to i32
  %p55 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 55
  store i32 %w55, ptr addrspace(1) %p55, align 4
  %r56 = tail call i16 @air.quad_active_threads_mask.i16()
  %w56 = zext i16 %r56 to i32
  %p56 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 56
  store i32 %w56, ptr addrspace(1) %p56, align 4
  %r57 = tail call i16 @air.quad_ballot.i16(i1 %b)
  %w57 = zext i16 %r57 to i32
  %p57 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 57
  store i32 %w57, ptr addrspace(1) %p57, align 4
  %r58 = tail call i1 @air.simd_vote_all.i64(i64 65535)
  %w58 = zext i1 %r58 to i32
  %p58 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 58
  store i32 %w58, ptr addrspace(1) %p58, align 4
  %r59 = tail call i1 @air.simd_vote_any.i64(i64 1)
  %w59 = zext i1 %r59 to i32
  %p59 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 59
  store i32 %w59, ptr addrspace(1) %p59, align 4
  %r60 = tail call i1 @air.quad_vote_all.i16(i16 15)
  %w60 = zext i1 %r60 to i32
  %p60 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 60
  store i32 %w60, ptr addrspace(1) %p60, align 4
  %r61 = tail call i1 @air.quad_vote_any.i16(i16 1)
  %w61 = zext i1 %r61 to i32
  %p61 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 61
  store i32 %w61, ptr addrspace(1) %p61, align 4
  ret void
}

!air.version = !{!0}
!air.language_version = !{!1}
!air.kernel = !{!2}

!0 = !{i32 2, i32 5, i32 0}
!1 = !{!"Metal", i32 3, i32 0, i32 0}
!2 = !{ptr @mm_lanes_cs, !3, !4}
!3 = !{}
!4 = !{!5, !6}
!5 = !{i32 0, !"air.buffer", !"air.location_index", i32 0, i32 1, !"air.read_write", !"air.address_space", i32 1, !"air.arg_type_size", i32 4, !"air.arg_type_align_size", i32 4, !"air.arg_type_name", !"uint", !"air.arg_name", !"out"}
!6 = !{i32 1, !"air.thread_position_in_grid", !"air.arg_type_name", !"uint", !"air.arg_name", !"gid"}
