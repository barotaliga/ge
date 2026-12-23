// A TONGUE, A CABLE, AN ARM (render/tether.hpp): a tube of rings the vertex shader lays along a
// curve between two creatures, wider where a pulse is passing, lit as its substance is.
//
// It writes no depth, so its rings are laid from the far end to the near: where it comes toward the
// eye the near part covers the rest.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/blackbody.wgsl"
#include "render/wgsl/goo.wgsl"

struct Tether {
  start: vec3f,
  age: f32,
  stop: vec3f,
  gone: f32,
  light: vec3f,
  share: f32,
  toward: vec3f,
  look: u32,
  seed: u32,
  pad0: u32,
  pad1: u32,
  pad2: u32,
}
struct Look {
  radius: f32,
  narrows: f32,
  swells: f32,
  pulses: f32,
  runs: f32,
  rings: f32,
  sag: f32,
  whip: f32,
  glow: vec3f,
  reach: f32,
  goo: u32,
  pad0: u32,
  pad1: u32,
  pad2: u32,
}
@group(1) @binding(1) var<uniform> looks: array<Look, 8>;
@group(1) @binding(2) var<storage, read> list: array<Tether>;

const kRings = 56u;
const kSides = 9u;

struct TetherOut {
  @builtin(position) position: vec4f,
  @location(0) p: vec3f,
  @location(1) n: vec3f,
  @location(2) at: vec4f,   // m along it, round it 0..1, its radius, how far in a pulse
  @location(3) @interpolate(flat) id: u32,
}

// How far out of 1 it has got: it leaps, and lets go from the far end.
fn tether_out(t: Tether, l: Look) -> f32 {
  let x = clamp(t.age / l.reach, 0.0, 1.0);
  let y = clamp(t.gone / 0.16, 0.0, 1.0);
  return (1.0 - (1.0 - x) * (1.0 - x)) * (1.0 - y * y);
}

fn tether_at(t: Tether, l: Look, k: f32, long: f32, aside: vec3f) -> vec3f {
  let u = t.stop - t.start;
  var p = t.start + u * k;
  // Slack it hangs; and a wave runs down it as it leaps and as it lets go.
  let loose = exp(-t.age / (2.5 * l.reach)) + smoothstep(0.0, 0.1, t.gone);
  let belly = 4.0 * k * (1.0 - k);
  p.y -= l.sag * long * belly * (0.7 + 0.3 * sin(t.age * 2.1));
  let turn = 9.0 * k - 26.0 * t.age;
  let wave = l.whip * long * k * (1.0 - 0.6 * k) * loose;
  let over = cross(normalize(u + vec3f(1e-5)), aside);
  p += aside * (wave * sin(turn)) + over * (0.6 * wave * cos(1.3 * turn));
  // Alive: it never lies quite still.
  p += (aside * sin(3.0 * k + t.age * 5.0) + over * cos(4.1 * k - t.age * 3.7)) *
       (0.12 * l.whip * long * belly * 0.25);
  return p;
}

// 0..1 how far in a pulse `m` metres along it is: a bead with a sharp front.
fn tether_pulse(t: Tether, l: Look, m: f32) -> f32 {
  let x = fract(m / l.pulses - t.age * l.runs / l.pulses + f32(t.seed & 63u) * 0.11);
  let y = select(1.0 - x, x, l.runs > 0.0);
  return smoothstep(0.35, 0.8, y) * (1.0 - smoothstep(0.86, 1.0, y));
}

@vertex
fn vs_tether(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> TetherOut {
  var o: TetherOut;
  o.id = iid;
  let t = list[iid];
  let l = looks[t.look];
  let u = t.stop - t.start;
  let long = max(length(u), 1e-3);
  let quad = vid / 6u;
  let c = array<vec2u, 6>(vec2u(0u, 0u), vec2u(1u, 1u), vec2u(1u, 0u), vec2u(0u, 0u),
                          vec2u(0u, 1u), vec2u(1u, 1u))[vid % 6u];
  var ring = quad / kSides;
  // Farthest first.
  if (dot(t.start, t.start) > dot(t.stop, t.stop)) {
    ring = ring + c.y;
  } else {
    ring = kRings - 1u - ring + c.y;
  }
  let got = tether_out(t, l);
  let k = f32(ring) / f32(kRings) * got;
  let w = u / long;
  let aside = normalize(cross(w, select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(w.y) > 0.9)));
  let e = 0.01;
  let p = tether_at(t, l, k, long, aside);
  let way = normalize(tether_at(t, l, k + e, long, aside) - tether_at(t, l, k - e, long, aside));
  let x = normalize(aside - way * dot(aside, way));
  let y = cross(way, x);
  let a = f32((quad % kSides + c.x) % kSides) / f32(kSides) * 6.2831853;
  let radial = x * cos(a) + y * sin(a);
  let m = k * long;
  let pulse = tether_pulse(t, l, m);
  let r0 = l.radius * mix(1.0, l.narrows, k);
  // Its end is a blunt tip until it holds on; it is widest where it leaves the creature.
  let tip = sqrt(clamp((got - k) / 0.03 + select(0.0, 1.0, got > 0.99 && t.gone <= 0.0), 0.0, 1.0));
  let dist = length(p);
  let r = max(r0 * (1.0 + l.swells * pulse) * (1.0 + 0.8 * exp(-m / 0.08)) * tip, dist * goo.pixel * 0.5);
  // Its slope along itself, as a pulse passes.
  let dr = r0 * l.swells * (tether_pulse(t, l, m + 0.012) - pulse) / 0.012;
  o.p = p + radial * r;
  o.n = normalize(radial - way * clamp(dr, -1.5, 1.5));
  o.position = frame.view_proj * vec4f(o.p, 1.0);
  o.at = vec4f(m, f32(quad % kSides + c.x) / f32(kSides), r, pulse);
  return o;
}

struct TetherPixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_tether(in: TetherOut) -> TetherPixel {
  let t = list[in.id];
  let l = looks[t.look];
  var g = goo.kinds[l.goo];
  let v = -normalize(in.p);
  var n = normalize(in.n);
  let white = white_luminance();
  let r = max(in.at.z, 1e-3);
  // Its ridges, wound round it; let go of before a pixel is as wide.
  let px = length(in.p) * goo.pixel;
  let pitch = l.radius * 0.8;
  let turn = 6.2831853 * (in.at.x / pitch + in.at.y);
  let fine = l.rings * (1.0 - smoothstep(0.15, 0.45, px / pitch));
  let along = normalize(t.stop - t.start);
  n = normalize(n + along * (0.75 * fine * cos(turn)));
  let groove = 1.0 - 0.55 * fine * (0.5 - 0.5 * sin(turn));
  // A swelling is stretched thin over what is in it.
  let full = in.at.w * clamp(l.swells * 1.4, 0.0, 1.0);
  g.body = g.body * groove * mix(vec3f(1.0), vec3f(1.5, 0.75, 0.75), full);
  let seat = vec3f(in.at.x * 0.7, in.at.y * 0.25, f32(t.seed & 31u) * 0.1);
  var c = goo_shade(g, n, v, seat, r, GooLit(t.light * white, t.toward, t.share), 0.0);
  let nv = clamp(dot(n, v), 0.0, 1.0);
  c = vec4f(c.rgb + l.glow * (white * in.at.w * in.at.w * (0.3 + 0.9 * nv) * groove), 1.0);
  var o: TetherPixel;
  let there = smoothstep(0.1, 0.3, length(in.p));
  o.colour = c * there;
  o.motion = vec4f(0.0, 0.0, 0.6 * there, 0.0);
  return o;
}
