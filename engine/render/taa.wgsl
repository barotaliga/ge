// THE TAA-U RESOLVE (render/taa.hpp): this frame's jittered render-size samples and the
// reprojected history into a new history at the output size. Or, with no history, the render
// pixels shown as crisp squares (blocks) or the edge-adaptive spatial upscale (edge, below).
// Temporal FSR (blend.z 3) is the temporal resolve with three more steps: a Lanczos-2
// reconstruction clamped to its neighbourhood, a disocclusion test against the depth the history
// was made at, and locks on thin bright features kept in the history's alpha.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/easu.wgsl"

struct TaaParams {
  output: vec4f,  // width, height, 1/width, 1/height
  blend: vec4f,   // the new frame's share (1: no history), the clip box's gamma, blocks (1),
                  // the edge upscale (2) or temporal FSR (3)
}

@group(1) @binding(0) var<uniform> taa: TaaParams;
@group(1) @binding(1) var hdr: texture_2d<f32>;
@group(1) @binding(2) var motion: texture_2d<f32>;
@group(1) @binding(3) var depth: texture_depth_2d;
@group(1) @binding(4) var history_in: texture_2d<f32>;
@group(1) @binding(5) var history_out: texture_storage_2d<rgba16float, write>;
@group(1) @binding(6) var depth_in: texture_2d<f32>;
@group(1) @binding(7) var depth_out: texture_storage_2d<r32float, write>;

// The Lanczos-2 window's polynomial stand-in at x^2 (x in render pixels, 0 past 2): one lobe,
// then a small negative one, as the published FSR kernels use it.
fn lanczos2(x2: f32) -> f32 {
  let d = min(x2, 4.0);
  let a = 0.4 * d - 1.0;
  let b = 0.25 * d - 1.0;
  return (1.5625 * a * a - 0.5625) * (b * b);
}

fn luma(c: vec3f) -> f32 {
  return dot(c, vec3f(0.2126, 0.7152, 0.0722));
}

// Temporal FSR's lock tuning: a thin feature is a sample this much brighter than its neighbours'
// mean; a lock fades by this a frame unless renewed, and breaks when the brightness under it moves
// by more than this share; history over a surface this much nearer (in 1/z) is disoccluded.
const kLockContrast = 1.6;
const kLockFade = 0.85;
const kLockBreak = 0.5;
const kDisocclusion = 1.1;

fn to_ycocg(c: vec3f) -> vec3f {
  return vec3f(0.25 * c.r + 0.5 * c.g + 0.25 * c.b, 0.5 * c.r - 0.5 * c.b,
               -0.25 * c.r + 0.5 * c.g - 0.25 * c.b);
}

fn from_ycocg(c: vec3f) -> vec3f {
  return vec3f(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z);
}

// The weight that keeps a lone bright sample from flickering: the inverse of its brightness.
fn tone_weight(c: vec3f) -> f32 {
  return 1.0 / (1.0 + dot(c, vec3f(0.2126, 0.7152, 0.0722)));
}

// The history at `uv`, Catmull-Rom from five bilinear taps (the corners' weights dropped).
fn history_at(uv: vec2f) -> vec3f {
  let pos = uv * taa.output.xy;
  let c = floor(pos - 0.5) + 0.5;
  let f = pos - c;
  let w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
  let w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
  let w2 = f * (0.5 + f * (2.0 - 1.5 * f));
  let w3 = f * f * (-0.5 + 0.5 * f);
  let w12 = w1 + w2;
  let t0 = (c - 1.0) * taa.output.zw;
  let t12 = (c + w2 / w12) * taa.output.zw;
  let t3 = (c + 2.0) * taa.output.zw;
  var sum = vec3f(0.0);
  var wsum = 0.0;
  let taps = array<vec3f, 5>(
    vec3f(t12.x, t0.y, w12.x * w0.y), vec3f(t0.x, t12.y, w0.x * w12.y),
    vec3f(t12.x, t12.y, w12.x * w12.y), vec3f(t3.x, t12.y, w3.x * w12.y),
    vec3f(t12.x, t3.y, w12.x * w3.y));
  for (var i = 0; i < 5; i++) {
    sum += textureSampleLevel(history_in, linear_clamp, taps[i].xy, 0.0).rgb * taps[i].z;
    wsum += taps[i].z;
  }
  return max(sum / wsum, vec3f(0.0));
}

// `h` pulled toward the box's centre until it lies inside the box.
fn clip_box(h: vec3f, lo: vec3f, hi: vec3f) -> vec3f {
  let centre = 0.5 * (lo + hi);
  let extent = 0.5 * (hi - lo) + vec3f(1e-5);
  let v = h - centre;
  let a = abs(v / extent);
  let m = max(a.x, max(a.y, a.z));
  return select(h, centre + v / m, m > 1.0);
}

