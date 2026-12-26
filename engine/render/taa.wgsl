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

// Temporal FSR's lock tuning: a thin feature is a sample shown this much brighter than its neighbours'
// mean; a lock fades by this a frame unless renewed, and breaks when the brightness under it moves
// by more than this share; history over a surface this much nearer (in 1/z) is disoccluded.
const kLockContrast = 1.6;
const kLockFade = 0.85;
const kLockBreak = 0.5;
const kDisocclusion = 1.1;
// The Lanczos window's width at full size, in squared distance (1: its own): the samples of a jitter
// cycle hold the picture there without its sharpest form, and the post pass's sharpening over that
// form carves an edge back into steps (a tenth of a bright one's pixels). 1 from twice the size up.
const kFullSize = 0.7;

fn to_ycocg(c: vec3f) -> vec3f {
  return vec3f(0.25 * c.r + 0.5 * c.g + 0.25 * c.b, 0.5 * c.r - 0.5 * c.b,
               -0.25 * c.r + 0.5 * c.g - 0.25 * c.b);
}

fn from_ycocg(c: vec3f) -> vec3f {
  return vec3f(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z);
}

// As bright as a display shows it: the exposed colour with its peak bent below 1 past kBend (the
// post pass's shoulder), and back. Everything here is mixed, clipped and compared as shown: mixed as
// light, a pixel with a sliver of a lamp ten times past white in it is all lamp, and its edge steps.
const kBend = 0.76;
fn shown(c: vec3f) -> vec3f {
  let peak = max(c.r, max(c.g, c.b));
  if (peak <= kBend) {
    return c;
  }
  let d = 1.0 - kBend;
  return c * ((1.0 - d * d / (peak + d - kBend)) / peak);
}

fn unshown(c: vec3f) -> vec3f {
  let peak = max(c.r, max(c.g, c.b));
  if (peak <= kBend) {
    return c;
  }
  let d = 1.0 - kBend;
  return c * ((d * d / max(1.0 - peak, 1e-6) - d + kBend) / peak);
}

