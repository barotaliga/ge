// FIGURES SEEN THROUGH WALLS (render/xray.hpp): the mask of every body's hidden and seen parts,
// then the outline round the hidden ones and their wireframe, over the finished picture.

struct XrayParams {
  view_proj: mat4x4f,  // camera-relative world -> clip, reversed-z, infinite far
  colour: vec4f,       // sRGB-encoded, alpha
  // x: the scene depth's near (m), y: its far (m; 0: reversed-z infinite), z: our own near (m)
  depth: vec4f,
  // xy: the view's origin on the output (px), zw: depth texels an output pixel
  place: vec4f,
}

@group(0) @binding(0) var<uniform> params: XrayParams;
@group(0) @binding(1) var<storage, read> points: array<vec4f>;
@group(0) @binding(2) var scene_depth: texture_depth_2d;
@group(1) @binding(0) var mask: texture_2d<f32>;

const kTolerance = 0.02;
const kSlack = 0.05;
const kHidden = 0.5;
const kSeen = 1.0;

// render/xray.hpp's xray_scene_distance.
fn scene_distance(d: f32) -> f32 {
  let n = params.depth.x;
  let f = params.depth.y;
  if (f <= 0.0) {
    return n / max(d, 1e-9);
  }
  return n * f / max(f - d * (f - n), 1e-9);
}

// Whether the fragment at `at` (its position builtin) lies behind the scene: against the nearest
// of the 3x3 depth texels under it, so a figure's own edge read a texel off is not behind itself.
fn hidden(at: vec4f) -> bool {
  let size = vec2i(textureDimensions(scene_depth));
  let c = vec2i((at.xy - params.place.xy) * params.place.zw);
  var nearest = 1e30;
  for (var dy = -1; dy <= 1; dy++) {
    for (var dx = -1; dx <= 1; dx++) {
      let p = clamp(c + vec2i(dx, dy), vec2i(0), size - 1);
      nearest = min(nearest, scene_distance(textureLoad(scene_depth, p, 0)));
    }
  }
  let own = params.depth.z / max(at.z, 1e-9);
  return own > nearest * (1.0 + kTolerance) + kSlack;
}

@vertex
fn vs_tri(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  return params.view_proj * vec4f(points[i].xyz, 1.0);
}

// Each triangle's three edges as six line points.
@vertex
fn vs_wire(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let corner = array<u32, 6>(0u, 1u, 1u, 2u, 2u, 0u);
  let p = points[(i / 6u) * 3u + corner[i % 6u]];
  return params.view_proj * vec4f(p.xyz, 1.0);
}

@vertex
fn vs_full(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let uv = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_mask(@builtin(position) at: vec4f) -> @location(0) vec4f {
  return vec4f(select(kSeen, kHidden, hidden(at)), 0.0, 0.0, 1.0);
}

@fragment
fn fs_wire(@builtin(position) at: vec4f) -> @location(0) vec4f {
  if (textureLoad(mask, vec2i(at.xy), 0).r > 0.75 || !hidden(at)) {
    discard;
  }
  return params.colour;
}

@fragment
fn fs_outline(@builtin(position) at: vec4f) -> @location(0) vec4f {
  let size = vec2i(textureDimensions(mask));
  let c = vec2i(at.xy);
  if (textureLoad(mask, c, 0).r > 0.25) {
    discard;
  }
  var near = false;
  for (var dy = -1; dy <= 1; dy++) {
    for (var dx = -1; dx <= 1; dx++) {
      let m = textureLoad(mask, clamp(c + vec2i(dx, dy), vec2i(0), size - 1), 0).r;
      near = near || (m > 0.25 && m < 0.75);
    }
  }
  if (!near) {
    discard;
  }
  return params.colour;
}
