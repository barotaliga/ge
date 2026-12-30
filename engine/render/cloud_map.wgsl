// THE MAP OF A LAYER'S COLUMNS round the eye (render/cloud_dome.cpp): made once a key, before its
// march, so a step of the march reads one texel where the columns' own noise (frame.wgsl's
// `cloud_column_of`, its warp, its patches and its thickness) takes eight reads of three
// dimensions. r how full the column is, g how thick (the share of the full extinction), b how
// full it is cut far lower (what an anvil spreads over).
#include "render/wgsl/frame.wgsl"

@group(1) @binding(0) var<uniform> march_in: array<MarchLayer, 4>;
@group(1) @binding(1) var columns_out: texture_storage_2d_array<rgba16float, write>;
// What cloud_shape.wgsl's own readers name; this pass reads neither.
@group(1) @binding(2) var shapes: texture_3d<f32>;
@group(1) @binding(3) var columns: texture_2d_array<f32>;
#include "render/wgsl/cloud_shape.wgsl"

@compute @workgroup_size(8, 8)
fn map_main(@builtin(global_invocation_id) id: vec3u, @builtin(workgroup_id) group: vec3u) {
  let size = textureDimensions(columns_out);
  if (any(id.xy >= size)) {
    return;
  }
  march = march_in[group.z];
  let l = march_rows();
  let xz = march.eye.xz + map_rel((vec2f(id.xy) + 0.5) / vec2f(size));
  let uvw = cloud_uvw(l, xz);
  let n = cloud_column_noise(l, uvw);
  let c = cloud_column_of(l, uvw, n);
  let cut = l.shape.z * 0.72;
  let wide = clamp((n - cut) / max(1.0 - cut, 1e-3) * 2.0, 0.0, 1.0);
  textureStore(columns_out, id.xy, i32(march.eye.w), vec4f(c, cloud_thickness(l, uvw, c), wide, 1.0));
}
