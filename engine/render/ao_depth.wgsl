// AMBIENT OCCLUSION'S DEPTH CHAIN (render/ao.hpp), the pass's first dispatches, before the search
// (ao.wgsl): how far each half-size texel's nearest drawn surface lies, as its scale of the near
// plane's point under the texel's centre (a point is that point times the scale, eye at the
// origin), and the same at a quarter and an eighth of the size, each texel the nearest of the four
// under it. The search reads its far steps off the small levels: a few loads that stay in the
// cache where the full-size depth, read 80 pixels apart, would not. 0 where nothing was drawn.
#include "render/wgsl/frame_types.wgsl"

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(1) var depth: texture_depth_2d;  // reversed-z: 0 where nothing was drawn
@group(0) @binding(2) var first_out: texture_storage_2d<r32float, write>;
@group(0) @binding(3) var finer: texture_2d<f32>;  // the level above (unfilterable R32F)
@group(0) @binding(4) var coarser: texture_storage_2d<r32float, write>;

fn point_at(p: vec2f, z: f32) -> vec3f {
  let uv = p * frame.size.zw;
  let c = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
  return c.xyz / c.w;
}

// The nearer of two scales, a 0 (nothing drawn) giving way to the other.
fn nearest(a: f32, b: f32) -> f32 {
  return select(select(min(a, b), a, b <= 0.0), b, a <= 0.0);
}

// Level 0 off the render-size depth: the four pixels under a half-size texel.
@compute @workgroup_size(8, 8)
fn first(@builtin(global_invocation_id) id: vec3u) {
  let size = vec2i(textureDimensions(first_out));
  let t = vec2i(id.xy);
  if (any(t >= size)) {
    return;
  }
  let full = vec2i(frame.size.xy) - 1;
  var z = 0.0;
  for (var k = 0; k < 4; k++) {
    let p = min(t * 2 + vec2i(k & 1, k >> 1), full);
    z = max(z, textureLoad(depth, p, 0));  // reversed-z: the nearest is the largest
  }
  var s = 0.0;
  if (z > 0.0) {
    let c = vec2f(t * 2) + 1.0;  // the texel's centre, render pixels
    s = length(point_at(c, z)) / length(point_at(c, 1.0));
  }
  textureStore(first_out, t, vec4f(s, 0.0, 0.0, 0.0));
}

// The next level off the one above it.
@compute @workgroup_size(8, 8)
fn down(@builtin(global_invocation_id) id: vec3u) {
  let size = vec2i(textureDimensions(coarser));
  let t = vec2i(id.xy);
  if (any(t >= size)) {
    return;
  }
  let edge = vec2i(textureDimensions(finer)) - 1;
  var s = 0.0;
  for (var k = 0; k < 4; k++) {
    s = nearest(s, textureLoad(finer, min(t * 2 + vec2i(k & 1, k >> 1), edge), 0).r);
  }
  textureStore(coarser, t, vec4f(s, 0.0, 0.0, 0.0));
}
