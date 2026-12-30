; mm_layers_cs: writes to textures of layers, faces and slices, and a cube read by texel.
; Hand-written, ours, MIT; the metadata's shape is Apple's convention, as in mm_ballot_cs.ll.
source_filename = "mm_layers_cs"
target datalayout = "e-p:64:64:64-i1:8:8-i8:8:8-i16:16:16-i32:32:32-i64:64:64-f32:32:32-f64:64:64-v16:16:16-v24:32:32-v32:32:32-v48:64:64-v64:64:64-v96:128:128-v128:128:128-v192:256:256-v256:256:256-v512:512:512-v1024:1024:1024-n8:16:32"
target triple = "air64-apple-ios16.5.0"

declare void @air.write_texture_2d_array.v4f32(ptr addrspace(1), <2 x i32>, i32, <4 x float>, i32, i32)
declare void @air.write_texture_3d.v4f32(ptr addrspace(1), <3 x i32>, <4 x float>, i32, i32)
declare void @air.write_texture_cube.v4f32(ptr addrspace(1), <2 x i32>, i32, <4 x float>, i32, i32)
declare { <4 x float>, i8 } @air.read_texture_cube.v4f32(ptr addrspace(1), <2 x i32>, i32, i32, i32)

define void @mm_layers_cs(ptr addrspace(1) %out, ptr addrspace(1) %t0, ptr addrspace(1) %t1, ptr addrspace(1) %t2, ptr addrspace(1) %t3, i32 %gid) local_unnamed_addr {
  %f0 = uitofp i32 %gid to float
  %f = fmul float %f0, 7.812500e-03
  %b = icmp ugt i32 %gid, 5
  %xy = insertelement <2 x i32> zeroinitializer, i32 %gid, i32 0
  %xyz = insertelement <3 x i32> zeroinitializer, i32 %gid, i32 0
  tail call void @air.write_texture_2d_array.v4f32(ptr addrspace(1) %t0, <2 x i32> %xy, i32 1, <4 x float> <float 1.0, float 0.5, float 0.25, float 0.0>, i32 0, i32 2)
  tail call void @air.write_texture_cube.v4f32(ptr addrspace(1) %t1, <2 x i32> %xy, i32 %gid, <4 x float> <float 1.0, float 0.5, float 0.25, float 0.0>, i32 0, i32 2)
  tail call void @air.write_texture_3d.v4f32(ptr addrspace(1) %t2, <3 x i32> %xyz, <4 x float> <float 1.0, float 0.5, float 0.25, float 0.0>, i32 0, i32 2)
  %r0 = tail call { <4 x float>, i8 } @air.read_texture_cube.v4f32(ptr addrspace(1) %t3, <2 x i32> %xy, i32 %gid, i32 0, i32 1)
  %x0 = extractvalue { <4 x float>, i8 } %r0, 0
  %y0 = extractelement <4 x float> %x0, i32 0
  %w0 = bitcast float %y0 to i32
  %p0 = getelementptr inbounds i32, ptr addrspace(1) %out, i64 0
  store i32 %w0, ptr addrspace(1) %p0, align 4
  ret void
}

!air.version = !{!0}
!air.language_version = !{!1}
!air.kernel = !{!2}

!0 = !{i32 2, i32 5, i32 0}
!1 = !{!"Metal", i32 3, i32 0, i32 0}
!2 = !{ptr @mm_layers_cs, !3, !4}
!3 = !{}
!4 = !{!5, !7, !8, !9, !10, !6}
!5 = !{i32 0, !"air.buffer", !"air.location_index", i32 0, i32 1, !"air.read_write", !"air.address_space", i32 1, !"air.arg_type_size", i32 4, !"air.arg_type_align_size", i32 4, !"air.arg_type_name", !"uint", !"air.arg_name", !"out"}
!6 = !{i32 5, !"air.thread_position_in_grid", !"air.arg_type_name", !"uint", !"air.arg_name", !"gid"}
!7 = !{i32 1, !"air.texture", !"air.location_index", i32 0, i32 1, !"air.write", !"air.arg_type_name", !"texture2d_array<float, write>", !"air.arg_name", !"t0"}
!8 = !{i32 2, !"air.texture", !"air.location_index", i32 1, i32 1, !"air.write", !"air.arg_type_name", !"texturecube<float, write>", !"air.arg_name", !"t1"}
!9 = !{i32 3, !"air.texture", !"air.location_index", i32 2, i32 1, !"air.write", !"air.arg_type_name", !"texture3d<float, write>", !"air.arg_name", !"t2"}
!10 = !{i32 4, !"air.texture", !"air.location_index", i32 3, i32 1, !"air.read", !"air.arg_type_name", !"texturecube<float, read>", !"air.arg_name", !"t3"}
