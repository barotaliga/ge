// THE SHEET A SWUNG EDGE SWEEPS (render/swipe.hpp): between two of its nodes six strips of a curve
// through them and the one before. Across a strip runs the blade, root to tip; along it, time.
//
// A pixel of it is the blade seen for the moment it was there: streaks that run along the swing,
// the same all the way because they are the same notch of the same blade; the edge's line; the
// glint where the sheet, turning, mirrors the light into the eye.
//
// `colour.rgb + picture x (1 - colour.a)`.
#include "render/wgsl/frame.wgsl"

struct Node {
  root: vec3f,
  born: f32,
  tip: vec3f,
  serial: u32,
  light: vec3f,
  look: u32,
  prev: u32,
  seed: u32,
  along: f32,
  swing: u32,
}
struct Look {
  body: vec3f,
  life: f32,
  glow: vec3f,
  smear: f32,
  lines: f32,
  line_m: f32,
  edge: f32,
  glint: f32,
  from_: f32,
  pad0: f32,
  pad1: vec2f,
}
struct Params {
  now: f32,
  pixel: f32,
  pad: vec2f,
  fronts: array<vec4f, 32>,  // a swing's: m its tip has come, s since it was last laid
  looks: array<Look, 8>,
}
@group(1) @binding(0) var<uniform> swipes: Params;
@group(1) @binding(1) var<storage, read> nodes: array<Node>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;

const kNone = 0xffffffffu;
const kSteps = 6.0;

struct SwipeOut {
  @builtin(position) position: vec4f,
  @location(0) at: vec4f,                         // from the eye; its age over its life
  @location(1) seat: vec4f,                       // across the blade 0..1, m along the swing, the blade's length, m the tip goes a second
  @location(2) face: vec3f,                       // the sheet's normal
  @location(3) @interpolate(flat) look: vec2u,    // the look, the seed
  @location(4) @interpolate(flat) light: vec3f,
  @location(5) @interpolate(flat) front: vec2f,   // its swing's, as above
}

// The curve through a, b, c at `k` of the way from b to c.
fn swipe_curve(a: vec3f, b: vec3f, c: vec3f, k: f32) -> vec3f {
  let m0 = 0.5 * (c - a);
  let m1 = 2.0 * (c - b) - m0;
  let k2 = k * k;
  let k3 = k2 * k;
  return b * (2.0 * k3 - 3.0 * k2 + 1.0) + m0 * (k3 - 2.0 * k2 + k) + c * (3.0 * k2 - 2.0 * k3) +
         m1 * (k3 - k2);
}

