; mm_more_cs: the functions of Metal's and of LLVM's that the front end took last.
; Hand-written, ours, MIT; the metadata's shape is Apple's convention, as in mm_ballot_cs.ll.
source_filename = "mm_more_cs"
target datalayout = "e-p:64:64:64-i1:8:8-i8:8:8-i16:16:16-i32:32:32-i64:64:64-f32:32:32-f64:64:64-v16:16:16-v24:32:32-v32:32:32-v48:64:64-v64:64:64-v96:128:128-v128:128:128-v192:256:256-v256:256:256-v512:512:512-v1024:1024:1024-n8:16:32"
target triple = "air64-apple-ios16.5.0"

declare <4 x float> @air.unpack.snorm.rgb10a2.v4f32(i32)
declare <4 x float> @air.unpack.unorm.rgb10a2.v4f32(i32)
declare <4 x float> @air.unpack.unorm4x8.srgb.v4f32(i32)
declare float @air.atanh.f32(float)
declare float @air.fast_acosh.f32(float)
declare float @air.fast_asinh.f32(float)
declare float @air.fast_atanh.f32(float)
declare float @air.fast_tanpi.f32(float)
declare float @air.nextafter.f32(float, float)
declare float @air.tanpi.f32(float)
declare float @llvm.ceil.f32(float)
declare float @llvm.copysign.f32(float, float)
declare float @llvm.floor.f32(float)
declare float @llvm.maxnum.f32(float, float)
declare float @llvm.minnum.f32(float, float)
declare float @llvm.rint.f32(float)
declare float @llvm.sqrt.f32(float)
declare float @llvm.trunc.f32(float)
declare i32 @air.hadd.s.i32(i32, i32)
declare i32 @air.hadd.u.i32(i32, i32)
declare i32 @air.ilogb.i32.f32(float)
declare i32 @air.mad24.s.i32(i32, i32, i32)
declare i32 @air.mad24.u.i32(i32, i32, i32)
declare i32 @air.mad_hi.s.i32(i32, i32, i32)
declare i32 @air.mad_hi.u.i32(i32, i32, i32)
declare i32 @air.max3.s.i32(i32, i32, i32)
declare i32 @air.max3.u.i32(i32, i32, i32)
declare i32 @air.min3.s.i32(i32, i32, i32)
declare i32 @air.min3.u.i32(i32, i32, i32)
declare i32 @air.mul24.s.i32(i32, i32)
declare i32 @air.mul24.u.i32(i32, i32)
declare i32 @air.pack.snorm.rgb10a2.v4f32(<4 x float>)
declare i32 @air.pack.unorm.rgb10a2.v4f32(<4 x float>)
declare i32 @air.pack.unorm4x8.srgb.v4f32(<4 x float>)
declare i32 @air.rhadd.s.i32(i32, i32)
declare i32 @air.rhadd.u.i32(i32, i32)
declare i32 @llvm.abs.i32(i32, i1)
declare i32 @llvm.bitreverse.i32(i32)
declare i32 @llvm.bswap.i32(i32)
declare i32 @llvm.ctlz.i32(i32, i1)
declare i32 @llvm.ctpop.i32(i32)
declare i32 @llvm.cttz.i32(i32, i1)
declare i32 @llvm.fshl.i32(i32, i32, i32)
declare i32 @llvm.fshr.i32(i32, i32, i32)
declare i32 @llvm.sadd.sat.i32(i32, i32)
declare i32 @llvm.ssub.sat.i32(i32, i32)
declare i32 @llvm.uadd.sat.i32(i32, i32)
declare i32 @llvm.usub.sat.i32(i32, i32)
declare i32 @llvm.vector.reduce.add.v4i32(<4 x i32>)
declare i32 @llvm.vector.reduce.or.v4i32(<4 x i32>)
declare i32 @llvm.vector.reduce.umax.v4i32(<4 x i32>)