@compute @workgroup_size(8, 8)
fn resolve(@builtin(global_invocation_id) id: vec3u) {
  if (f32(id.x) >= taa.output.x || f32(id.y) >= taa.output.y) {
    return;
  }
  let uv = (vec2f(id.xy) + 0.5) * taa.output.zw;
  let render = vec2i(frame.size.xy);
  let rp = uv * frame.size.xy;  // the output pixel's centre in unjittered render pixels
  if (taa.blend.z > 1.5 && taa.blend.z < 2.5) {  // EDGE: the spatial upscale, in the reversibly toned values
    let e = exposure();
    let c = easu(hdr, rp - 0.5, e);
    textureStore(history_out, id.xy, vec4f(c / e, 1.0));
    return;
  }
  if (taa.blend.z > 0.5 && taa.blend.z < 1.5) {  // BLOCKS: the render pixel this one lies in, as it is
    let p = clamp(vec2i(floor(rp)), vec2i(0), vec2i(frame.size.xy) - 1);
    textureStore(history_out, id.xy, vec4f(textureLoad(hdr, p, 0).rgb, 1.0));
    return;
  }
  let j = frame.jitter.xy;
  // Render pixel i's sample stands at i + 0.5 - j: the nearest is floor(rp + j).
  let centre = vec2i(floor(rp + j));
  let ratio = taa.output.x * frame.size.z;  // output pixels a render pixel
  let e = exposure();
  var sum = vec3f(0.0);
  var wsum = 0.0;
  var m1 = vec3f(0.0);
  var m2 = vec3f(0.0);
  var nearest = -1.0;
  var nearest_px = clamp(centre, vec2i(0), render - 1);
  let fsr = taa.blend.z > 2.5;
  var lo = vec3f(1e9);
  var hi = vec3f(0.0);
  var lsum = vec3f(0.0);
  var lw = 0.0;
  var centre_luma = 0.0;
  var nearest_w = 0.0;  // the closest sample's window weight: how well this frame sees the pixel
  var others_luma = 0.0;
  for (var dy = -1; dy <= 1; dy++) {
    for (var dx = -1; dx <= 1; dx++) {
      let p = clamp(centre + vec2i(dx, dy), vec2i(0), render - 1);
      let c = textureLoad(hdr, p, 0).rgb * e;
      let y = to_ycocg(c);
      m1 += y;
      m2 += y * y;
      let d = (vec2f(p) + 0.5 - j - rp) * ratio;
      let w = exp(-2.29 * dot(d, d)) * tone_weight(c);
      sum += c * w;
      wsum += w;
      lo = min(lo, c);
      hi = max(hi, c);
      let dr = vec2f(p) + 0.5 - j - rp;  // in render pixels: the Lanczos window's own unit
      let lwk = lanczos2(dot(dr, dr));
      lsum += c * lwk;
      lw += lwk;
      nearest_w = max(nearest_w, lwk);
      if (dx == 0 && dy == 0) {
        centre_luma = luma(c);
      } else {
        others_luma += luma(c);
      }
      let z = textureLoad(depth, p, 0);
      if (z > nearest) {
        nearest = z;
        nearest_px = p;
      }
    }
  }
  var current = sum / max(wsum, 1e-8);
  if (fsr && lw > 1e-3) {
    // The sharper window, its negative lobe's ringing clamped to what the neighbourhood holds.
    current = clamp(lsum / lw, lo, hi);
  }
  let m = textureLoad(motion, nearest_px, 0);
  let reactive = textureLoad(motion, clamp(centre, vec2i(0), render - 1), 0).b;
  let prev_uv = uv - m.xy;
  var alpha = max(taa.blend.x, reactive);
  // A lightning flash lights the whole frame anew for a frame or two: the last frame's dark is no
  // history for it, and beside a channel the neighbourhood's box is too wide to clip that dark
  // away, which leaves dark pixels along the channel. Its frames take none.
  if (flash_count() > 0) {
    alpha = 1.0;
  }
  if (any(prev_uv < vec2f(0.0)) || any(prev_uv > vec2f(1.0))) {
    alpha = 1.0;
  }
  var lock = 0.0;
  if (fsr) {
    // A frame whose samples all land far from this pixel's centre adds less: the jitter cycle's
    // near samples then carry the picture, which settles it as a camera holds still.
    if (alpha < 1.0) {
      alpha *= max(nearest_w, 0.3);
    }
    // Disocclusion: the history here was made over a surface nearer than this frame's (reverse-Z:
    // a larger z is nearer), so it shows what has since moved away.
    // The farthest of the 3x3 there: a silhouette that the jitter moves by a render pixel is not
    // a disocclusion, only a surface that was nearer all round is.
    let prev_px = vec2i(prev_uv * taa.output.xy);
    let last = vec2i(taa.output.xy) - 1;
    var prev_z = 1e9;
    for (var py = -1; py <= 1; py++) {
      for (var px = -1; px <= 1; px++) {
        prev_z = min(prev_z, textureLoad(depth_in, clamp(prev_px + vec2i(px, py), vec2i(0), last), 0).r);
      }
    }
    if (prev_z > nearest * kDisocclusion + 1e-6) {
      alpha = 1.0;
    }
    lock = textureSampleLevel(history_in, linear_clamp, prev_uv, 0.0).a * kLockFade;
    if (centre_luma > kLockContrast * (others_luma / 8.0) + 1e-3) {
      lock = 1.0;
    }
    if (alpha >= 1.0) {
      lock = 0.0;
    }
  }
  textureStore(depth_out, id.xy, vec4f(nearest, 0.0, 0.0, 0.0));
  var out = current;
  if (alpha < 1.0) {
    let mean = m1 / 9.0;
    let sigma = sqrt(max(m2 / 9.0 - mean * mean, vec3f(0.0)));
    let g = taa.blend.y;
    let raw = history_at(prev_uv) * e;
    var h = from_ycocg(clip_box(to_ycocg(raw), mean - g * sigma, mean + g * sigma));
    if (fsr) {
      // A locked thin feature keeps its own history while its brightness holds; a big change
      // (a light switched, a shot) breaks the lock.
      if (abs(luma(raw) - luma(current)) > kLockBreak * max(luma(raw), luma(current))) {
        lock = 0.0;
      }
      h = mix(h, raw, lock);
    }
    let wh = (1.0 - alpha) * tone_weight(h);
    let wc = alpha * tone_weight(current);
    out = (h * wh + current * wc) / (wh + wc);
  }
  textureStore(history_out, id.xy, vec4f(out / e, select(1.0, lock, fsr)));
}
