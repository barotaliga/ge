// THE FLAKES a figure is built from (render/assemble.hpp; MorphWarp::flakes): chips of ash and
// glowing embers that stream in and settle on the surface where wgsl/warp.wgsl's field is about to
// build it. Nothing is kept between frames: a flake is its number, and all it does follows from the
// warp. The pass picks the triangle a flake lands on (`flake_pick`, `flake_weights`), poses that
// point, asks the field when it is built, and flies the flake by `flake_path`, so the flakes meet a
// body that runs. Shared by morph.wgsl and viewmodel.wgsl; include after wgsl/warp.wgsl.
//
// ge:summary A figure built from pieces: a flake's landing place, its flight, its chip and its light
// ge:keywords flakes assemble construct embers ash dust chip flight swirl tumble teleport arrival
// ge:keywords wgsl library
// ge:skill render

const kFlakePicks = 512u;    // render/assemble.hpp's: a model's landing triangles, by area
const kFlakeFlight = 0.45;   // how long a flake flies, a share of the field
const kFlakeEmbers = 0.4;    // the share of them that glow all the way

// The k-th random number 0..1 of flake `i`.
fn flake_hash(w: Warp, i: u32, k: i32) -> f32 {
  return warp_hash(vec3i(i32(i), k, i32(w.a.w * 1024.0)));
}

// Which of the model's landing triangles flake `i` takes, and where on it.
fn flake_pick(w: Warp, i: u32) -> u32 {
  return (i + u32(flake_hash(w, 0u, 9) * 511.0)) * 197u % kFlakePicks;
}

fn flake_weights(w: Warp, i: u32) -> vec3f {
  let a = sqrt(flake_hash(w, i, 0));
  let b = flake_hash(w, i, 1);
  return vec3f(1.0 - a, a * (1.0 - b), a * b);
}

// How far a flake is from landing on a point whose field is `f`: 1 setting off, 0 there, below 0
// landed, over 1 not yet on its way.
fn flake_left(w: Warp, f: f32) -> f32 {
  return (f - clamp(w.a.x, 0.0, 1.0) * (1.0 + kPieceEdge)) / kFlakeFlight;
}

fn flake_turn(axis: vec3f, angle: f32, v: vec3f) -> vec3f {
  let c = cos(angle);
  return v * c + cross(axis, v) * sin(angle) + axis * (dot(axis, v) * (1.0 - c));
}

// Where flake `i` is from its landing place with `u` of its way left: it comes down the `wind`
// (unit), each from its own distance, on a curl that dies out as it settles. m.
fn flake_path(w: Warp, i: u32, u: f32, wind: vec3f) -> vec3f {
  let span = warp_span(w);
  let out = flake_hash(w, i, 2);
  let far = 0.15 + 0.9 * out * out;
  let a = 6.2832 * flake_hash(w, i, 3);
  let b = 6.2832 * flake_hash(w, i, 4);
  let curl = vec3f(sin(5.0 * u + a), sin(4.0 * u + b), cos(6.0 * u + a)) - vec3f(sin(a), sin(b), cos(a));
  return wind * (span * far * u * sqrt(u)) + curl * (span * 0.07 * u);
}

// A corner (0..5: two triangles) of flake `i`'s chip, from its middle: an uneven four-sided piece
// lying on the surface (`n`) as it lands, tumbling before. `least`: half the least width, m.
fn flake_corner(w: Warp, i: u32, corner: u32, u: f32, n: vec3f, least: f32) -> vec3f {
  let q = array<u32, 6>(0u, 1u, 2u, 0u, 2u, 3u)[corner % 6u];
  let turn = 1.5708 * f32(q) + 0.9 * flake_hash(w, i, 10 + i32(q)) + 6.2832 * flake_hash(w, i, 5);
  let long = 0.7 + 0.6 * flake_hash(w, i, 14 + i32(q));
  let whole = warp_span(w) / warp_chips(w) * (0.3 + 0.45 * flake_hash(w, i, 6));
  // Small as it sets off; none of them pop in at the start.
  let grown = mix(1.0, 0.45, u) * smoothstep(1.0, 0.85, u) * smoothstep(0.0, 0.03, w.a.x);
  let half = max(whole * grown, least * step(1e-4, grown));
  let side = normalize(cross(n, select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(n.y) > 0.9)));
  let flat_at = (side * cos(turn) + cross(n, side) * sin(turn)) * (half * long);
  return flake_turn(flake_axis(w, i), flake_angle(w, i, u), flat_at);
}

fn flake_axis(w: Warp, i: u32) -> vec3f {
  let v = vec3f(flake_hash(w, i, 18), flake_hash(w, i, 19), flake_hash(w, i, 20)) - 0.5;
  return normalize(v + vec3f(0.0, 1e-4, 0.0));
}

fn flake_angle(w: Warp, i: u32, u: f32) -> f32 {
  return u * (4.0 + 9.0 * flake_hash(w, i, 7));
}

// The way its chip faces.
fn flake_normal(w: Warp, i: u32, u: f32, n: vec3f) -> vec3f {
  return flake_turn(flake_axis(w, i), flake_angle(w, i, u), n);
}

// A flake's albedo: ash on the way, the surface's own colour as it lands.
fn flake_albedo(w: Warp, u: f32, skin: vec3f) -> vec3f {
  return mix(skin, w.d.rgb, smoothstep(0.0, 0.6, u));
}

// Its own light, the scene's white: an ember's all the way, dying down where it set off, and every
// chip's as it lands.
fn flake_glow(w: Warp, i: u32, u: f32) -> vec3f {
  let h = flake_hash(w, i, 8);
  let lit = select(0.0, 1.5 + 3.0 * fract(h * 41.0), h < kFlakeEmbers) * (1.0 - 0.6 * u);
  let land = smoothstep(0.25, 0.0, u);
  return ember(w.c.rgb, max(0.6 * fract(h * 41.0), land)) * (lit + 1.6 * land);
}

// Half the width in m that `pixels` cover at `far` m along the view, `lens` 1 / tan(half the
// picture's height).
fn flake_least(pixels: f32, far: f32, lens: f32, rows: f32) -> f32 {
  return pixels * far / max(lens * rows, 1.0);
}
