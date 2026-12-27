// AMBIENT OCCLUSION (render/ao.hpp): one half-size texel a thread. The texel stands for one of
// the four render pixels under it (a different one each frame); its surface is rebuilt from the
// depth, its normal from the depth beside it, and its sky is searched along kSlices slices
// through the view ray, kSteps steps out each way: the highest thing within the radius on each
// side is that side's horizon, and the arc of sky between the two horizons, weighted by the
// cosine to the normal, is the share of the sky's light the surface gets (a ground-truth horizon
// search: the integral is exact for a slice; the slices and the steps are what is sampled).
// The steps read the depth chain (ao_depth.wgsl), each at the level whose texel is at most half
// its stride: the far steps' loads stay in the cache.
#include "render/wgsl/frame_types.wgsl"

override kSlices: u32 = 2u;
override kSteps: u32 = 4u;

@group(0) @binding(0) var<uniform> frame: Frame;
struct Params {
  look: vec4f,  // the radius (m), the strength (0..1)
}
@group(0) @binding(1) var<uniform> params: Params;
@group(0) @binding(2) var depth: texture_depth_2d;  // reversed-z: 0 where nothing was drawn
@group(0) @binding(3) var dst: texture_storage_2d<rgba16float, write>;
@group(0) @binding(4) var chain: texture_2d<f32>;  // ao_depth.wgsl's: a near-plane point's scale

const kFalloff = 0.6;    // the outer share of the radius over which a blocker fades out
const kMostPx = 160.0;   // the farthest a step reaches, render pixels: a surface at the lens
const kLeastPx = 2.0;    // a radius under this many pixels shades nothing worth the search
const kFloor = 0.06;     // the occlusion read as none

// The camera-relative point drawn at render pixel `p` at device depth `z`.
fn point_at(p: vec2f, z: f32) -> vec3f {
  let uv = p * frame.size.zw;
  let c = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
  return c.xyz / c.w;
}

fn depth_at(p: vec2i) -> f32 {
  return textureLoad(depth, clamp(p, vec2i(0), vec2i(frame.size.xy) - 1), 0);
}

// The difference across a point from the nearer neighbour of a pair that something was drawn at
// (`za`, `zb` their depths), so an edge takes the side it belongs to. Neither (a thing one pixel
// wide before the sky): none, since a place no surface is at is not a number to work with.
fn nearer(c: vec3f, a: vec3f, za: f32, b: vec3f, zb: f32) -> vec3f {
  if (za <= 0.0 && zb <= 0.0) {
    return vec3f(0.0);
  }
  let da = c - a;
  let db = b - c;
  return select(db, da, zb <= 0.0 || (za > 0.0 && dot(da, da) < dot(db, db)));
}

// The surface a step of `stride` render pixels lands on at `x` (w 0: nothing drawn there). A step
// under 4 pixels reads the render-size depth; a longer one the chain's level whose texel (2 <<
// level pixels) is at most half the stride. `q0 + x * qx + y * qy` is the near plane's point
// under pixel (x, y), so a point is that times the chain's scale.
fn step_point(x: vec2f, stride: f32, q0: vec3f, qx: vec3f, qy: vec3f) -> vec4f {
  if (stride < 4.0) {
    let a = vec2i(floor(x));
    let z = depth_at(a);
    return vec4f(point_at(vec2f(a) + 0.5, z), z);
  }
  let level = clamp(i32(floor(log2(stride))) - 2, 0, i32(textureNumLevels(chain)) - 1);
  let cell = f32(2 << u32(level));
  // A level's size by halving, not textureDimensions(chain, level): the software adapter answers
  // that wrong when the level differs between threads.
  let size = max(vec2i(textureDimensions(chain, 0)) >> vec2u(u32(level)), vec2i(1));
  let a = clamp(vec2i(floor(x / cell)), vec2i(0), size - 1);
  let sc = textureLoad(chain, a, level).r;
  let c = (vec2f(a) + 0.5) * cell;
  return vec4f((q0 + c.x * qx + c.y * qy) * sc, sc);
}

// Interleaved gradient noise (a pixel's place in a pattern every small window holds evenly).
fn noise(p: vec2f) -> f32 {
  return fract(52.9829189 * fract(dot(p, vec2f(0.06711056, 0.00583715))));
}

