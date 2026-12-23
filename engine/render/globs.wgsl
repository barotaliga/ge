// WHAT A CREATURE THROWS, DRAWN (render/glob.hpp): one card a body, the ray of each of its pixels
// marched into the body's own distance field, and up to fourteen cards for the drops it shed.
//
// THE BODY is a head and two lobes trailing it melted into one, quivering; or a broken lump
// tumbling, a splinter of bone through it; or a core with twelve spikes that breathe. The march
// takes long steps in the open and ends at the skin; three more looks inside say how thick the body
// is there, which is what its light and the room's come through.
//
// `colour.rgb + picture x (1 - colour.a)`.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/blackbody.wgsl"
#include "render/wgsl/goo.wgsl"

struct Glob {
  at: vec3f,
  radius: f32,
  way: vec3f,
  speed: f32,
  light: vec3f,
  share: f32,
  to: vec3f,
  age: f32,
  gone: f32,
  look: u32,
  seed: u32,
  pad: u32,
}
struct Look {
  trails: f32,
  wobble: f32,
  lump: f32,
  spikes: f32,
  bone: f32,
  turns: f32,
  molten: f32,
  cools: f32,
  drops_hz: f32,
  drop_m: f32,
  drop_s: f32,
  grow: f32,
  goo: u32,
  pad0: u32,
  pad1: u32,
  pad2: u32,
}
@group(1) @binding(1) var<uniform> looks: array<Look, 8>;
@group(1) @binding(2) var<storage, read> list: array<Glob>;
@group(1) @binding(3) var scene_depth: texture_depth_2d;

const kSide = 1.75;    // the body's farthest reach aside, radii
const kGlobFall = 9.8;
const kGlobDrops = 14u;

struct GlobOut {
  @builtin(position) position: vec4f,
  @location(0) ray: vec3f,                      // from the eye, reaching the card
  @location(1) q: vec2f,                        // over a drop's card
  @location(2) @interpolate(flat) id: u32,
  @location(3) @interpolate(flat) drop: vec4f,  // its radius (0: the body), how drawn out, its seat, how molten
  @location(4) @interpolate(flat) ex: vec3f,
  @location(5) @interpolate(flat) ey: vec3f,
}

const kCard = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                              vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

