// THE EXPLOSIONS LAID OVER THE PICTURE from their coarse march (render/explosions.hpp,
// ExplosionSettings::coarse_from): a pixel takes the four coarse texels round it, each by how
// near it is and by how like the pixel's own surface the nearest depth of its block is, so
// a wall in front of a fireball keeps its edge and the fire does not bleed onto it. Premultiplied
// over the picture; the motion target's reactive channel only. Drawn over the staged blasts'
// rectangle (a scissor), a pixel with no fire in reach left alone.
#include "render/wgsl/frame.wgsl"

@group(1) @binding(0) var coarse_fire: texture_2d<f32>;
@group(1) @binding(1) var coarse_depth: texture_2d<f32>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;

@vertex
fn vs_full(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let uv = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // b only: the reactive mask
}

@fragment
fn fs_up(@builtin(position) at: vec4f) -> FragmentOut {
  let dims = vec2i(textureDimensions(coarse_fire));
  let full = textureDimensions(scene_depth);
  let q = at.xy / round(f32(full.x) / f32(dims.x)) - 0.5;
  let b = vec2i(floor(q));
  let f = q - floor(q);
  var fire: array<vec4f, 4>;
  var most = 0.0;
  for (var k = 0; k < 4; k++) {
    let o = vec2i(k & 1, k >> 1);
    fire[k] = textureLoad(coarse_fire, clamp(b + o, vec2i(0), dims - 1), 0);
    most = max(most, fire[k].a);
  }
  if (most <= 0.002) {
    discard;
  }
  let own = textureLoad(scene_depth, vec2i(at.xy), 0);
  var sum = vec4f(0.0);
  var weights = 0.0;
  for (var k = 0; k < 4; k++) {
    let o = vec2i(k & 1, k >> 1);
    let key = textureLoad(coarse_depth, clamp(b + o, vec2i(0), dims - 1), 0).x;
    let near = select(1.0 - f, f, vec2<bool>(o.x == 1, o.y == 1));
    // Depth is one over distance: the distances' ratio, off by none when the surfaces are one.
    let like = max(1.0 - 10.0 * abs(key - own) / max(max(key, own), 1e-6), 1e-3);
    let w = near.x * near.y * like;
    sum += fire[k] * w;
    weights += w;
  }
  let c = sum / max(weights, 1e-6);
  if (c.a <= 0.002) {
    discard;
  }
  var out: FragmentOut;
  out.colour = c;
  out.motion = vec4f(0.0, 0.0, c.a, 0.0);
  return out;
}
