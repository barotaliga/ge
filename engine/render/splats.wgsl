// WHERE A CREATURE'S SHOT LANDED, DRAWN (render/splat.hpp).
//
// THE FILM is a box round the landing whose pixels are put on the surface by the depth behind them.
// How thick the film is at a point is a sum of what a heart and ten fingers thrown out of it spread
// there, and on a wall the drops that run down from them; where the sum passes a level the film
// ends in a round edge, as a liquid's does, so its rim catches the light. Its slope comes with the
// sum, at the cost of two more points.
//
// WHAT FLIES is placed by the vertex shader: drops thrown up and out in a crown, falling, and the
// vapour that rises while the film froths.
//
// `colour.rgb + picture x (1 - colour.a)`.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/blackbody.wgsl"
#include "render/wgsl/goo.wgsl"

struct Splat {
  at: vec3f,
  born: f32,
  normal: vec3f,
  radius: f32,
  way: vec3f,
  share: f32,
  light: vec3f,
  floor_y: f32,
  to: vec3f,
  seed: u32,
  look: u32,
  flags: u32,
  life: f32,
  pad: f32,
}
struct Look {
  thick: f32,
  runs: f32,
  wet_s: f32,
  stays_s: f32,
  eats: f32,
  stain: f32,
  froth: f32,
  fumes: f32,
  fume_rgb: vec3f,
  draws_in: f32,
  cools: f32,
  glow_s: f32,
  drops: f32,
  drop_m: f32,
  thrown: f32,
  goo: u32,
  pad: vec2u,
}
@group(1) @binding(1) var<uniform> looks: array<Look, 8>;
@group(1) @binding(2) var<storage, read> list: array<Splat>;
@group(1) @binding(3) var scene_depth: texture_depth_2d;

const kOnBody = 1u;
const kSplatDrops = 22u;
const kFingers = 13u;
const kFilmReach = 1.75;  // the box's half side, radii

// The axes in the surface: x down it (on a floor the way the shot came), y across.
fn splat_axes(s: Splat) -> mat2x3f {
  let n = s.normal;
  let steep = 1.0 - abs(n.y);
  let a = 6.2831853 * goo_dealt(s.seed, 3u);
  let down = mix(s.way + 0.05 * vec3f(cos(a), 0.0, sin(a)), vec3f(0.0, -1.0, 0.0),
                 smoothstep(0.05, 0.3, steep));
  var t = down - n * dot(down, n);
  t = normalize(select(t, vec3f(n.y, n.z, n.x), dot(t, t) < 1e-8));
  return mat2x3f(t, cross(n, t));
}

// How far down a wall its drops have run, radii.
fn splat_run(s: Splat, l: Look, age: f32) -> f32 {
  let steep = smoothstep(0.35, 0.9, 1.0 - abs(s.normal.y));
  return l.runs / s.radius * steep * (1.0 - exp(-age / 1.1));
}

struct FilmOut {
  @builtin(position) position: vec4f,
  @location(0) @interpolate(flat) id: u32,
}

const kBox = array<u32, 36>(0u, 2u, 1u, 1u, 2u, 3u, 4u, 5u, 6u, 5u, 7u, 6u,
                            0u, 1u, 4u, 1u, 5u, 4u, 2u, 6u, 3u, 3u, 6u, 7u,
                            0u, 4u, 2u, 2u, 4u, 6u, 1u, 3u, 5u, 3u, 7u, 5u);