@vertex
fn vs_glob(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> GlobOut {
  var o: GlobOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  o.id = iid;
  let b = list[iid];
  let l = looks[b.look];
  let q = kCard[vid % 6u];
  let part = vid / 6u;
  if (part == kGlobDrops) {
    // THE BODY, last, over its drops.
    if (b.gone > 0.0) {
      return o;
    }
    let dist = max(length(b.at), 1e-3);
    let e = -b.at / dist;
    let flat_way = b.way - e * dot(b.way, e);
    let seen = length(flat_way);
    let along = select(normalize(cross(vec3f(0.0, 1.0, 0.001), e)), flat_way / max(seen, 1e-4),
                       seen > 0.02);
    let across = cross(e, along);
    let side = b.radius * kSide;
    let back = b.radius * l.trails * 1.3 * seen;
    // Stood in front of the body, so what it is beside never cuts it: the pixel's own march knows
    // what is before it.
    let near = max(dist - side, 0.1) / dist;
    let grow = 1.0 + side / max(dist - side, 0.3);
    let c = b.at * near + (along * select(-(side + back), side, q.x > 0.0) + across * (q.y * side)) *
            (near * grow);
    o.position = frame.view_proj * vec4f(c, 1.0);
    o.ray = c;
    return o;
  }
  // A DROP: the `part`-th last let go.
  let flown = b.age - b.gone;
  let shed = floor(flown * l.drops_hz) - f32(part);
  if (shed < 0.0) {
    return o;
  }
  let seed = b.seed * 131u + u32(shed) * 977u;
  let since = b.age - (shed + 0.9 * goo_dealt(seed, 1u)) / l.drops_hz;
  if (since <= 0.0 || since >= l.drop_s || since < b.gone) {
    return o;
  }
  let deal = goo_dealt3(seed, 2u) * 2.0 - 1.0;
  // It leaves with half the body's speed and a little of its own.
  let go = b.way * (b.speed * (0.35 + 0.3 * goo_dealt(seed, 6u))) + deal * 0.7 + vec3f(0.0, 0.35, 0.0);
  let slow = 1.0 / (1.0 + 1.6 * since);
  let p = b.at - b.way * (b.speed * (since - b.gone)) + deal * (0.55 * b.radius) + go * (since * slow) -
          vec3f(0.0, 0.5 * kGlobFall * since * since, 0.0);
  let v = go * (slow * slow) - vec3f(0.0, kGlobFall * since, 0.0);
  let dist = max(length(p), 1e-3);
  if (dist < 0.15) {
    return o;
  }
  let e = -p / dist;
  let flat_v = v - e * dot(v, e);
  let fast = length(flat_v);
  let ex = select(normalize(cross(vec3f(0.0, 1.0, 0.001), e)), flat_v / max(fast, 1e-4), fast > 0.05);
  let ey = cross(e, ex);
  let big = goo_dealt(seed, 7u);
  // One that passes close by the eye stays a drop.
  let r = min(l.drop_m * (0.35 + 0.65 * big * big), 0.01 * dist) *
          (1.0 - smoothstep(0.7 * l.drop_s, l.drop_s, since)) * smoothstep(0.0, 0.03, since);
  let wide = max(r, dist * goo.pixel * 0.55);
  let long = 1.0 + min(fast * 0.012 / max(r, 0.004), 2.6);
  o.position = frame.view_proj * vec4f(p + ex * (q.x * wide * long) + ey * (q.y * wide), 1.0);
  o.q = q;
  o.ex = ex;
  o.ey = ey;
  o.drop = vec4f(wide, long, goo_dealt(seed, 8u), min(r / wide, 1.0));
  return o;
}

// The seams between lobes run together over `k`.
fn glob_melt(a: f32, b: f32, k: f32) -> f32 {
  let h = max(k - abs(a - b), 0.0) / k;
  return min(a, b) - h * h * k * 0.25;
}

fn glob_turned(p: vec3f, axis: vec3f, by: vec2f) -> vec3f {
  return p * by.x + cross(axis, p) * by.y + axis * (dot(axis, p) * (1.0 - by.x));
}

// What the march needs of one body, dealt once a pixel.
struct Body {
  way: vec3f,
  axis: vec3f,  // what it tumbles about
  turn: vec2f,
  lobe1: vec3f,
  lobe2: vec3f,
  sway: vec3f,
  seat: vec3f,
  swell: f32,
}

fn glob_body(b: Glob, l: Look) -> Body {
  var o: Body;
  let s = goo_dealt3(b.seed, 21u);
  o.way = b.way;
  let r = normalize(s * 2.0 - 1.0 + vec3f(0.01));
  o.axis = normalize(cross(b.way, r) + 0.3 * r);
  let turn = 6.2831853 * (l.turns * b.age + s.x);
  o.turn = vec2f(cos(turn), sin(turn));
  // The lobes swing behind it, each to its own time.
  let t = b.age * 9.0 + s.y * 6.28;
  let aside = normalize(cross(b.way, vec3f(0.13, 0.97, 0.21)));
  let over = cross(b.way, aside);
  o.lobe1 = -b.way * (0.72 * l.trails * (1.0 + 0.18 * sin(1.7 * t))) +
            (aside * sin(t) + over * cos(1.31 * t)) * (0.17 * l.wobble);
  o.lobe2 = -b.way * (1.3 * l.trails * (1.0 + 0.22 * sin(1.13 * t + 2.0))) +
            (aside * sin(0.83 * t + 1.0) + over * cos(1.07 * t + 2.0)) * (0.3 * l.wobble);
  o.sway = vec3f(1.9 * t, 2.3 * t + 1.0, 1.57 * t + 2.0);
  o.seat = s;
  o.swell = l.wobble * 0.13 * sin(1.21 * t + s.z * 6.28);
  return o;
}

// How far `p` (radii from its middle) is from the body's skin.
fn glob_far(p: vec3f, l: Look, b: Body) -> f32 {
  let a = dot(p, b.way);
  var d: f32;
  if (l.trails > 0.0) {
    // The head swells and flattens in turn.
    let across = p - b.way * a;
    let head = b.way * (a * (1.0 - b.swell)) + across * (1.0 + 0.6 * b.swell);
    d = glob_melt(length(head) - 0.8, length(p - b.lobe1) - 0.5, 0.5);
    d = glob_melt(d, length(p - b.lobe2) - 0.24, 0.42);
  } else {
    d = length(p) - select(0.8, 0.62, l.spikes > 0.0);
  }
  if (l.bone > 0.0) {
    // A JOINT OF MEAT: a haunch, a lump on it and a flap torn off, never a ball.
    let t = glob_turned(p, b.axis, b.turn);
    d = length(t * vec3f(1.05, 0.8, 1.35)) - 0.66;
    d = glob_melt(d, length(t - vec3f(0.42, -0.5 + 0.3 * b.seat.x, 0.16)) - 0.4, 0.22);
    d = glob_melt(d, length((t - vec3f(-0.5, -0.2 - 0.5 * b.seat.y, -0.12)) * vec3f(1.0, 0.7, 2.0)) - 0.3, 0.2);
  }
  if (l.wobble > 0.0) {
    let w = sin(p * 4.2 + b.sway);
    d += 0.055 * l.wobble * (w.x * w.y + w.y * w.z + w.z * w.x);
  }
  if (l.lump > 0.0 && d < 0.8) {
    let t = glob_turned(p, b.axis, b.turn);
    let n = textureSampleLevel(cloud_noise, linear_repeat, t * select(0.13, 0.21, l.bone > 0.0) + b.seat,
                               0.0).rg;
    d += l.lump * ((0.52 - n.r) * 1.9 + (0.5 - n.g) * 0.55);
    d *= 0.75;
    if (l.bone > 0.0) {
      let k = vec3f(t.x - 0.1, t.y - 0.12, t.z);
      let y = clamp(k.y, -0.2, l.bone);
      let knob = 0.1 + 0.06 * smoothstep(l.bone - 0.25, l.bone, y);
      d = min(d, length(k - vec3f(0.0, y, 0.0)) - knob);
    }
  }
  if (l.spikes > 0.0) {
    // Twelve ways out, a solid's corners: the nearest by folding, each spike breathing.
    let t = glob_turned(p, b.axis, b.turn);
    let s = select(vec3f(-1.0), vec3f(1.0), t >= vec3f(0.0));
    let f = abs(t);
    let w0 = vec3f(0.0, 0.5257, 0.8507);
    let w1 = w0.zxy;
    let w2 = w0.yzx;
    let c = vec3f(dot(f, w0), dot(f, w1), dot(f, w2));
    var w = w0;
    var u = c.x;
    if (c.y > u) {
      w = w1;
      u = c.y;
    }
    if (c.z > u) {
      w = w2;
      u = c.z;
    }
    let own = dot(w * s, vec3f(3.1, 5.7, 7.3));
    let out = 0.6 + l.spikes * (0.75 + 0.25 * sin(b.sway.x * 0.7 + own));
    let off = length(f - w * u);
    let thick = 0.2 * clamp((out - u) / (out - 0.35), 0.0, 1.0);
    d = glob_melt(d, max(off - thick, u - out) * 0.8, 0.16);
  }
  return d;
}

struct GlobPixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_glob(in: GlobOut) -> GlobPixel {
  var o: GlobPixel;
  let b = list[in.id];
  let l = looks[b.look];
  let g = goo.kinds[l.goo];
  let lit = GooLit(b.light * white_luminance(), b.to, b.share);
  let molten = clamp(l.molten * exp(-b.age / l.cools), 0.0, 1.0);
  if (in.drop.x > 0.0) {
    let e = cross(in.ex, in.ey);
    let c = goo_drop(g, in.q, in.drop.y, in.drop.x, in.ex, in.ey, e, in.drop.zzz, lit,
                     max(molten, 0.55)) * in.drop.w;
    if (c.a + c.g <= 0.0) {
      discard;
    }
    o.colour = c;
    o.motion = vec4f(0.0, 0.0, 0.7 * c.a, 0.0);
    return o;
  }
  let body = glob_body(b, l);
  let r = b.radius * clamp(b.age / l.grow, 0.2, 1.0);
  let d = normalize(in.ray);
  let c = b.at / r;
  // The ball that holds all of it.
  let hold = c - b.way * (0.65 * l.trails);
  let reach = kSide + 0.65 * l.trails;
  let mid = dot(hold, d);
  let miss2 = dot(hold, hold) - mid * mid;
  if (miss2 >= reach * reach) {
    discard;
  }
  let half = sqrt(reach * reach - miss2);
  var t = max(mid - half, 0.0);
  let end = mid + half;
  let depth = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  let wall = length(in.ray) * in.position.z / max(depth, 1e-9) / r;
  let px = goo.pixel * length(c);  // a pixel, in its radii
  var near = 9.0;
  var hit = false;
  for (var k = 0; k < 22; k++) {
    let far = glob_far(d * t - c, l, body);
    near = min(near, far);
    if (far < max(0.012, 0.4 * px)) {
      hit = true;
      break;
    }
    t += max(far * 0.92, 0.02);
    if (t > end) {
      break;
    }
  }
  let white = white_luminance();
  if (!hit || t > wall) {
    // THE AIR ROUND IT: what light it has, thrown a little way.
    let lights = max(max(g.glow.r, max(g.glow.g, g.glow.b)), g.heat / 700.0);
    if (lights <= 0.2 || mid > wall) {
      discard;
    }
    let edge = 1.0 - smoothstep(0.1, 1.0, sqrt(miss2) / reach);
    let air = exp(-4.0 * max(near, 0.0)) * edge * edge * 0.3;
    let hue = select(g.glow * white, goo_heat(g.heat * (0.55 + 0.3 * molten)), g.heat > 0.0);
    o.colour = vec4f(hue * air, 0.0);
    o.motion = vec4f(0.0, 0.0, air, 0.0);
    return o;
  }
  let p = d * t - c;
  let h = max(0.03, px);
  let k1 = vec3f(1.0, -1.0, -1.0);
  let n = normalize(k1 * glob_far(p + k1 * h, l, body) + k1.yyx * glob_far(p + k1.yyx * h, l, body) +
                    k1.yxy * glob_far(p + k1.yxy * h, l, body) +
                    vec3f(1.0) * glob_far(p + vec3f(1.0) * h, l, body));
  // How thick it is behind there: how deep three points along the ray lie in it.
  var thick = 0.0;
  if (g.clear > 0.004) {
    thick = 0.45 * (max(-glob_far(p + d * 0.3, l, body), 0.0) + max(-glob_far(p + d * 0.75, l, body), 0.0)) +
            0.9 * max(-glob_far(p + d * 1.3, l, body), 0.0);
    thick = (0.06 + 2.2 * thick) * r;
  } else {
    thick = r;
  }
  let own = glob_turned(p, body.axis, body.turn);
  var kind = g;
  if (l.bone > 0.0) {
    let k = own - vec3f(0.1, 0.12, 0.0);
    let bare = smoothstep(0.24, 0.17, length(k.xz)) * smoothstep(0.35, 0.6, k.y);
    kind.body = mix(g.body, vec3f(0.62, 0.55, 0.42), bare);
    kind.gloss = mix(g.gloss, 0.35, bare);
  }
  o.colour = goo_shade(kind, n, -d, own * 0.12 + body.seat, thick, lit, molten);
  o.motion = vec4f(0.0, 0.0, max(o.colour.a, 0.6), 0.0);
  return o;
}
