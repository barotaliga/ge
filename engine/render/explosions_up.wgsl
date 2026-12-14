// THE EXPLOSIONS LAID OVER THE PICTURE from their half-size march (render/explosions.hpp,
// ExplosionSettings::half_from): a pixel takes the four half-size texels round it, each by how
// near it is and by how like the pixel's own surface the nearest depth of its 2 x 2 block is, so
// a wall in front of a fireball keeps its edge and the fire does not bleed onto it. Premultiplied
// over the picture; the motion target's reactive channel only. Drawn over the staged blasts'
// rectangle (a scissor), a pixel with no fire in reach left alone.
#include "render/wgsl/frame.wgsl"

@group(1) @binding(0) var half_fire: texture_2d<f32>;
@group(1) @binding(1) var scene_depth: texture_depth_2d;

@vertex
fn vs_full(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let uv = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // b only: the reactive mask
}

// The nearest of the scene's four depths under half-size texel `h` (reversed-z: the largest):
// what explosions.wgsl's march stopped at.
fn block_depth(h: vec2i) -> f32 {
  let dims = vec2i(textureDimensions(scene_depth)) - 1;
  let p = h * 2;
  return max(max(textureLoad(scene_depth, min(p, dims), 0),
                 textureLoad(scene_depth, min(p + vec2i(1, 0), dims), 0)),
             max(textureLoad(scene_depth, min(p + vec2i(0, 1), dims), 0),
                 textureLoad(scene_depth, min(p + vec2i(1, 1), dims), 0)));
}

@fragment
fn fs_up(@builtin(position) at: vec4f) -> FragmentOut {
  let dims = vec2i(textureDimensions(half_fire));
  let q = at.xy * 0.5 - 0.5;
  let b = vec2i(floor(q));
  let f = q - floor(q);
  var fire: array<vec4f, 4>;
  var most = 0.0;
  for (var k = 0; k < 4; k++) {
    let o = vec2i(k & 1, k >> 1);
    fire[k] = textureLoad(half_fire, clamp(b + o, vec2i(0), dims - 1), 0);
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
    let key = block_depth(clamp(b + o, vec2i(0), dims - 1));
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