@compute @workgroup_size(8, 8)
fn main(@builtin(global_invocation_id) id: vec3u) {
  let half = textureDimensions(dst);
  if (any(id.xy >= half)) {
    return;
  }
  let t = vec2i(id.xy);
  let n_frame = u32(frame.time.y);
  // The render pixel this frame's texel stands for.
  let sub = vec2i(i32(n_frame & 1u), i32((n_frame >> 1u) & 1u));
  let px = t * 2 + sub;
  let z = depth_at(px);
  if (z <= 0.0) {
    textureStore(dst, t, vec4f(0.0, 0.0, 0.0, 1.0));
    return;
  }
  let pc = vec2f(px) + 0.5;
  let p = point_at(pc, z);
  let v = normalize(-p);
  // The normal off the depth beside the pixel, turned to face the eye.
  // Beside it left, right, up and down.
  let zs = vec4f(depth_at(px - vec2i(1, 0)), depth_at(px + vec2i(1, 0)), depth_at(px - vec2i(0, 1)),
                 depth_at(px + vec2i(0, 1)));
  let l = point_at(pc - vec2f(1.0, 0.0), zs.x);
  let r = point_at(pc + vec2f(1.0, 0.0), zs.y);
  let u = point_at(pc - vec2f(0.0, 1.0), zs.z);
  let d = point_at(pc + vec2f(0.0, 1.0), zs.w);
  let face = cross(nearer(p, l, zs.x, r, zs.y), nearer(p, u, zs.z, d, zs.w));
  if (dot(face, face) <= 0.0) {
    textureStore(dst, t, vec4f(0.0, z, 0.0, 1.0));  // no surface to shade
    return;
  }
  var n = normalize(face);
  if (dot(n, v) < 0.0) {
    n = -n;
  }
  let radius = params.look.x;
  let range = radius * kFalloff;
  // The metres a render pixel spans at this depth: a step across the picture at the same depth
  // stays in the image plane.
  let across = point_at(pc + vec2f(1.0, 0.0), z) - p;
  let reach_px = min(radius / max(length(across), 1e-6), kMostPx);
  if (reach_px < kLeastPx) {
    textureStore(dst, t, vec4f(0.0, z, 0.0, 1.0));
    return;
  }
  // The near plane's point under a render pixel, affine in the pixel: three products here
  // instead of one a step.
  let q0 = point_at(vec2f(0.0), 1.0);
  let qx = point_at(vec2f(1.0, 0.0), 1.0) - q0;
  let qy = point_at(vec2f(0.0, 1.0), 1.0) - q0;
  let shift = f32(n_frame % 64u) * 5.588238;
  let turn = noise(vec2f(t) + shift);
  let jitter = noise(vec2f(f32(t.y), f32(t.x)) + shift + 17.0);
  var seen = 0.0;
  for (var s = 0u; s < kSlices; s++) {
    let phi = (f32(s) + turn) * (PI / f32(kSlices));
    let w = vec2f(cos(phi), sin(phi));  // the slice's direction on screen, render pixels
    let q = point_at(pc + w, z) - p;
    let dir = normalize(q);
    // The slice's plane holds the view ray and `dir`; the normal is projected into it.
    let ortho = dir - dot(dir, v) * v;
    let axis = normalize(cross(ortho, v));
    let pn = n - axis * dot(n, axis);
    let pn_len = length(pn);
    let cos_n = clamp(dot(pn, v) / max(pn_len, 1e-6), 0.0, 1.0);
    // The normal's angle off the view ray in the slice, by its sine: no angle is worked out but
    // the two horizons'.
    let sin_n = sign(dot(ortho, pn)) * sqrt(max(1.0 - cos_n * cos_n, 0.0));
    // The horizons' cosines to the view ray, each side starting flat on the surface.
    let low_pos = -sin_n;
    let low_neg = sin_n;
    var h_pos = low_pos;
    var h_neg = low_neg;
    for (var k = 0u; k < kSteps; k++) {
      var f = (f32(k) + jitter) / f32(kSteps);
      f = f * f;
      let step = max(f * reach_px, f32(k) + 1.0);
      let o = w * step;
      let ea = step_point(pc + o, step, q0, qx, qy);
      let eb = step_point(pc - o, step, q0, qx, qy);
      if (ea.w > 0.0) {
        let e = ea.xyz - p;
        let dist = length(e);
        let fade = clamp((radius - dist) / range, 0.0, 1.0);
        h_pos = max(h_pos, mix(low_pos, dot(e, v) / max(dist, 1e-6), fade));
      }
      if (eb.w > 0.0) {
        let e = eb.xyz - p;
        let dist = length(e);
        let fade = clamp((radius - dist) / range, 0.0, 1.0);
        h_neg = max(h_neg, mix(low_neg, dot(e, v) / max(dist, 1e-6), fade));
      }
    }
    // The cosine-weighted arc between the two horizons. Neither can lie under the surface's own
    // plane (each side started on it), so the arc needs no clamp to the normal's hemisphere. With h
    // a horizon's angle and n the normal's, a side is (cos n + 2 h sin n - cos(2h - n)) / 4.
    let up_pos = clamp(h_pos, -1.0, 1.0);
    let up_neg = clamp(h_neg, -1.0, 1.0);
    let h1 = acos(up_pos);
    let h0 = acos(up_neg);  // on the other side of the view ray: minus this
    let s1 = sqrt(max(1.0 - up_pos * up_pos, 0.0));
    let s0 = sqrt(max(1.0 - up_neg * up_neg, 0.0));
    // cos n - cos(2h - n) = 2 sin h (sin h cos n - cos h sin n), so the halves' twos go out.
    let arc1 = h1 * sin_n + s1 * (s1 * cos_n - up_pos * sin_n);
    let arc0 = -h0 * sin_n + s0 * (s0 * cos_n + up_neg * sin_n);
    seen += 0.5 * pn_len * (arc0 + arc1);
  }
  // The few hundredths open ground reads (the depth's own steps, the normal rebuilt off them)
  // are dropped, so a flat slope stays as lit as with the pass off.
  let shut = clamp((1.0 - seen / f32(kSlices) - kFloor) / (1.0 - kFloor), 0.0, 1.0);
  textureStore(dst, t, vec4f(shut * params.look.y, z, 0.0, 1.0));
}
