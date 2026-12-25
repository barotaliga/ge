// THE WARP (render/morph.hpp's MorphWarp): a figure coming into being or going out of it as one
// share, shared by the morph pass and the view-model pass. morph.cpp's `warp_vertex` and
// `warp_field` are its CPU twins. Needs frame.wgsl's `white_luminance`.
// BUILT FROM PIECES (`d.w` over 0, MorphWarp::flakes): the field goes by irregular chips in place
// of the noise, each glowing as it lands and cooling; what is not built yet shows from the first
// moment as sparse glowing grains; and wgsl/flakes.wgsl's flakes fly in to where each chip lands.

struct Warp {
  a: vec4f,  // shown, low, high, seed
  b: vec4f,  // the sweep's axis (unit), pinch
  c: vec4f,  // the edge's own light, shimmer
  // the ash the band at the cut turns to (a tint over the surface's light); over 0: from pieces,
  // its chips along the sweep's span and, after the point, the share of flakes
  d: vec4f,
}

const kWarpEdge = 0.08;
const kPieceEdge = 0.25;     // the same band where it is built from pieces: how long a chip cools
const kGrainsAChip = 3.2;    // the unbuilt surface's grains along a chip
const kGrain = 2.0;          // `warp_burn` of a grain

// The band at the cut, a share of the field.
fn warp_band(w: Warp) -> f32 {
  return select(kWarpEdge, kPieceEdge, w.d.w > 0.0);
}

// How many chips stand along the sweep's span.
fn warp_chips(w: Warp) -> f32 {
  return max(floor(w.d.w), 1.0);
}

fn warp_span(w: Warp) -> f32 {
  return max(w.a.z - w.a.y, 1e-3);
}

// The warp's move of a point `v` (its offset from the figure's position, world axes, m): pinched
// toward the upright line and stretched up from `low`, and shimmering in bands that climb.
fn warp_vertex(w: Warp, t: f32, v: vec3f) -> vec3f {
  let g = 1.0 - clamp(w.a.x, 0.0, 1.0);
  if (g <= 0.0 || (w.b.w <= 0.0 && w.c.w <= 0.0)) {
    return v;
  }
  let gg = g * g * w.b.w;
  let pinch = 1.0 - 0.8 * gg;
  let stretch = 1.0 + 0.6 * gg;
  let amp = 0.06 * g * w.c.w;
  let ph = v.y * 20.0 - t * 12.0 + w.a.w;
  return vec3f(v.x * pinch + amp * sin(ph), w.a.y + (v.y - w.a.y) * stretch,
               v.z * pinch + amp * sin(ph * 1.31 + 1.7));
}

fn warp_hash(c: vec3i) -> f32 {
  var h = (bitcast<u32>(c.x) * 0x8da6b343u) ^ (bitcast<u32>(c.y) * 0xd8163841u) ^
          (bitcast<u32>(c.z) * 0xcb1ab31fu);
  h ^= h >> 16u;
  h *= 0x7feb352du;
  h ^= h >> 15u;
  h *= 0x846ca68bu;
  h ^= h >> 16u;
  return f32(h >> 8u) / 16777216.0;
}

fn warp_noise(p: vec3f) -> f32 {
  let i = vec3i(floor(p));
  let u = p - floor(p);
  let s = u * u * (3.0 - 2.0 * u);
  var face: array<f32, 2>;
  for (var k = 0; k < 2; k++) {
    let a = mix(warp_hash(i + vec3i(0, 0, k)), warp_hash(i + vec3i(1, 0, k)), s.x);
    let b = mix(warp_hash(i + vec3i(0, 1, k)), warp_hash(i + vec3i(1, 1, k)), s.x);
    face[k] = mix(a, b, s.y);
  }
  return mix(face[0], face[1], s.z);
}

// The chip a point (in chips) lies in: x its number 0..1 (the nearest of the points strewn one a cell
// round it), y how near its rim, 1 on it.
fn warp_piece(p: vec3f) -> vec2f {
  let base = floor(p - 0.5);
  var best = 1e9;
  var second = 1e9;
  var id = 0.0;
  for (var k = 0; k < 8; k++) {
    let c = base + vec3f(f32(k & 1), f32((k >> 1u) & 1), f32(k >> 2u));
    let h = warp_hash(vec3i(c));
    let at = c + 0.2 + 0.6 * fract(h * vec3f(1.0, 61.0, 241.0));
    let d = p - at;
    let far = dot(d, d);
    if (far < best) {
      second = best;
      best = far;
      id = h;
    } else {
      second = min(second, far);
    }
  }
  return vec2f(fract(id * 97.0), 1.0 - smoothstep(0.0, 0.2, sqrt(second) - sqrt(best)));
}

