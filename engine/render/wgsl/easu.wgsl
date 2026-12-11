// THE EDGE-ADAPTIVE SPATIAL UPSCALE (`easu`, render/taa.hpp's TaaSettings::edge; M105d): one
// output pixel from the 12 render pixels round it, weighed by a windowed lobe stretched along the
// local edge, so an edge stays sharp across a 2x step where a bilinear one blurs and a crisp square
// steps. The published FSR 1 algorithm's edge-adaptive upscale (AMD's FidelityFX Super Resolution
// 1, MIT licence: Copyright (c) 2021 Advanced Micro Devices, Inc.), in 32-bit floats.
//
// It reads the HDR frame through a reversible tone (c / (1 + luma)), since the lobe's negative
// side rings on a highlight many times brighter than its neighbours, and returns the exposed colour.
// The caller draws with no jitter (it keeps no history). The sharpening that follows it is the post
// pass's contrast-adaptive sharpen (`r_scale_sharpen`).

fn easu_luma(c: vec3f) -> f32 {
  return 0.5 * c.b + 0.5 * c.r + c.g;
}

// The render pixel `p` (clamped to the frame), exposed by `e` and toned reversibly.
fn easu_tap(src: texture_2d<f32>, p: vec2i, e: f32) -> vec3f {
  let size = vec2i(textureDimensions(src));
  let c = textureLoad(src, clamp(p, vec2i(0), size - 1), 0).rgb * e;
  return c / (1.0 + dot(c, vec3f(0.2126, 0.7152, 0.0722)));
}

// One quadrant's say in the edge's direction and length: A above C, B left of it, D right, E below.
fn easu_set(w: f32, a: f32, b: f32, c: f32, d: f32, e: f32, acc: ptr<function, vec3f>) {
  let dc = d - c;
  let cb = c - b;
  let lx = max(abs(dc), abs(cb));
  let dir_x = d - b;
  var len_x = clamp(abs(dir_x) / max(lx, 1e-6), 0.0, 1.0);
  len_x *= len_x;
  let ec = e - c;
  let ca = c - a;
  let ly = max(abs(ec), abs(ca));
  let dir_y = e - a;
  var len_y = clamp(abs(dir_y) / max(ly, 1e-6), 0.0, 1.0);
  len_y *= len_y;
  *acc += vec3f(dir_x * w, dir_y * w, (len_x + len_y) * w);
}

// One tap's weight in the stretched, clipped lobe, added to the sums.
fn easu_add(off: vec2f, dir: vec2f, len2: vec2f, lob: f32, clp: f32, c: vec3f,
            sum: ptr<function, vec4f>) {
  var v = vec2f(off.x * dir.x + off.y * dir.y, off.x * -dir.y + off.y * dir.x);
  v *= len2;
  let d2 = min(dot(v, v), clp);
  var wb = 0.4 * d2 - 1.0;
  var wa = lob * d2 - 1.0;
  wb *= wb;
  wa *= wa;
  wb = 1.5625 * wb - 0.5625;
  let w = wb * wa;
  *sum += vec4f(c * w, w);
}

// The exposed colour at `at`, a position in render pixels whose integers are pixel centres.
fn easu(src: texture_2d<f32>, at: vec2f, e: f32) -> vec3f {
  let fp = floor(at);
  let pp = at - fp;
  let o = vec2i(fp);
  //    b c
  //  e f g h
  //  i j k l
  //    n o
  let cb = easu_tap(src, o + vec2i(0, -1), e);
  let cc = easu_tap(src, o + vec2i(1, -1), e);
  let ce = easu_tap(src, o + vec2i(-1, 0), e);
  let cf = easu_tap(src, o + vec2i(0, 0), e);
  let cg = easu_tap(src, o + vec2i(1, 0), e);
  let ch = easu_tap(src, o + vec2i(2, 0), e);
  let ci = easu_tap(src, o + vec2i(-1, 1), e);
  let cj = easu_tap(src, o + vec2i(0, 1), e);
  let ck = easu_tap(src, o + vec2i(1, 1), e);
  let cl = easu_tap(src, o + vec2i(2, 1), e);
  let cn = easu_tap(src, o + vec2i(0, 2), e);
  let co = easu_tap(src, o + vec2i(1, 2), e);
  let lb = easu_luma(cb);
  let lc = easu_luma(cc);
  let le = easu_luma(ce);
  let lf = easu_luma(cf);
  let lg = easu_luma(cg);
  let lh = easu_luma(ch);
  let li = easu_luma(ci);
  let lj = easu_luma(cj);
  let lk = easu_luma(ck);
  let ll = easu_luma(cl);
  let ln = easu_luma(cn);
  let lo = easu_luma(co);
  // The edge's direction and length, the four quadrants round the sample bilinearly weighed.
  var acc = vec3f(0.0);
  easu_set((1.0 - pp.x) * (1.0 - pp.y), lb, le, lf, lg, lj, &acc);
  easu_set(pp.x * (1.0 - pp.y), lc, lf, lg, lh, lk, &acc);
  easu_set((1.0 - pp.x) * pp.y, lf, li, lj, lk, ln, &acc);
  easu_set(pp.x * pp.y, lg, lj, lk, ll, lo, &acc);
  var dir = acc.xy;
  let dr = dot(dir, dir);
  if (dr < 1.0 / 32768.0) {
    dir = vec2f(1.0, 0.0);
  } else {
    dir *= inverseSqrt(dr);
  }
  var len = acc.z * 0.5;
  len *= len;
  // Stretched along an axis-aligned edge (1) to a diagonal one (sqrt 2); the lobe's negative side
  // shrinks as the edge grows.
  let stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y));
  let len2 = vec2f(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
  let lob = 0.5 + (0.25 - 0.04 - 0.5) * len;
  let clp = 1.0 / lob;
  var sum = vec4f(0.0);
  easu_add(vec2f(0.0, -1.0) - pp, dir, len2, lob, clp, cb, &sum);
  easu_add(vec2f(1.0, -1.0) - pp, dir, len2, lob, clp, cc, &sum);
  easu_add(vec2f(-1.0, 1.0) - pp, dir, len2, lob, clp, ci, &sum);
  easu_add(vec2f(0.0, 1.0) - pp, dir, len2, lob, clp, cj, &sum);
  easu_add(vec2f(0.0, 0.0) - pp, dir, len2, lob, clp, cf, &sum);
  easu_add(vec2f(-1.0, 0.0) - pp, dir, len2, lob, clp, ce, &sum);
  easu_add(vec2f(1.0, 1.0) - pp, dir, len2, lob, clp, ck, &sum);
  easu_add(vec2f(2.0, 1.0) - pp, dir, len2, lob, clp, cl, &sum);
  easu_add(vec2f(2.0, 0.0) - pp, dir, len2, lob, clp, ch, &sum);
  easu_add(vec2f(1.0, 0.0) - pp, dir, len2, lob, clp, cg, &sum);
  easu_add(vec2f(1.0, 2.0) - pp, dir, len2, lob, clp, co, &sum);
  easu_add(vec2f(0.0, 2.0) - pp, dir, len2, lob, clp, cn, &sum);
  // Clamped to the nearest four's range, so the lobe's ringing never overshoots them.
  let lo4 = min(min(cf, cg), min(cj, ck));
  let hi4 = max(max(cf, cg), max(cj, ck));
  let t = clamp(sum.rgb / max(sum.a, 1e-6), lo4, hi4);
  // Back out of the reversible tone.
  return t / max(1.0 - dot(t, vec3f(0.2126, 0.7152, 0.0722)), 1e-4);
}