define void @mm_more_cs(ptr addrspace(1) %out, i32 %gid) local_unnamed_addr {
  %f0 = uitofp i32 %gid to float
  %f = fmul float %f0, 7.812500e-03
  %b = icmp ugt i32 %gid, 5
  %xy = insertelement <2 x i32> zeroinitializer, i32 %gid, i32 0
  %xyz = insertelement <3 x i32> zeroinitializer, i32 %gid, i32 0
  %r0 = tail call float @air.fast_asinh.f32(float %f)
  %w0 = bitcast float %r0 to i32
  %p0 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 0
  store i32 %w0, ptr addrspace(1) %p0, align 4
  %r1 = tail call float @air.fast_acosh.f32(float %f)
  %w1 = bitcast float %r1 to i32
  %p1 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 1
  store i32 %w1, ptr addrspace(1) %p1, align 4
  %r2 = tail call float @air.fast_atanh.f32(float %f)
  %w2 = bitcast float %r2 to i32
  %p2 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 2
  store i32 %w2, ptr addrspace(1) %p2, align 4
  %r3 = tail call float @air.atanh.f32(float %f)
  %w3 = bitcast float %r3 to i32
  %p3 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 3
  store i32 %w3, ptr addrspace(1) %p3, align 4
  %r4 = tail call float @air.tanpi.f32(float %f)
  %w4 = bitcast float %r4 to i32
  %p4 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 4
  store i32 %w4, ptr addrspace(1) %p4, align 4
  %r5 = tail call float @air.fast_tanpi.f32(float %f)
  %w5 = bitcast float %r5 to i32
  %p5 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 5
  store i32 %w5, ptr addrspace(1) %p5, align 4
  %r6 = tail call float @air.nextafter.f32(float %f, float 2.0)
  %w6 = bitcast float %r6 to i32
  %p6 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 6
  store i32 %w6, ptr addrspace(1) %p6, align 4
  %r7 = tail call i32 @air.ilogb.i32.f32(float %f)
  %w7 = add i32 %r7, 0
  %p7 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 7
  store i32 %w7, ptr addrspace(1) %p7, align 4
  %r8 = tail call i32 @air.hadd.s.i32(i32 %gid, i32 9)
  %w8 = add i32 %r8, 0
  %p8 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 8
  store i32 %w8, ptr addrspace(1) %p8, align 4
  %r9 = tail call i32 @air.rhadd.s.i32(i32 %gid, i32 9)
  %w9 = add i32 %r9, 0
  %p9 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 9
  store i32 %w9, ptr addrspace(1) %p9, align 4
  %r10 = tail call i32 @air.mul24.s.i32(i32 %gid, i32 9)
  %w10 = add i32 %r10, 0
  %p10 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 10
  store i32 %w10, ptr addrspace(1) %p10, align 4
  %r11 = tail call i32 @air.mad24.s.i32(i32 %gid, i32 9, i32 3)
  %w11 = add i32 %r11, 0
  %p11 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 11
  store i32 %w11, ptr addrspace(1) %p11, align 4
  %r12 = tail call i32 @air.mad_hi.s.i32(i32 %gid, i32 9, i32 3)
  %w12 = add i32 %r12, 0
  %p12 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 12
  store i32 %w12, ptr addrspace(1) %p12, align 4
  %r13 = tail call i32 @air.max3.s.i32(i32 %gid, i32 9, i32 3)
  %w13 = add i32 %r13, 0
  %p13 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 13
  store i32 %w13, ptr addrspace(1) %p13, align 4
  %r14 = tail call i32 @air.min3.s.i32(i32 %gid, i32 9, i32 3)
  %w14 = add i32 %r14, 0
  %p14 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 14
  store i32 %w14, ptr addrspace(1) %p14, align 4
  %r15 = tail call i32 @air.hadd.u.i32(i32 %gid, i32 9)
  %w15 = add i32 %r15, 0
  %p15 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 15
  store i32 %w15, ptr addrspace(1) %p15, align 4
  %r16 = tail call i32 @air.rhadd.u.i32(i32 %gid, i32 9)
  %w16 = add i32 %r16, 0
  %p16 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 16
  store i32 %w16, ptr addrspace(1) %p16, align 4
  %r17 = tail call i32 @air.mul24.u.i32(i32 %gid, i32 9)
  %w17 = add i32 %r17, 0
  %p17 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 17
  store i32 %w17, ptr addrspace(1) %p17, align 4
  %r18 = tail call i32 @air.mad24.u.i32(i32 %gid, i32 9, i32 3)
  %w18 = add i32 %r18, 0
  %p18 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 18
  store i32 %w18, ptr addrspace(1) %p18, align 4
  %r19 = tail call i32 @air.mad_hi.u.i32(i32 %gid, i32 9, i32 3)
  %w19 = add i32 %r19, 0
  %p19 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 19
  store i32 %w19, ptr addrspace(1) %p19, align 4
  %r20 = tail call i32 @air.max3.u.i32(i32 %gid, i32 9, i32 3)
  %w20 = add i32 %r20, 0
  %p20 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 20
  store i32 %w20, ptr addrspace(1) %p20, align 4
  %r21 = tail call i32 @air.min3.u.i32(i32 %gid, i32 9, i32 3)
  %w21 = add i32 %r21, 0
  %p21 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 21
  store i32 %w21, ptr addrspace(1) %p21, align 4
  %r22 = tail call i32 @air.pack.unorm.rgb10a2.v4f32(<4 x float> <float 1.0, float 0.5, float 0.25, float 0.0>)
  %w22 = add i32 %r22, 0
  %p22 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 22
  store i32 %w22, ptr addrspace(1) %p22, align 4
  %r23 = tail call i32 @air.pack.snorm.rgb10a2.v4f32(<4 x float> <float 1.0, float 0.5, float 0.25, float 0.0>)
  %w23 = add i32 %r23, 0
  %p23 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 23
  store i32 %w23, ptr addrspace(1) %p23, align 4
  %r24 = tail call i32 @air.pack.unorm4x8.srgb.v4f32(<4 x float> <float 1.0, float 0.5, float 0.25, float 0.0>)
  %w24 = add i32 %r24, 0
  %p24 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 24
  store i32 %w24, ptr addrspace(1) %p24, align 4
  %r25 = tail call <4 x float> @air.unpack.unorm.rgb10a2.v4f32(i32 %gid)
  %y25 = extractelement <4 x float> %r25, i32 1
  %w25 = bitcast float %y25 to i32
  %p25 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 25
  store i32 %w25, ptr addrspace(1) %p25, align 4
  %r26 = tail call <4 x float> @air.unpack.snorm.rgb10a2.v4f32(i32 %gid)
  %y26 = extractelement <4 x float> %r26, i32 1
  %w26 = bitcast float %y26 to i32
  %p26 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 26
  store i32 %w26, ptr addrspace(1) %p26, align 4
  %r27 = tail call <4 x float> @air.unpack.unorm4x8.srgb.v4f32(i32 %gid)
  %y27 = extractelement <4 x float> %r27, i32 1
  %w27 = bitcast float %y27 to i32
  %p27 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 27
  store i32 %w27, ptr addrspace(1) %p27, align 4
  %r28 = tail call i32 @llvm.bswap.i32(i32 %gid)
  %w28 = add i32 %r28, 0
  %p28 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 28
  store i32 %w28, ptr addrspace(1) %p28, align 4
  %r29 = tail call i32 @llvm.ctpop.i32(i32 %gid)
  %w29 = add i32 %r29, 0
  %p29 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 29
  store i32 %w29, ptr addrspace(1) %p29, align 4
  %r30 = tail call i32 @llvm.bitreverse.i32(i32 %gid)
  %w30 = add i32 %r30, 0
  %p30 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 30
  store i32 %w30, ptr addrspace(1) %p30, align 4
  %r31 = tail call i32 @llvm.ctlz.i32(i32 %gid, i1 false)
  %w31 = add i32 %r31, 0
  %p31 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 31
  store i32 %w31, ptr addrspace(1) %p31, align 4
  %r32 = tail call i32 @llvm.cttz.i32(i32 %gid, i1 false)
  %w32 = add i32 %r32, 0
  %p32 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 32
  store i32 %w32, ptr addrspace(1) %p32, align 4
  %r33 = tail call i32 @llvm.abs.i32(i32 %gid, i1 false)
  %w33 = add i32 %r33, 0
  %p33 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 33
  store i32 %w33, ptr addrspace(1) %p33, align 4
  %r34 = tail call i32 @llvm.uadd.sat.i32(i32 %gid, i32 9)
  %w34 = add i32 %r34, 0
  %p34 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 34
  store i32 %w34, ptr addrspace(1) %p34, align 4
  %r35 = tail call i32 @llvm.usub.sat.i32(i32 %gid, i32 9)
  %w35 = add i32 %r35, 0
  %p35 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 35
  store i32 %w35, ptr addrspace(1) %p35, align 4
  %r36 = tail call i32 @llvm.sadd.sat.i32(i32 %gid, i32 9)
  %w36 = add i32 %r36, 0
  %p36 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 36
  store i32 %w36, ptr addrspace(1) %p36, align 4
  %r37 = tail call i32 @llvm.ssub.sat.i32(i32 %gid, i32 9)
  %w37 = add i32 %r37, 0
  %p37 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 37
  store i32 %w37, ptr addrspace(1) %p37, align 4
  %r38 = tail call i32 @llvm.fshl.i32(i32 %gid, i32 %gid, i32 9)
  %w38 = add i32 %r38, 0
  %p38 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 38
  store i32 %w38, ptr addrspace(1) %p38, align 4
  %r39 = tail call i32 @llvm.fshr.i32(i32 %gid, i32 %gid, i32 9)
  %w39 = add i32 %r39, 0
  %p39 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 39
  store i32 %w39, ptr addrspace(1) %p39, align 4
  %r40 = tail call float @llvm.sqrt.f32(float %f)
  %w40 = bitcast float %r40 to i32
  %p40 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 40
  store i32 %w40, ptr addrspace(1) %p40, align 4
  %r41 = tail call float @llvm.floor.f32(float %f)
  %w41 = bitcast float %r41 to i32
  %p41 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 41
  store i32 %w41, ptr addrspace(1) %p41, align 4
  %r42 = tail call float @llvm.ceil.f32(float %f)
  %w42 = bitcast float %r42 to i32
  %p42 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 42
  store i32 %w42, ptr addrspace(1) %p42, align 4
  %r43 = tail call float @llvm.trunc.f32(float %f)
  %w43 = bitcast float %r43 to i32
  %p43 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 43
  store i32 %w43, ptr addrspace(1) %p43, align 4
  %r44 = tail call float @llvm.rint.f32(float %f)
  %w44 = bitcast float %r44 to i32
  %p44 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 44
  store i32 %w44, ptr addrspace(1) %p44, align 4
  %r45 = tail call float @llvm.minnum.f32(float %f, float 2.0)
  %w45 = bitcast float %r45 to i32
  %p45 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 45
  store i32 %w45, ptr addrspace(1) %p45, align 4
  %r46 = tail call float @llvm.maxnum.f32(float %f, float 2.0)
  %w46 = bitcast float %r46 to i32
  %p46 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 46
  store i32 %w46, ptr addrspace(1) %p46, align 4
  %r47 = tail call float @llvm.copysign.f32(float %f, float 2.0)
  %w47 = bitcast float %r47 to i32
  %p47 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 47
  store i32 %w47, ptr addrspace(1) %p47, align 4
  %r48 = tail call i32 @llvm.vector.reduce.add.v4i32(<4 x i32> <i32 1, i32 2, i32 3, i32 4>)
  %w48 = add i32 %r48, 0
  %p48 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 48
  store i32 %w48, ptr addrspace(1) %p48, align 4
  %r49 = tail call i32 @llvm.vector.reduce.or.v4i32(<4 x i32> <i32 1, i32 2, i32 3, i32 4>)
  %w49 = add i32 %r49, 0
  %p49 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 49
  store i32 %w49, ptr addrspace(1) %p49, align 4
  %r50 = tail call i32 @llvm.vector.reduce.umax.v4i32(<4 x i32> <i32 1, i32 2, i32 3, i32 4>)
  %w50 = add i32 %r50, 0
  %p50 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 50
  store i32 %w50, ptr addrspace(1) %p50, align 4
  ret void
}

!air.version = !{!0}
!air.language_version = !{!1}
!air.kernel = !{!2}

!0 = !{i32 2, i32 5, i32 0}
!1 = !{!"Metal", i32 3, i32 0, i32 0}
!2 = !{ptr @mm_more_cs, !3, !4}
!3 = !{}
!4 = !{!5, !6}
!5 = !{i32 0, !"air.buffer", !"air.location_index", i32 0, i32 1, !"air.read_write", !"air.address_space", i32 1, !"air.arg_type_size", i32 4, !"air.arg_type_align_size", i32 4, !"air.arg_type_name", !"uint", !"air.arg_name", !"out"}
!6 = !{i32 1, !"air.thread_position_in_grid", !"air.arg_type_name", !"uint", !"air.arg_name", !"gid"}