// The share at which a point appears: noise fixed to the model's frame (`local`) and the point's
// place along the sweep's axis (`along`, m): the far end first in, the near end first out.
fn warp_field(w: Warp, local: vec3f, along: f32) -> f32 {
  return warp_field_rim(w, local, along).x;
}

// The same, and in y how near the chip's rim the point is (0 where it is not built from pieces).
fn warp_field_rim(w: Warp, local: vec3f, along: f32) -> vec2f {
  let up = clamp((along - w.a.y) / warp_span(w), 0.0, 1.0);
  if (w.d.w > 0.0) {
    let piece = warp_piece(local * (warp_chips(w) / warp_span(w)) + w.a.w);
    return vec2f(0.45 * piece.x + 0.55 * (1.0 - up), piece.y);
  }
  let n = 0.65 * warp_noise(local * 14.0 + vec3f(w.a.w, 0.0, 0.0)) +
          0.35 * warp_noise(local * 31.0 + vec3f(0.0, w.a.w, 17.0));
  return vec2f(0.6 * clamp((n - 0.2) / 0.6, 0.0, 1.0) + 0.4 * (1.0 - up), 0.0);
}

// Whether a point of the surface still to be built shows as a grain: round specks, few at first.
fn warp_grain(w: Warp, local: vec3f) -> bool {
  let p = local * (kGrainsAChip * warp_chips(w) / warp_span(w)) + w.a.w;
  let c = floor(p);
  let h = warp_hash(vec3i(c));
  // Strewn, not in rows.
  let d = p - c - 0.28 - 0.44 * fract(h * vec3f(11.0, 137.0, 523.0));
  return h < 0.8 * fract(w.d.w) * smoothstep(0.0, 0.05, w.a.x) && dot(d, d) < 0.03 + 0.12 * fract(h * 53.0);
}

// A fragment under the warp: -1 when it is not drawn, else its burn 0..1 (1 at the cut), or kGrain.
fn warp_burn(w: Warp, local: vec3f, along: f32) -> f32 {
  let s = clamp(w.a.x, 0.0, 1.0);
  if (s >= 1.0) {
    return 0.0;
  }
  let at = warp_field_rim(w, local, along);
  let f = at.x;
  let band = warp_band(w);
  let cut = s * (1.0 + band);
  if (f >= cut) {
    return select(-1.0, kGrain, w.d.w > 0.0 && warp_grain(w, local));
  }
  let burn = clamp(1.0 - (cut - f) / band, 0.0, 1.0);
  // A chip glows along its rim: dark ash inside it, but for the moment it lands.
  return select(burn, burn * mix(0.6 + 0.4 * smoothstep(0.75, 1.0, burn), 1.0, at.y), w.d.w > 0.0);
}

// The colour of a glow `c` at a heat 0..1: deep red as it dies, the glow's own when it is hot.
fn ember(c: vec3f, heat: f32) -> vec3f {
  return c * vec3f(1.0, mix(0.35, 1.0, heat), mix(0.2, 1.0, heat));
}

// The colour `c` (its light) of a fragment with `burn`: the band at the cut turned to ash (its
// luminance times the ash tint), then the edge's own light.
fn warp_shade(w: Warp, c: vec3f, burn: f32) -> vec3f {
  if (burn >= kGrain) {
    return ember(w.c.rgb, 0.3) * (0.9 * white_luminance());
  }
  let gone = 1.0 - clamp(w.a.x, 0.0, 1.0);
  let grey = dot(c, vec3f(0.2126, 0.7152, 0.0722));
  if (w.d.w > 0.0) {
    let hot = burn * burn * burn;
    return mix(c, grey * w.d.rgb, smoothstep(0.0, 0.4, burn)) +
           ember(w.c.rgb, hot) * (2.2 * hot * white_luminance());
  }
  let ash = mix(c, grey * w.d.rgb, burn);
  return ash + w.c.rgb * (0.12 * gone + 2.0 * burn * burn) * white_luminance();
}