@vertex
fn vs_film(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> FilmOut {
  var o: FilmOut;
  o.id = iid;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  let s = list[iid];
  let age = goo.now - s.born;
  let at = s.at - frame.eye.xyz;
  let dist = length(at);
  if (age < 0.0 || age >= s.life || (s.flags & kOnBody) != 0u || dot(at, s.normal) > 0.0 ||
      s.radius < dist * goo.pixel) {
    return o;
  }
  let axes = splat_axes(s);
  let c = kBox[vid];
  let run = splat_run(s, looks[s.look], age);
  let half_w = vec3f(s.radius * (kFilmReach + 0.5 * run), s.radius * kFilmReach,
                     max(s.radius * 0.4, 0.02 + 0.002 * dist));
  let mid = axes[0] * (0.5 * run * s.radius);
  let rel = at + mid;
  // An eye that would stand inside the box has its lid lowered to half way down to the wall.
  let aside = abs(vec2f(dot(rel, axes[0]), dot(rel, axes[1])));
  let within = all(aside < half_w.xy + 0.15);
  let lid = select(half_w.z, min(half_w.z, -0.5 * dot(at, s.normal)), within);
  var q = (vec3f(f32(c & 1u), f32((c >> 1u) & 1u), f32(c >> 2u)) * 2.0 - 1.0) * half_w;
  q.z = min(q.z, lid);
  o.position = frame.view_proj * vec4f(rel + axes[0] * q.x + axes[1] * q.y + s.normal * q.z, 1.0);
  return o;
}

// What a finger from `a` to `b` (radii), `wa` wide at one end and `wb` at the other, spreads at the
// three points at once.
fn splat_finger(qx: vec3f, qy: vec3f, a: vec2f, b: vec2f, wa: f32, wb: f32) -> vec3f {
  let u = b - a;
  let k = clamp(((qx - a.x) * u.x + (qy - a.y) * u.y) / max(dot(u, u), 1e-5), vec3f(0.0), vec3f(1.0));
  let w = mix(vec3f(wa), vec3f(wb), k);
  let dx = qx - a.x - k * u.x;
  let dy = qy - a.y - k * u.y;
  let f = max(1.0 - (dx * dx + dy * dy) / (w * w), vec3f(0.0));
  return f * f;
}

// A round bead at `a`, at the three points.
fn splat_bead(qx: vec3f, qy: vec3f, a: vec2f, r: f32) -> vec3f {
  let f = max(1.0 - ((qx - a.x) * (qx - a.x) + (qy - a.y) * (qy - a.y)) / (r * r), vec3f(0.0));
  return f * f;
}

// The film's sum at `q` and a step along each axis; radii.
fn splat_sum(s: Splat, l: Look, q: vec2f, e: f32, age: f32, slant: vec2f) -> vec3f {
  let qx = vec3f(q.x, q.x + e, q.x);
  let qy = vec3f(q.y, q.y, q.y + e);
  let out = 1.0 - exp(-age / 0.045);
  let back = 1.0 - l.draws_in * smoothstep(0.1, 0.95, age / l.wet_s);
  let run = splat_run(s, l, age);
  var f = splat_finger(qx, qy, slant * -0.12, slant * 0.2, 0.62 * (0.5 + 0.5 * out) * (0.4 + 0.6 * back),
                       0.52 * out * (0.4 + 0.6 * back)) * 1.25;
  for (var k = 0u; k < kFingers; k++) {
    let a = 6.2831853 * (f32(k) + 0.95 * goo_dealt(s.seed, 40u + k)) / f32(kFingers);
    let way = vec2f(cos(a), sin(a));
    let h = goo_dealt(s.seed, 60u + k);
    let own = goo_dealt(s.seed, 80u + k);
    let along = max(1.0 + 0.9 * dot(way, slant), 0.3);
    let far = (0.4 + 0.95 * h * h * h) * along * out * back;
    let big = (0.05 + 0.11 * own * own) * (0.5 + 0.5 * back);
    let end = way * far + slant * 0.15;
    // Drawn thin on its way to the bead that pulled it out.
    f += splat_finger(qx, qy, way * 0.15, end, 0.24, 0.035 + 0.04 * own) * 0.75;
    f += splat_bead(qx, qy, end, big) * 0.8;
    // Beads that tore loose, flung further.
    if ((k & 1u) == 0u) {
      f += splat_bead(qx, qy, end + way * (0.12 + 0.55 * own) * along * out * back,
                      0.022 + 0.06 * h * h) * 1.05;
    }
    // From some of them a drop runs, each its own way down, slowing.
    if (run > 0.01 && k % 3u == 0u) {
      let deep = run * (0.25 + 0.95 * goo_dealt(s.seed, 100u + k));
      let lean = (goo_dealt(s.seed, 120u + k) - 0.5) * 0.12 * deep;
      let foot = end + vec2f(deep, lean);
      f += splat_finger(qx, qy, end, foot, 0.06, 0.04) * 0.45;
      f += splat_finger(qx, qy, foot, foot + vec2f(0.03, 0.0), 0.085, 0.075) * 0.75;
    }
  }
  return f;
}

struct SplatPixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_film(in: FilmOut) -> SplatPixel {
  let depth = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  if (depth <= 0.0) {
    discard;
  }
  let s = list[in.id];
  let l = looks[s.look];
  var g = goo.kinds[l.goo];
  let uv = in.position.xy * frame.size.zw;
  let clip = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, depth, 1.0);
  let p = clip.xyz / clip.w;
  let dist = length(p);
  let v = -p / dist;
  let n = s.normal;
  let rel = p - (s.at - frame.eye.xyz);
  if (abs(dot(rel, n)) > min(0.3 * s.radius, 0.06) + 0.002 * dist) {
    discard;
  }
  let axes = splat_axes(s);
  let t = axes[0];
  let b = axes[1];
  let age = goo.now - s.born;
  let q0 = vec2f(dot(rel, t), dot(rel, b)) / s.radius;
  let px = dist * goo.pixel / s.radius;
  let fine = 1.0 - smoothstep(0.03, 0.12, px);
  let seat = goo_dealt3(s.seed, 5u);
  let w = textureSampleLevel(cloud_noise, linear_repeat, vec3f(q0 * 0.16, 0.0) + seat, 0.0).rg;
  let grit = textureSampleLevel(cloud_noise, linear_repeat, vec3f(q0 * 1.3, 0.3) + seat, 0.0).rg;
  var q = q0 + (w - 0.5) * 0.46 + (grit - 0.5) * 0.09;
  if (l.draws_in > 0.0) {
    // Turned about its middle as it draws in.
    let turn = l.draws_in * 2.4 * smoothstep(0.0, 1.0, age / l.wet_s) * exp(-dot(q, q));
    q = vec2f(q.x * cos(turn) - q.y * sin(turn), q.x * sin(turn) + q.y * cos(turn));
  }
  // The way it was thrown along the surface.
  var slant = vec2f(dot(s.way, t), dot(s.way, b));
  slant *= 0.85 * smoothstep(0.1, 0.9, length(slant));
  let e = max(0.02, px);
  let f = splat_sum(s, l, q, e, age, slant);
  let dry = smoothstep(0.35, 1.0, age / l.wet_s);
  let level = 0.1 + 0.95 * dry * dry;
  let h3 = sqrt(clamp((f - level) / 0.8, vec3f(0.0), vec3f(1.6)));
  let film = smoothstep(0.0, 0.16, h3.x) * (1.0 - smoothstep(0.93, 1.0, age / l.wet_s));

  // UNDER IT: the stain, and the pit it ate.
  let after = 1.0 - smoothstep(0.35, 1.0, (age - l.wet_s) / l.stays_s);
  let touched = smoothstep(0.05, 0.4, f.x) * after;
  let pit = l.eats * smoothstep(0.3, 1.1, f.x + 1.3 * (w.g - 0.45)) * smoothstep(0.1, 3.0, age) * after;
  let dark = 1.0 - (1.0 - l.stain * touched * smoothstep(0.0, 0.5, age) * (0.7 + 0.5 * w.r)) *
                     (1.0 - 0.72 * pit * (0.65 + 0.7 * grit.r * fine));
  var rgb = vec3f(0.0);
  var a = clamp(dark, 0.0, 0.94);
  let white = white_luminance();
  if (film > 0.0) {
    let steep = (h3.yz - h3.xx) / e * (l.thick / s.radius);
    var slope = clamp(steep, vec2f(-1.6), vec2f(1.6));
    var bubble = 0.0;
    if (l.froth > 0.0 && fine > 0.0) {
      // THE FROTH: bubbles swelling and bursting, thick where it eats.
      let busy = l.froth * exp(-age / (0.45 * l.wet_s)) * smoothstep(0.05, 0.3, age);
      for (var k = 0u; k < 2u; k++) {
        let at = q0 * s.radius / select(0.034, 0.017, k == 1u) + vec2f(f32(k) * 7.3, 0.0);
        let cell = floor(at);
        let id = bitcast<u32>(i32(cell.x) * 71 + i32(cell.y) * 191) ^ (s.seed + k * 77u);
        let beat = age * (1.1 + 1.6 * goo_dealt(id, 1u)) + goo_dealt(id, 2u);
        let turn = u32(floor(beat));
        let grown = fract(beat);
        let mid = cell + 0.5 + 0.36 * (vec2f(goo_dealt(id, 3u + turn), goo_dealt(id, 91u + turn)) - 0.5);
        let r = (0.14 + 0.32 * goo_dealt(id, 7u + turn)) * sqrt(grown);
        let off = at - mid;
        let d2 = dot(off, off) / (r * r);
        if (goo_dealt(id, 5u + turn) < busy && d2 < 1.0) {
          slope += -off / r * (1.1 * sqrt(d2)) * fine;
          bubble = max(bubble, d2 * d2 * fine);
        }
      }
    }
    var face = normalize(n - t * slope.x - b * slope.y);
    // It burns whole as it lands; then its middle dims, so its thickness shows, and its edge burns on.
    let burns = g.glow * exp(-age / l.glow_s);
    g.glow = burns * mix(1.0, 0.27, smoothstep(0.0, 0.5, age));
    g.gloss *= 1.0 - 0.75 * dry;
    // A film lies calm over a hand's breadth: whole, a lamp's glint would whiten all of a side of it.
    // Its skin is creased, so it glistens in spots, and from far off as faintly as they add up to.
    let creased = textureSampleLevel(cloud_noise, linear_repeat, vec3f(q0 * s.radius * 4.5, 0.7) + seat, 0.0).rg;
    face = normalize(face + (t * (creased.r - 0.5) + b * (creased.g - 0.5)) * (0.5 * fine));
    // Its steep side never turns past the eye: there it would be all mirror, and as white as the lamp.
    let e_ = normalize(v + 0.8 * n);
    face = normalize(face + e_ * max(0.42 - dot(face, e_), 0.0) * 1.2);
    g.broken = 1.0 - mix(0.07, 0.75 * smoothstep(0.56, 0.7, 0.5 * (creased.r + creased.g)), fine);
    let molten = exp(-age / l.cools) * (1.0 - 0.35 * smoothstep(0.7, 0.2, h3.x));
    // Seen low over the floor a film would be all rim and mirror: it is read as if from higher up.
    let c = goo_shade(g, face, e_, vec3f(q0 * 0.13 * s.radius / 0.4, 0.1) + seat, l.thick * h3.x,
                      GooLit(s.light * white, s.to, s.share), molten) * film;
    // Its edge is where it works: brightest there, and the walls of its bubbles.
    let edge = film * (1.0 - smoothstep(0.1, 0.55, h3.x)) * l.eats;
    rgb = c.rgb + burns * (white * (0.5 * edge + 0.3 * bubble)) + s.light * (white * 0.22 * bubble);
    a = 1.0 - (1.0 - c.a) * (1.0 - a);
  }
  let small = smoothstep(1.0, 2.5, 1.0 / max(px, 1e-4));
  if (a + rgb.g + rgb.r <= 0.002) {
    discard;
  }
  var o: SplatPixel;
  o.colour = vec4f(rgb, a) * small;
  o.motion = vec4f(0.0, 0.0, 0.4 * film * exp(-age), 0.0);
  return o;
}

