// A FIGURE'S PAINTED SKIN, whatever draws it: the burn on its picture (render/morph.hpp's MorphBurn)
// and how the paint answers a lamp. It reads no frame block and no binding, so a shader with a frame
// block of its own can share it. Include after wgsl/warp.wgsl, or give it a `warp_noise(vec3f)`.
//
// ge:summary A figure's painted skin: the char, embers and acid on it, how much its paint gleams
// ge:keywords render figure skin burn char embers etched acid morph_burn paint_gleam gleam wgsl library
// ge:skill render

// THE BURN (MorphBurn) on a texel's albedo `a` at the model-frame point `p` (m): the char's soot
// in patches spreading as it grows, its cracks glowing while it is hot; the acid's patches, eaten
// down to raw pits, their edges alight and seething with the slime still on them.
struct Burnt {
  albedo: vec3f,
  light: vec3f,  // its own, whites
};
const kCharSoot = 0.05;  // the albedo the char leaves of the skin's
fn morph_burn(b: vec4f, a: vec3f, p: vec3f, t: f32) -> Burnt {
  let q = p * 9.0 + b.w * 37.0;
  let n = warp_noise(q) * 0.65 + warp_noise(q * 2.7 + 5.3) * 0.35;
  var c = a;
  var light = vec3f(0.0);
  if (b.z > 0.0) {
    // How far inside a patch: 0 at its edge, which creeps on over the skin as the etch grows.
    let reach = 1.0 - 0.8 * b.z;
    let e = smoothstep(reach - 0.08, reach + 0.1, n);
    // Eaten: bleached at the edge, raw and dark in the pits.
    let pits = smoothstep(0.42, 0.72, warp_noise(q * 4.1 + 1.7)) * smoothstep(0.35, 1.0, e);
    // The skin's own light goes with its colour, and what is left is the acid's green.
    let grey = dot(c, vec3f(0.3, 0.6, 0.1));
    let bleach = mix(c * 0.4, vec3f(0.30, 0.42, 0.07) * (0.35 + 0.65 * grey), 0.75);
    c = mix(c, mix(bleach, vec3f(0.045, 0.030, 0.008), pits), e);
    // THE SLIME STILL ON IT (`b.y` with no char: how wet it is) runs down it in streaks and
    // seethes: cells of gas that swell and go, each on its own beat.
    if (b.x <= 0.0 && b.y > 0.0) {
      let run = warp_noise(vec3f(q.x * 2.2, q.y * 0.45 + t * 0.5, q.z * 2.2));
      let film = b.y * smoothstep(0.75 - 0.6 * b.y, 1.0 - 0.5 * b.y, 0.5 * run + 0.6 * n);
      let beat = warp_noise(q * 6.5 + vec3f(0.0, t * 1.7, t * 2.3));
      let foam = smoothstep(0.62, 0.8, beat) * film;
      let front = e * (1.0 - e) * 4.0 * b.y;  // the edge it is eating along
      c = mix(c, vec3f(0.20, 0.42, 0.04), 0.75 * film);
      c = mix(c, vec3f(0.62, 0.78, 0.30), 0.7 * foam);
      light = vec3f(0.30, 0.85, 0.06) * (0.10 * film + (0.35 + 0.5 * beat) * front);
    }
  }
  if (b.x > 0.0) {
    // The char: soot over the patches its level reaches, edged by a brown scorch.
    let reach = 1.15 - 1.1 * b.x;
    let soot = smoothstep(reach - 0.05, reach + 0.08, n);
    let scorch = smoothstep(reach - 0.2, reach, n) * (1.0 - soot);
    c = mix(c, c * vec3f(0.45, 0.32, 0.22), scorch * 0.8);
    c = mix(c, c * kCharSoot, soot);
    // The embers: the cracks of the char glowing while it is hot, flickering: a deep orange-red, a
    // few times the picture's white at their brightest.
    if (b.y > 0.0) {
      let crack = 1.0 - abs(warp_noise(q * 3.3 + vec3f(0.0, t * 0.7, 0.0)) * 2.0 - 1.0);
      let flicker = 0.6 + 0.4 * warp_noise(q * 0.8 + vec3f(t * 3.0));
      light += vec3f(1.0, 0.32, 0.06) *
               (3.0 * soot * smoothstep(0.82, 0.97, crack) * b.y * flicker);
    }
  }
  return Burnt(c, light);
}

// Cloth, leather and worn metal, painted into one skin. Any smoother, and the room's light on a
// surface seen at a glance covers a dark skin's picture.
const kFigureRough = 0.75;
const kFigureSpec = 0.4;  // where the paint is bright; a black part gleams little

// How much of a painted skin's highlight its paint takes, 0..1: a dark part gleams little.
fn paint_gleam(paint: vec3f) -> f32 {
  return clamp(dot(paint, vec3f(0.2126, 0.7152, 0.0722)) * 6.0, 0.0, 1.0);
}