// The history at `uv` as shown (exposed by `e`), its lock in w: Catmull-Rom over the 4x4 round it
// (the corners' weights dropped), held inside what the nearest four show. Each pixel is bent before
// it is mixed, which a filtered tap cannot do: mixed as light, a lamp grows into its frame a little
// more with every frame it moves.
fn history_at(uv: vec2f, e: f32) -> vec4f {
  let pos = uv * taa.output.xy - 0.5;
  let c = floor(pos);
  let f = pos - c;
  let last = vec2i(taa.output.xy) - 1;
  if (all(min(f, 1.0 - f) < vec2f(1.0 / 256.0))) {  // on a pixel's centre: nothing moved
    let t = textureLoad(history_in, clamp(vec2i(round(pos)), vec2i(0), last), 0);
    return vec4f(shown(t.rgb * e), t.a);
  }
  let w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
  let w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
  let w2 = f * (0.5 + f * (2.0 - 1.5 * f));
  let w3 = f * f * (-0.5 + 0.5 * f);
  let wx = vec4f(w0.x, w1.x, w2.x, w3.x);
  let wy = vec4f(w0.y, w1.y, w2.y, w3.y);
  var sum = vec3f(0.0);
  var wsum = 0.0;
  var lock = 0.0;
  var lo = vec3f(1.0);
  var hi = vec3f(0.0);
  for (var y = 0; y < 4; y++) {
    for (var x = 0; x < 4; x++) {
      let inner = vec2<bool>(x == 1 || x == 2, y == 1 || y == 2);
      if (!inner.x && !inner.y) {
        continue;
      }
      let t = textureLoad(history_in, clamp(vec2i(c) + vec2i(x, y) - 1, vec2i(0), last), 0);
      let v = shown(t.rgb * e);
      let w = wx[x] * wy[y];
      sum += v * w;
      wsum += w;
      if (inner.x && inner.y) {
        lo = min(lo, v);
        hi = max(hi, v);
        lock += t.a * select(1.0 - f.x, f.x, x == 2) * select(1.0 - f.y, f.y, y == 2);
      }
    }
  }
  return vec4f(clamp(sum / wsum, lo, hi), lock);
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
  let wide = mix(kFullSize, 1.0, clamp(ratio - 1.0, 0.0, 1.0));
  var sum = vec3f(0.0);
  var wsum = 0.0;
  var m1 = vec3f(0.0);
  var m2 = vec3f(0.0);
  var nearest = -1.0;
  var nearest_px = clamp(centre, vec2i(0), render - 1);
  let fsr = taa.blend.z > 2.5;
  var lo = vec3f(1e9);
  var hi = vec3f(0.0);
  var centre_luma = 0.0;
  var nearest_w = 0.0;  // the closest sample's window weight: how well this frame sees the pixel
  var others_luma = 0.0;
  for (var dy = -1; dy <= 1; dy++) {
    for (var dx = -1; dx <= 1; dx++) {
      let p = clamp(centre + vec2i(dx, dy), vec2i(0), render - 1);
      let c = shown(textureLoad(hdr, p, 0).rgb * e);
      let y = to_ycocg(c);
      m1 += y;
      m2 += y * y;
      let d = vec2f(p) + 0.5 - j - rp;  // in render pixels: the Lanczos window's own unit
      let d2 = dot(d, d);
      var w = 0.0;
      if (fsr) {
        w = lanczos2(d2 * wide);
      } else {
        w = exp(-2.29 * d2 * ratio * ratio);
      }
      sum += c * w;
      wsum += w;
      lo = min(lo, c);
      hi = max(hi, c);
      nearest_w = max(nearest_w, w);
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
  // The Lanczos window's negative lobe rings: held to what the neighbourhood shows.
  let current = clamp(sum / max(wsum, 1e-8), lo, hi);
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
    // The farthest of five pixels there, each the nearest of its own 3x3: a silhouette that the
    // jitter moves by a render pixel is not a disocclusion, only a surface that was nearer all
    // round is.
    let prev_px = vec2i(prev_uv * taa.output.xy);
    let last = vec2i(taa.output.xy) - 1;
    var prev_z = textureLoad(depth_in, clamp(prev_px, vec2i(0), last), 0).r;
    for (var k = 0; k < 4; k++) {
      let q = prev_px + vec2i((k & 1) * 2 - 1, (k & 2) - 1);
      prev_z = min(prev_z, textureLoad(depth_in, clamp(q, vec2i(0), last), 0).r);
    }
    if (prev_z > nearest * kDisocclusion + 1e-6) {
      alpha = 1.0;
    }
  }
  textureStore(depth_out, id.xy, vec4f(nearest, 0.0, 0.0, 0.0));
  var out = current;
  if (alpha < 1.0) {
    let mean = m1 / 9.0;
    let sigma = sqrt(max(m2 / 9.0 - mean * mean, vec3f(0.0)));
    let g = taa.blend.y;
    let last = history_at(prev_uv, e);
    let raw = last.rgb;
    var h = from_ycocg(clip_box(to_ycocg(raw), mean - g * sigma, mean + g * sigma));
    if (fsr) {
      // A locked thin feature keeps its own history while its brightness holds; a big change
      // (a light switched, a shot) breaks the lock.
      lock = last.w * kLockFade;
      if (centre_luma > kLockContrast * (others_luma / 8.0) + 1e-3) {
        lock = 1.0;
      }
      if (abs(luma(raw) - luma(current)) > kLockBreak * max(luma(raw), luma(current))) {
        lock = 0.0;
      }
      h = mix(h, raw, lock);
    }
    out = mix(h, current, alpha);
  }
  textureStore(history_out, id.xy, vec4f(unshown(out) / e, select(1.0, lock, fsr)));
}