@vertex
fn vs_swipe(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> SwipeOut {
  var o: SwipeOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  let n2 = nodes[iid];
  let count = arrayLength(&nodes);
  if (n2.prev == kNone) {
    return o;
  }
  let n1 = nodes[n2.prev % count];
  if (n1.serial != n2.prev) {
    return o;
  }
  let l = swipes.looks[n2.look];
  if (swipes.now - n1.born > l.life && swipes.now - n2.born > l.life) {
    return o;
  }
  var root0 = 2.0 * n1.root - n2.root;
  var tip0 = 2.0 * n1.tip - n2.tip;
  if (n1.prev != kNone) {
    let n0 = nodes[n1.prev % count];
    if (n0.serial == n1.prev) {
      root0 = n0.root;
      tip0 = n0.tip;
    }
  }
  let part = f32(vid / 6u);
  let end = array<f32, 6>(0.0, 1.0, 1.0, 0.0, 1.0, 0.0)[vid % 6u];
  let v = array<f32, 6>(0.0, 0.0, 1.0, 0.0, 1.0, 1.0)[vid % 6u];
  let k = (part + end) / kSteps;
  let root = swipe_curve(root0, n1.root, n2.root, k);
  let tip = swipe_curve(tip0, n1.tip, n2.tip, k);
  let step_ = swipe_curve(tip0, n1.tip, n2.tip, min(k + 0.08, 1.0)) -
              swipe_curve(tip0, n1.tip, n2.tip, max(k - 0.08, 0.0));
  let u = tip - root;
  let long = max(length(u), 1e-3);
  let p = root + u * mix(l.from_, 1.0, v) - frame.eye.xyz;
  o.position = frame.view_proj * vec4f(p, 1.0);
  o.at = vec4f(p, (swipes.now - mix(n1.born, n2.born, k)) / l.life);
  o.seat = vec4f(v, mix(n1.along, n2.along, k), long * (1.0 - l.from_),
                 (n2.along - n1.along) / max(n2.born - n1.born, 1e-3));
  let face = cross(step_, u);
  o.face = face / max(length(face), 1e-6);
  o.look = vec2u(n2.look, n2.seed);
  o.light = n2.light * white_luminance();
  o.front = swipes.fronts[n2.swing].xy;
  return o;
}

struct SwipePixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_swipe(in: SwipeOut) -> SwipePixel {
  let l = swipes.looks[in.look.x];
  let across = fwidth(in.seat.x);
  let age = clamp(in.at.w, 0.0, 1.0);
  let dist = max(length(in.at.xyz), 1e-3);
  let ray = in.at.xyz / dist;
  let v = in.seat.x;
  let long = max(in.seat.z, 1e-3);
  let depth = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  let wall = dist * in.position.z / max(depth, 1e-9);
  // Only what moves fast smears; and it fades from its root out, the tip's way last.
  let fast = smoothstep(1.2, 5.0, in.seat.w);
  // While it swings the blade is at its front. Once it has ended nothing is, and the front draws in.
  let ended = smoothstep(0.02, 0.07, in.front.y);
  let drawn = smoothstep(0.0, 0.12 + 3.0 * in.front.y, in.front.x - in.seat.y);
  let left = mix(1.0, drawn, ended) * (1.0 - age) * (1.0 - age) * smoothstep(0.0, 0.2, in.seat.y) *
             smoothstep(0.0, 0.12, wall - dist) * smoothstep(0.15, 0.6, dist) * fast;
  if (left <= 0.002) {
    discard;
  }
  let seed = f32(in.look.y & 255u) * 0.071;
  let s = textureSampleLevel(cloud_noise, linear_repeat,
                             vec3f(v * long * 1.1, in.seat.y * 0.16, seed), 0.0).rg;
  let fine = textureSampleLevel(cloud_noise, linear_repeat,
                                vec3f(v * long * 4.0 + 0.5 * s.g, in.seat.y * 0.3, seed + 0.4), 0.0).r;
  // A pixel over the blade's length: more of it the nearer the sheet is to edge on.
  let px = max(dist * swipes.pixel / long, across);
  let nv = abs(dot(in.face, ray));
  var there: f32;
  var line = 0.0;
  if (l.lines > 0.5) {
    // Claws side by side, each seen as the blur it is: as wide as itself where it is, drawn out to
    // nothing behind, scored along by its own notches, one side of it catching the light.
    let x = v * l.lines - 0.5;
    let k = clamp(round(x), 0.0, l.lines - 1.0);
    let own = 0.7 + 0.3 * sin(k * 2.4 + seed * 40.0);
    let wane = clamp(1.0 - age / own, 0.0, 1.0);
    let real = max(l.line_m / long, 0.055) * (0.1 + 0.9 * wane);
    let w = max(real, px);
    let off = (x - k) / l.lines;
    let q = off / w;
    let notch = textureSampleLevel(cloud_noise, linear_repeat,
                                   vec3f(off * long * 9.0 + k * 0.37, in.seat.y * 0.22, seed + 0.2), 0.0).r;
    // The claw itself is in the way of its newest part, and the blur begins softly behind it.
    let shown = wane * sqrt(wane) * min(real / w, 1.0) * smoothstep(0.0, 0.1, age) *
                smoothstep(0.0, 0.2, in.front.x - in.seat.y);
    there = exp(-q * q * q * q) * shown * (0.35 + 1.1 * smoothstep(0.3, 0.7, notch)) +
            0.1 * wane * wane * v * (1.0 - v);
    line = exp(-(q - 0.75) * (q - 0.75) * 14.0) * shown * wane * 0.4;
  } else {
    // Streaks run along the swing; seen edge on they would be a comb, and are not told apart.
    // They part as they age.
    let streak = mix(0.45, smoothstep(0.36 + 0.16 * age, 0.7 + 0.1 * age, 0.6 * s.r + 0.4 * fine),
                     smoothstep(0.1, 0.4, nv));
    // A crescent: whole behind the blade, narrowing back along the tip's way to nothing.
    let inner = 0.92 * sqrt(age);
    there = (0.07 + 1.1 * streak) * smoothstep(inner, inner + 0.55, v + 0.12) * (0.4 + 0.6 * v);
    let w = max(0.007 / long, px * 0.8);
    let off = 1.0 - w - v;
    // The edge itself catches the light only where it has just been.
    let fresh = 1.0 - smoothstep(0.0, 0.45, age);
    line = l.edge * exp(-off * off / (w * w)) * (0.06 + 0.94 * fresh * fresh);
  }
  // The glint: the sheet's own turn brings it round, and it runs down the streaks.
  let h = normalize(vec3f(0.33, 0.87, 0.37) - ray);
  let flash_ = pow(clamp(abs(dot(in.face, h)), 0.0, 1.0), 22.0);
  // Seen edge on there is more of it in the way.
  let thick = 1.0 / max(nv, 0.35);
  let a = clamp(l.smear * there * thick * left, 0.0, 0.85);
  var rgb = l.body * in.light * (a * 1.15);
  rgb += in.light * (left * (0.7 * line + l.glint * flash_ * there * 0.8));
  if (l.glow.r + l.glow.g + l.glow.b > 0.0) {
    // The burning air it leaves: white at the edge's line, going red and ragged.
    let hot = (1.0 - age) * (0.35 + 0.9 * v);
    let torn = smoothstep(0.75 * age, 0.75 * age + 0.3, 0.55 * s.g + 0.5 * fine);
    let burn = l.glow * vec3f(1.0, 0.2 + 0.8 * hot * hot, hot * hot);
    let b = (0.4 * there * there * torn + 0.35 * line) * left;
    rgb += mix(burn, vec3f(l.glow.r) * vec3f(1.0, 0.75, 0.4), 0.3 * line) * (b * white_luminance());
  }
  var o: SwipePixel;
  o.colour = vec4f(min(rgb, vec3f(60000.0)), a);
  o.motion = vec4f(0.0, 0.0, clamp(a + line * left, 0.0, 0.9), 0.0);
  return o;
}