// ── What flies ──

struct ThrownOut {
  @builtin(position) position: vec4f,
  @location(0) q: vec2f,
  @location(1) @interpolate(flat) id: u32,
  @location(2) @interpolate(flat) drop: vec4f,  // its radius, how drawn out, its seat, its cover
  @location(3) @interpolate(flat) ex: vec3f,
  @location(4) @interpolate(flat) ey: vec3f,
  @location(5) @interpolate(flat) puff: f32,    // 1: vapour
}

const kCard = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                              vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

@vertex
fn vs_thrown(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> ThrownOut {
  var o: ThrownOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  o.id = iid;
  let s = list[iid];
  let l = looks[s.look];
  let age = goo.now - s.born;
  let part = vid / 6u;
  let q = kCard[vid % 6u];
  o.q = q;
  if (age < 0.0) {
    return o;
  }
  let axes = splat_axes(s);
  let n = s.normal;
  if (part >= kSplatDrops) {
    // THE VAPOUR: each puff leaves the film again and again, thinner every time.
    let k = part - kSplatDrops;
    let beat = age / 1.3 + f32(k) * 0.2 - 0.12;
    let since = fract(beat) * 1.3;
    let turn = floor(beat);
    let left = l.fumes * exp(-turn * 1.3 / (0.3 * l.wet_s)) * select(1.0, 0.0, turn < 0.0);
    if (left < 0.03 || (s.flags & kOnBody) != 0u) {
      return o;
    }
    let seed = s.seed + k * 37u + u32(max(turn, 0.0)) * 101u;
    let d = goo_dealt3(seed, 11u);
    let r = s.radius * (0.2 + 0.55 * sqrt(since));
    let p = s.at - frame.eye.xyz + (axes[0] * (d.x - 0.5) + axes[1] * (d.y - 0.5)) * s.radius * 0.9 +
            n * (0.03 + 0.18 * since) + vec3f((d.z - 0.5) * 0.3 * since, 0.55 * since, 0.0);
    let dist = max(length(p), 1e-3);
    let e = -p / dist;
    o.ex = normalize(cross(vec3f(0.0, 1.0, 0.001), e));
    o.ey = cross(e, o.ex);
    o.position = frame.view_proj * vec4f(p + (o.ex * q.x + o.ey * q.y) * r, 1.0);
    let fade = smoothstep(0.0, 0.2, since) * (1.0 - smoothstep(0.5, 1.3, since));
    o.drop = vec4f(r, since, d.x * 3.0, left * fade * smoothstep(0.2, 0.8, dist));
    o.puff = 1.0;
    return o;
  }
  if (f32(part) >= l.drops) {
    return o;
  }
  let seed = s.seed * 57u + part * 311u;
  let d = goo_dealt3(seed, 1u);
  let a = 6.2831853 * d.x;
  let along = s.way - n * dot(s.way, n);
  let ring = axes[0] * cos(a) + axes[1] * sin(a);
  let v0 = (n * (0.35 + 0.8 * d.y) + ring * (0.3 + 0.8 * d.z) + along * 0.6) *
           (l.thrown * (0.35 + 0.75 * goo_dealt(seed, 5u)));
  let v = v0 - vec3f(0.0, 9.8 * age, 0.0);
  let p = s.at + n * 0.02 + v0 * age - vec3f(0.0, 4.9 * age * age, 0.0);
  let rel = p - frame.eye.xyz;
  let dist = max(length(rel), 1e-3);
  // Back into the surface it left, or down on the floor: gone.
  if (age > 1.5 || p.y < s.floor_y || (age > 0.03 && dot(p - s.at, n) < 0.0) || dist < 0.12) {
    return o;
  }
  let e = -rel / dist;
  let flat_v = v - e * dot(v, e);
  let fast = length(flat_v);
  o.ex = select(normalize(cross(vec3f(0.0, 1.0, 0.001), e)), flat_v / max(fast, 1e-4), fast > 0.05);
  o.ey = cross(e, o.ex);
  let big = goo_dealt(seed, 6u);
  // One that comes at the eye stays a drop.
  let r = min(l.drop_m * (0.3 + 0.7 * big * big), 0.009 * dist) * (1.0 - smoothstep(0.8, 1.5, age));
  let wide = max(r, dist * goo.pixel * 0.55);
  let long = 1.0 + min(fast * 0.012 / max(r, 0.004), 2.8);
  o.position = frame.view_proj * vec4f(rel + o.ex * (q.x * wide * long) + o.ey * (q.y * wide), 1.0);
  o.drop = vec4f(wide, long, goo_dealt(seed, 8u), min(r / wide, 1.0));
  return o;
}

@fragment
fn fs_thrown(in: ThrownOut) -> SplatPixel {
  let s = list[in.id];
  let l = looks[s.look];
  let white = white_luminance();
  let age = goo.now - s.born;
  let e = cross(in.ex, in.ey);
  var o: SplatPixel;
  if (in.puff > 0.5) {
    let r2 = dot(in.q, in.q);
    if (r2 >= 1.0) {
      discard;
    }
    let c = textureSampleLevel(cloud_noise, linear_repeat,
                               vec3f(in.q * 0.13 + vec2f(0.0, -0.1 * in.drop.y), in.drop.z), 0.0).rg;
    let there = (1.0 - r2) * smoothstep(0.35, 0.8, 0.7 * c.r + 0.4 * c.g + 0.2 * (1.0 - r2));
    let a = 0.42 * there * in.drop.w;
    let g = goo.kinds[l.goo];
    let shade = 0.75 + 0.35 * in.q.y;
    let own = g.glow * (0.1 * exp(-age / l.glow_s)) + goo_heat(g.heat * 0.5) / white * 0.25 * exp(-age / l.cools);
    o.colour = vec4f((l.fume_rgb * s.light * shade + own) * (white * a), a);
    o.motion = vec4f(0.0, 0.0, 0.5 * a, 0.0);
    return o;
  }
  var g = goo.kinds[l.goo];
  let molten = clamp(1.0 - 0.5 * age, 0.0, 1.0);
  let c = goo_drop(g, in.q, in.drop.y, in.drop.x, in.ex, in.ey, e, in.drop.zzz,
                   GooLit(s.light * white, s.to, s.share), molten) * in.drop.w;
  if (c.a + c.g <= 0.0) {
    discard;
  }
  o.colour = c;
  o.motion = vec4f(0.0, 0.0, 0.7 * c.a, 0.0);
  return o;
}
