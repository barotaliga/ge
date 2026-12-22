// THE SCENE KEPT FOR THE NEXT FRAME'S MIRRORS (render/mirror.hpp's "mirror.keep"): the frame's
// colour before TAA-U, and in alpha how far from the eye each pixel's surface lies (m; 0 where
// nothing was drawn: the sky). The next frame's surfaces march their reflected rays through it
// (render/wgsl/mirror.wgsl).
#include "render/wgsl/frame_types.wgsl"

@group(0) @binding(0) var hdr: texture_2d<f32>;
@group(0) @binding(1) var depth: texture_depth_2d;
@group(0) @binding(2) var<uniform> frame: Frame;

struct VertexOut {
  @builtin(position) position: vec4f,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VertexOut {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u)) * 2.0 - 1.0;
  var out: VertexOut;
  out.position = vec4f(p, 0.0, 1.0);
  return out;
}

// How far from the eye the surface at depth `z` lies along the pixel position `at` (the full
// picture's pixels), m; 0 where nothing was drawn.
fn distance_at(at: vec2f, z: f32) -> f32 {
  if (z <= 0.0) {
    return 0.0;
  }
  let uv = at * frame.size.zw;
  let w = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
  return length(w.xyz / w.w);
}

@fragment
fn fs_main(in: VertexOut) -> @location(0) vec4f {
  let px = vec2i(in.position.xy);
  let z = textureLoad(depth, px, 0);
  return vec4f(textureLoad(hdr, px, 0).rgb, distance_at(in.position.xy, z));
}

// HALF THE SIZE, for rough surfaces alone: the mean of the texel's four pixels and the distance of
// the nearest (the depth's greatest: it is reversed), so a thin thing in front is still met.
@fragment
fn fs_half(in: VertexOut) -> @location(0) vec4f {
  let last = vec2i(textureDimensions(depth)) - 1;
  let first = vec2i(in.position.xy) * 2;
  var colour = vec3f(0.0);
  var z = 0.0;
  var at = first;
  for (var i = 0; i < 4; i++) {
    let px = min(first + vec2i(i & 1, i >> 1), last);
    colour += textureLoad(hdr, px, 0).rgb;
    let near = textureLoad(depth, px, 0);
    if (near > z) {
      z = near;
      at = px;
    }
  }
  return vec4f(colour * 0.25, distance_at(vec2f(at) + 0.5, z));
}
