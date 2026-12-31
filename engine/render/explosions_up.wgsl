// THE EXPLOSIONS LAID OVER THE PICTURE from their march (render/explosions.hpp): a pixel takes the
// mean of the march's rays in a box three texels wide round it, each by how like the pixel's own
// surface the nearest depth of its block is, so a wall in front of a fireball keeps its edge and
// the fire does not bleed onto it. The box is the tile the march's jitter spreads evenly over
// (explosions.wgsl), so its pattern of dots is averaged away here, in this frame alone: the fire
// hides the TAA's history, and keeping more of that would smear a moving ball. Premultiplied over
// the picture; the motion target's reactive channel only. Drawn over the staged blasts' rectangle
// (a scissor), a pixel with no fire in reach left alone.
#include "render/wgsl/frame.wgsl"

@group(1) @binding(0) var march_fire: texture_2d<f32>;
@group(1) @binding(1) var march_stop: texture_2d<f32>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;
@group(1) @binding(3) var point: sampler;

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) @interpolate(flat) white: f32,  // the light the screen shows as white
}

@vertex
fn vs_full(@builtin(vertex_index) i: u32) -> VertexOut {
  let uv = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  var out: VertexOut;
  out.position = vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
  out.white = kWhiteKey / max(exposure(), 1e-20);
  return out;
}

// How much of a pixel the fire is, 0..1: what it hides, or, where it hides nothing (a muzzle's
// flame only adds light), its light against the white.
fn there(c: vec4f, white: f32) -> f32 {
  return max(c.a, min(max(c.r, max(c.g, c.b)) / white, 1.0) * step(c.a, 0.0));
}

// The least likeness in the box that is still one surface.
const kOneSurface = 0.8;

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // b only: the reactive mask
}

// How alike the surfaces are at the depths `keys` and `want`, 1 one and the same: depth is one over
// distance, so it is the distances' ratio.
fn alike(keys: vec4f, want: vec4f) -> vec4f {
  let most = max(max(keys, want), vec4f(1e-6));
  return max(1.0 - 10.0 * abs(keys - want) / most, vec4f(1e-3));
}

fn depth_at(p: vec2i) -> f32 {
  return textureLoad(scene_depth, clamp(p, vec2i(0), vec2i(textureDimensions(scene_depth)) - 1), 0);
}

// How the depth `own` changes a pixel across and down on the pixel's own surface: of a step to
// each side the smaller, so an edge beside the pixel is not taken for a slope.
fn slope_at(p: vec2i, own: f32) -> vec2f {
  let left = own - depth_at(p - vec2i(1, 0));
  let right = depth_at(p + vec2i(1, 0)) - own;
  let above = own - depth_at(p - vec2i(0, 1));
  let below = depth_at(p + vec2i(0, 1)) - own;
  return vec2f(select(right, left, abs(left) < abs(right)),
               select(below, above, abs(above) < abs(below)));
}

@fragment
fn fs_up(in: VertexOut) -> FragmentOut {
  let at = in.position;
  let dims = vec2f(textureDimensions(march_fire));
  let full = textureDimensions(scene_depth);
  let n = round(f32(full.x) / dims.x);
  let q = at.xy / n - 0.5;
  let b = floor(q);
  let f = q - b;
  let own = textureLoad(scene_depth, vec2i(at.xy), 0);
  // The box takes four texels a way, b - 1 to b + 2, the outer two in part: four squares of 2 x 2,
  // the weights of a square's two columns (and rows) in `wx` (and `wy`).
  let wx = array(vec2f(1.0 - f.x, 1.0), vec2f(1.0, f.x));
  let wy = array(vec2f(1.0 - f.y, 1.0), vec2f(1.0, f.y));
  var keys: array<vec4f, 4>;  // a square's texels: (0, 0), (1, 0), (0, 1), (1, 1)
  var like: array<vec4f, 4>;
  var least = 1.0;
  for (var k = 0; k < 4; k++) {
    let corner = (b + 2.0 * vec2f(vec2i(k & 1, k >> 1))) / dims;
    keys[k] = textureGather(0, march_stop, point, corner).wzxy;
    like[k] = alike(keys[k], vec4f(own));
    least = min(least, min(min(like[k].x, like[k].y), min(like[k].z, like[k].w)));
  }
  if (least <= kOneSurface) {
    // A slant (a floor) or an edge. A flat surface's depth is linear on the screen: each block is
    // held to where the pixel's own surface would be under it, its nearest corner as the march's
    // stop is, so a slant is one surface still and only an edge is not.
    let g = slope_at(vec2i(at.xy), own);
    let corner = own + dot(abs(g), vec2f(0.5 * (n - 1.0)));
    least = 1.0;
    for (var k = 0; k < 4; k++) {
      let step = ((b - 0.5 + 2.0 * vec2f(vec2i(k & 1, k >> 1))) * n - at.xy) * g;
      let next = g * n;
      let want = corner + step.x + step.y + vec4f(0.0, next.x, next.y, next.x + next.y);
      like[k] = alike(keys[k], max(want, vec4f(0.0)));
      least = min(least, min(min(like[k].x, like[k].y), min(like[k].z, like[k].w)));
    }
  }
  var sum = vec4f(0.0);
  var weights = 0.0;
  for (var k = 0; k < 4; k++) {
    let o = vec2i(k & 1, k >> 1);
    let x = wx[o.x];
    let y = wy[o.y];
    if (least > kOneSurface) {
      // One surface behind the whole box (nearly every pixel): a square is one filtered read.
      let all = vec2f(x.x + x.y, y.x + y.y);
      let uv = (b - 0.5 + 2.0 * vec2f(o) + vec2f(x.y, y.y) / all) / dims;
      sum += textureSampleLevel(march_fire, linear_clamp, uv, 0.0) * (all.x * all.y);
      weights += all.x * all.y;
    } else {
      let w = vec4f(x.x * y.x, x.y * y.x, x.x * y.y, x.y * y.y) * like[k];
      let h = vec2i(b) - 1 + 2 * o;
      let last = vec2i(dims) - 1;
      sum += textureLoad(march_fire, clamp(h, vec2i(0), last), 0) * w.x;
      sum += textureLoad(march_fire, clamp(h + vec2i(1, 0), vec2i(0), last), 0) * w.y;
      sum += textureLoad(march_fire, clamp(h + vec2i(0, 1), vec2i(0), last), 0) * w.z;
      sum += textureLoad(march_fire, clamp(h + 1, vec2i(0), last), 0) * w.w;
      weights += dot(w, vec4f(1.0));
    }
  }
  let c = sum / max(weights, 1e-6);
  let share = there(c, in.white);
  if (share <= 0.002) {
    discard;
  }
  var out: FragmentOut;
  out.colour = c;
  out.motion = vec4f(0.0, 0.0, share, 0.0);
  return out;
}
