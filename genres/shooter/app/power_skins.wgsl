// WHAT A POWER DOES TO THE THING THAT HOLDS IT, DRAWN (app/power_skins.hpp). A body is its model's
// triangles as the frame drew them, each point with its place in the model at rest, so a crack or
// a ripple stays where it is on a thing that moves. Every triangle is cut finer here, laid again
// over the drawn model and moved: broken into plates, covered in black fluid, bent like a lens, its
// fire torn back. What the model is made of is read off the picture under it, so any game's model,
// whoever draws it, keeps its own paint.
//
// - `vs_skin`: the model's triangles again, one layer an instance; `fs_solid` for the layers that
//   hide what is under them, `fs_sheer` for those that let it through.
// - `vs_lash`, `fs_lash`: the arcs that leap from point to point of it, and to the floor.
// - `power_fluid.wgsl`, `power_crystal.wgsl`, `power_hell.wgsl`, `power_heart.wgsl`,
//   `power_rush.wgsl`, `power_wings.wgsl`: the ward's, the guard's, the pact's, the healing's, the
//   haste's and the flight's own.
// - `vs_mote`, `fs_mote`: the sparks, drops and specks, each a function of its number and the clock.
//
// Nothing is kept between frames.
#include "render/wgsl/frame.wgsl"

struct Vert {
  pos: vec3f,   // from the eye, m
  normal: u32,  // octahedral, two snorm16
  rest: vec3f,  // its place in the model at rest, m
  pad: u32,
}
struct Body {
  centre: vec3f,  // from the eye
  radius: f32,
  rgb: vec3f,
  kind: u32,
  hot: vec3f,
  amount: f32,  // how much of it shows, 0..1
  going: vec3f,  // m/s
  feet: f32,     // the floor under it, a height from the eye
  first: u32,    // its triangles
  count: u32,
  cuts: u32,     // each side of a triangle cut into so many
  seed: u32,
  cell: f32,     // the size of its broken pieces, m
  age: f32,      // s since it was taken or came to lie there
  worn: f32,     // 0 an item, 1 on a carrier, 2 on the weapon in the viewer's own hands (in a
                 // slice of the depth of its own)
  keys: f32,     // its light, in lit white faces
  head: vec3f,   // the top of a carrier's head, from the eye (has_head: one was found)
  face: f32,     // the way it looks, round from +x to +z
}
struct Params {
  time: f32,
  pixel: f32,  // a pixel's size at 1 m
  held_near: f32,  // the weapon's nearest depth over the world's
  pad: f32,
}

@group(1) @binding(0) var<uniform> powers: Params;
@group(1) @binding(1) var<storage, read> bodies: array<Body>;
@group(1) @binding(2) var<storage, read> verts: array<Vert>;
@group(1) @binding(3) var under: texture_2d<f32>;  // the picture before any of this
@group(1) @binding(4) var room: texture_2d<f32>;   // and it shrunk (app/power_room.wgsl)

const kStrength = 1u;
const kWard = 2u;
const kVeil = 3u;
const kHaste = 4u;
const kMend = 5u;
const kFlight = 6u;
const kFilm = 7u;
const kGuard = 8u;
const kPact = 9u;

const kSettled = 0.25;  // how little of what was here is kept for a surface that changes slowly
const kPerBody = 64u;  // app/power_skins.hpp's kPowerInstances
const kLashCuts = 20u;

// ── Chance ──

fn mix3(q: vec3u) -> vec3u {
  var v = q * 1664525u + 1013904223u;
  v.x += v.y * v.z;
  v.y += v.z * v.x;
  v.z += v.x * v.y;
  v ^= v >> vec3u(16u);
  v.x += v.y * v.z;
  v.y += v.z * v.x;
  v.z += v.x * v.y;
  return v;
}
fn chance3(q: vec3u) -> vec3f { return vec3f(mix3(q) >> vec3u(8u)) / 16777216.0; }

fn air_noise(p: vec3f) -> vec2f {
  return textureSampleLevel(cloud_noise, linear_repeat, p, 0.0).rg;
}

// Where a body's point is on the screen: the weapon in hand in its own slice of the depth.
fn on_screen(p: vec3f, b: Body) -> vec4f {
  let c = frame.view_proj * vec4f(p, 1.0);
  return vec4f(c.xy, c.z * select(1.0, powers.held_near, b.worn > 1.5), c.w);
}
// How much finer what flies off a body is drawn: a weapon in hand is an arm's length away.
fn fine(b: Body) -> f32 { return select(1.0, 0.3, b.worn > 1.5); }

// ── A body broken into pieces: the cells round scattered points in its rest frame ──

struct Piece {
  id: u32,
  edge: f32,     // to the nearest crack, in cells
  luck: vec3f,   // its own
  middle: vec3f, // from the point to its middle, in cells
}
fn piece_at(p: vec3f, seed: u32) -> Piece {
  let base = vec3i(floor(p));
  let f = p - floor(p);
  var best = 1e9;
  var near = vec3f(0.0);
  var at = vec3i(0);
  for (var i = 0; i < 27; i++) {
    let o = vec3i(i % 3, (i / 3) % 3, i / 9) - 1;
    let r = vec3f(o) + chance3(bitcast<vec3u>(base + o) + seed) - f;
    let d = dot(r, r);
    if (d < best) {
      best = d;
      near = r;
      at = o;
    }
  }
  var edge = 1e9;
  for (var i = 0; i < 27; i++) {
    let o = vec3i(i % 3, (i / 3) % 3, i / 9) - 1;
    let r = vec3f(o) + chance3(bitcast<vec3u>(base + o) + seed) - f;
    let to = r - near;
    if (dot(to, to) > 1e-5) {
      edge = min(edge, dot(0.5 * (near + r), normalize(to)));
    }
  }
  let own = mix3(bitcast<vec3u>(base + at) + seed + 77u);
  return Piece(own.x, edge, vec3f(own >> vec3u(8u)) / 16777216.0, near);
}

// A heart that beats four times and rests, each beat harder than the last.
fn four_beats(t: f32) -> f32 {
  let x = fract(t / 1.9) * 1.9;
  var b = 0.0;
  for (var k = 0; k < 4; k++) {
    let since = x - 0.17 * f32(k);
    if (since > 0.0) {
      b = max(b, (0.4 + 0.2 * f32(k)) * exp(-since * (7.0 - f32(k) * 1.3)) *
                   smoothstep(0.0, 0.03, since));
    }
  }
  return b;
}

fn oct_normal(packed: u32) -> vec3f {
  let e = unpack2x16snorm(packed);
  var n = vec3f(e, 1.0 - abs(e.x) - abs(e.y));
  if (n.z < 0.0) {
    n = vec3f((1.0 - abs(n.yx)) * select(vec2f(-1.0), vec2f(1.0), n.xy >= vec2f(0.0)), n.z);
  }
  return normalize(n);
}

// ── The skin ──

struct SkinOut {
  @builtin(position) position: vec4f,
  @location(0) at: vec3f,       // from the eye, where it is drawn
  @location(1) home: vec3f,     // and where that point of the model stands
  @location(2) rest: vec3f,
  @location(3) normal: vec3f,
  @location(4) @interpolate(flat) body: u32,
  @location(5) @interpolate(flat) layer: u32,
  @location(6) @interpolate(flat) piece: u32,
  @location(7) @interpolate(flat) lift: f32,
}

// Corner `c` of piece `k` of a triangle cut into `n` rows: its shares of the three corners.
fn cut_corner(k: u32, c: u32, n: u32) -> vec3f {
  let row = u32(sqrt(f32(k) + 0.5));
  let j = k - row * row;
  let col = j / 2u;
  var g: vec2u;
  if ((j & 1u) == 0u) {
    g = array<vec2u, 3>(vec2u(row, col), vec2u(row + 1u, col), vec2u(row + 1u, col + 1u))[c];
  } else {
    g = array<vec2u, 3>(vec2u(row, col), vec2u(row + 1u, col + 1u), vec2u(row, col + 1u))[c];
  }
  let a = f32(g.x) / f32(n);
  let b = f32(g.y) / f32(n);
  return vec3f(1.0 - a, a - b, b);
}

struct Point {
  at: vec3f,
  rest: vec3f,
  normal: vec3f,
  wide: f32,  // some_point's: how big the triangle it is on
}
fn body_point(b: Body, tri: u32, w: vec3f) -> Point {
  let v0 = verts[(b.first + tri) * 3u];
  let v1 = verts[(b.first + tri) * 3u + 1u];
  let v2 = verts[(b.first + tri) * 3u + 2u];
  return Point(v0.pos * w.x + v1.pos * w.y + v2.pos * w.z,
               v0.rest * w.x + v1.rest * w.y + v2.rest * w.z,
               normalize(oct_normal(v0.normal) * w.x + oct_normal(v1.normal) * w.y +
                         oct_normal(v2.normal) * w.z + vec3f(0.0, 1e-5, 0.0)),
               length(cross(v1.pos - v0.pos, v2.pos - v0.pos)));
}

fn turned(p: vec3f, a: f32) -> vec3f {
  let c = cos(a);
  let s = sin(a);
  return vec3f(p.x * c + p.z * s, p.y, p.z * c - p.x * s);
}

// Which way a body looks, and its right hand's side.
fn ahead_of(b: Body) -> vec3f { return vec3f(cos(b.face), 0.0, sin(b.face)); }
fn side_of(b: Body) -> vec3f { return vec3f(-sin(b.face), 0.0, cos(b.face)); }
// How much `n` faces the eye, 0..1. The weapon in hand is seen along its length, every side of it
// edge on: there the fall to the outline is counted from nearer the edge, or all of it is outline.
fn faced(b: Body, n: vec3f, to_eye: vec3f) -> f32 {
  let d = clamp(dot(n, to_eye), 0.0, 1.0);
  return select(d, min(0.15 + d * 3.0, 1.0), b.worn > 1.5);
}
fn has_head(b: Body) -> bool { return b.head.y > -1e8; }

@vertex
fn vs_skin(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> SkinOut {
  let which = iid / kPerBody;
  let layer = iid % kPerBody;
  let b = bodies[which];
  let per = b.cuts * b.cuts;
  let k = vid / 3u;
  let tri = k / per;
  let p = body_point(b, tri, cut_corner(k % per, vid % 3u, b.cuts));
  var o: SkinOut;
  o.home = p.at;
  o.rest = p.rest;
  o.normal = p.normal;
  o.body = which;
  o.layer = layer;
  var at = p.at;
  let t = powers.time;
  if (b.kind == kStrength) {
    let mid = body_point(b, tri, (cut_corner(k % per, 0u, b.cuts) + cut_corner(k % per, 1u, b.cuts) +
                                  cut_corner(k % per, 2u, b.cuts)) / 3.0);
    let piece = piece_at(mid.rest / b.cell, b.seed);
    o.piece = piece.id;
    let out = normalize(p.at - b.centre + p.normal * b.radius * 0.6);
    var lift = 0.0;
    if (b.kind == kStrength && layer == 1u) {
      // Driven off the body by each beat and hauled back, some much farther than the rest.
      let far = step(0.8, piece.luck.y);
      lift = b.cell * b.amount *
             (0.16 + 0.1 * piece.luck.x + four_beats(t - piece.luck.z * 0.05) * (0.5 + 0.7 * far) +
              far * (0.35 + 0.15 * sin(t * 2.1 + piece.luck.z * 6.28)));
      at += out * lift;
    }
    o.lift = lift / b.cell;
    if (lift == 0.0) {
      at += p.normal * 0.002;
    }
  } else if (b.kind == kWard) {
    at += p.normal * 0.003;
  } else if (b.kind == kPact) {
    if (layer == 0u) {
      at += p.normal * (0.002 + thorn_of(b, p.rest));
    } else {
      at = flame_point(b, p, layer - 1u);
      o.layer = layer - 1u;
    }
  } else if (b.kind == kGuard) {
    at += p.normal * 0.002;
  } else if (b.kind == kVeil) {
    at += p.normal * 0.006;
  } else if (b.kind == kHaste) {
    if (layer > 0u) {
      at = rush_point(b, p, layer - 1u);
      o.layer = layer - 1u;
    } else {
      at += p.normal * 0.002;
    }
  } else if (b.kind == kMend || b.kind == kFlight) {
    at += p.normal * 0.002;
  } else if (b.kind == kFilm) {
    let s = air_noise(p.rest * 0.9 + vec3f(t * 0.05, -t * 0.12, 0.0)).r - 0.5;
    at += p.normal * (b.radius * (0.045 + 0.09 * s));
  }
  o.at = at;
  o.position = on_screen(at, b);
  return o;
}

fn uv_of(p: vec3f) -> vec2f {
  let c = frame.view_proj * vec4f(p, 1.0);
  return vec2f(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5);
}
fn folded(uv: vec2f) -> vec2f { return 1.0 - abs(1.0 - (uv - 2.0 * floor(uv * 0.5))); }
fn picture(uv: vec2f) -> vec3f { return textureSampleLevel(under, linear_clamp, uv, 0.0).rgb; }

// What the model is painted at this point, off the picture: a little inside its edge, or the wall
// behind it would be taken for its paint.
fn own_paint(in: SkinOut) -> vec3f {
  return picture(uv_of(in.home - in.normal * 0.012));
}

// The room as something at `p` mirrors it along `d`: where that ray's point is seen on the screen,
// what is off it drawn in toward the edge, so a mirror always shows something of this very room.
fn room_along(p: vec3f, d: vec3f) -> vec3f {
  let c = frame.view_proj * vec4f(p + d * 2.4, 1.0);
  let off = vec2f(c.x, -c.y) / max(abs(c.w), 0.35);
  let uv = 0.5 + 0.5 * off / (1.0 + 0.8 * length(off));
  return textureSampleLevel(room, linear_clamp, uv, 0.0).rgb;
}

struct Drawn {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}
fn drawn(c: vec3f, a: f32, live: f32) -> Drawn {
  return Drawn(vec4f(clamp(c, vec3f(0.0), vec3f(60000.0)), a), vec4f(0.0, 0.0, live, 0.0));
}

#include "power_fluid.wgsl"
#include "power_crystal.wgsl"
#include "power_hell.wgsl"
#include "power_heart.wgsl"
#include "power_rush.wgsl"
#include "power_wings.wgsl"

@fragment
fn fs_solid(in: SkinOut, @builtin(front_facing) front: bool) -> Drawn {
  let b = bodies[in.body];
  let t = powers.time;
  let white = white_luminance();
  let lit = white * b.keys;
  let to_eye = -normalize(in.at);
  let paint = own_paint(in);
  if (b.kind == kStrength) {
    let p = piece_at(in.rest / b.cell, b.seed);
    let beat = four_beats(t - p.luck.z * 0.05);
    let flow = air_noise(in.rest * 2.6 + vec3f(t * 0.13, t * 0.31, -t * 0.09)).r;
    if (in.layer == 0u) {
      // What it cannot hold: dark between its veins, white along them, all of it lit by a beat.
      let vein = exp(-abs(flow - 0.5) * 30.0);
      let fold = air_noise(in.rest * 6.1 - vec3f(t * 0.2, t * 0.4, 0.0)).r;
      let seam = exp(-p.edge * p.edge * 90.0);
      let c = b.rgb * (0.10 + 0.7 * vein + 0.5 * beat * fold) +
              b.hot * (vein * vein * (0.8 + 3.0 * beat) + seam * (0.5 + 2.6 * beat));
      return drawn(c * lit, 1.0, kSettled);
    }
    let crack = 0.045 + 0.03 * p.luck.z;
    if (p.id != in.piece || p.edge < crack) {
      discard;
    }
    let near = p.edge - crack;
    if (!front) {
      // The inside of a plate, lit by what it was torn from.
      return drawn(paint * 0.25 + b.rgb * lit * (0.16 + 0.7 * beat), 1.0, kSettled);
    }
    // Its own paint, burnt dark toward the cracks, the cracks' very edge white hot.
    let burnt = exp(-near * 15.0);
    let rim = exp(-near * near * 2400.0);
    let creep = exp(-near * 13.0) * (0.12 + 0.75 * beat);
    let c = paint * (1.05 - 0.8 * burnt) + (b.rgb * (creep + rim * 0.9) + b.hot * rim * (0.35 + 2.2 * beat)) * lit;
    return drawn(c, 1.0, kSettled);
  }
  if (b.kind == kWard) {
    // A line of the power's light runs where the charge begins, and up each needle a little.
    let charge = charge_at(b, in.rest);
    let front = exp(-pow((charge - 0.16) * 14.0, 2.0)) * 0.8;
    let glow = select(front, in.lift * in.lift * 0.35, in.layer == 1u);
    let n = normalize(in.normal);
    let c = black_fluid(b, in.at, n, to_eye, glow);
    return drawn(mix(paint, c, b.amount), 1.0, kSettled);
  }
  if (b.kind == kPact) {
    return drawn(mix(paint, burnt_hide(b, in, paint, lit, to_eye), b.amount), 1.0, kSettled);
  }
  if (b.kind == kVeil) {
    // Light led round it: what is behind it, turned over as a drop of glass turns it, its edge a
    // thin ring of split colour. A band of its own body passes over, all that is left of it.
    let n = normalize(in.normal);
    let mid = uv_of(b.centre);
    let aspect = vec2f(frame.size.x * frame.size.w, 1.0);
    let span = b.radius / (length(b.centre) * powers.pixel) * frame.size.w;
    let d = (in.position.xy * frame.size.zw - mid) * aspect;
    let far = length(d) / max(span, 1e-4);
    let way = d / max(length(d), 1e-5);
    let bend = 1.12 + 0.9 * (1.0 - clamp(far, 0.0, 1.0));
    let lean = vec2f(dot(n, vec3f(frame.view_proj[0][0], frame.view_proj[1][0], frame.view_proj[2][0])),
                     -dot(n, vec3f(frame.view_proj[0][1], frame.view_proj[1][1], frame.view_proj[2][1])));
    let base = mid - way * span * bend / aspect + lean * span * 0.16 / aspect;
    let split = lean * span * 0.05 / aspect;
    var c = vec3f(picture(folded(base + split)).r, picture(folded(base)).g, picture(folded(base - split)).b);
    let facing = clamp(dot(n, to_eye), 0.0, 1.0);
    let ring = pow(1.0 - facing, 3.0);
    c = c * (0.94 - 0.35 * ring) + b.rgb * ring * lit * 0.35;
    // The wipe: up the body and down again, its edge a line of the power's own light.
    let high = (in.at.y - b.centre.y) / b.radius;
    let sweep = 1.5 * sin(t * 0.9);
    let ragged = (air_noise(in.rest * 3.0).r - 0.5) * 0.7;
    let off = abs(high + ragged - sweep);
    let seen = smoothstep(0.3, 0.16, off) * b.amount;
    let line = exp(-pow((off - 0.24) * 22.0, 2.0));
    c = mix(c, paint, seen) + b.hot * line * lit * 0.8;
    return drawn(c, 1.0, kSettled);
  }
  if (b.kind == kGuard) {
    if (in.layer == 1u) {
      let n = normalize(in.normal);
      return drawn(cut_stone(b, in.at, n, to_eye, chance3(vec3u(in.piece, 3u, 5u)).x, in.lift), 1.0, kSettled);
    }
    return drawn(mix(paint, faceted(b, in, paint, to_eye), b.amount), 1.0, kSettled);
  }
  if (b.kind == kMend) {
    return drawn(mix(paint, clear_body(b, in, paint, lit, to_eye), b.amount), 1.0, kSettled);
  }
  if (b.kind == kFlight) {
    return drawn(mix(paint, under_wings(b, in, paint, lit, to_eye), b.amount), 1.0, kSettled);
  }
  if (b.kind == kHaste) {
    return drawn(mix(paint, rush_body(b, in, paint, lit, to_eye), b.amount), 1.0, kSettled);
  }
  discard;
  return drawn(vec3f(0.0), 0.0, 0.0);
}

@fragment
fn fs_sheer(in: SkinOut, @builtin(front_facing) front: bool) -> Drawn {
  let b = bodies[in.body];
  let t = powers.time;
  let lit = white_luminance() * b.keys;
  let to_eye = -normalize(in.at);
  if (b.kind == kHaste) {
    let c = rush_flame(b, in, lit, to_eye);
    return drawn(c.rgb, c.a, clamp(c.a * 3.0, 0.0, 1.0));
  }
  if (b.kind == kPact) {
    let c = hell_flame(b, in, lit);
    return drawn(c.rgb, c.a, clamp(c.a * 3.0, 0.0, 1.0));
  }
  if (b.kind == kFilm) {
    // A film as thin as a soap bubble's: the colours its thickness makes, thin at the top, running
    // down; it shows by its edge and by what it mirrors.
    let n = normalize(in.normal);
    let cosine = abs(dot(n, to_eye));
    let flow = air_noise(in.rest * 1.1 + vec3f(t * 0.04, t * 0.09, 0.0)).r + 0.5 * air_noise(in.rest * 2.7 + vec3f(0.0, t * 0.17, t * 0.05)).r;
    let high = clamp((in.at.y - b.centre.y) / b.radius * 0.5 + 0.5, 0.0, 1.0);
    let thick = (0.18 + 0.55 * (1.0 - high) + 0.65 * flow) * sqrt(1.0 - (1.0 - cosine * cosine) / 1.77);
    let bands = 0.5 - 0.5 * cos(6.2831853 * 2.66 * thick / vec3f(0.65, 0.53, 0.44));
    let fres = 0.05 + 0.95 * pow(1.0 - cosine, 3.0);
    let seen = room_along(in.at, reflect(-to_eye, n));
    let a = clamp(fres, 0.0, 1.0) * b.amount * select(0.35, 1.0, front);
    let c = bands * (seen * 1.2 + b.rgb * lit * 0.5) * a + b.hot * pow(bands.g, 8.0) * fres * lit * 0.12;
    return drawn(c, a * 0.3, a);
  }
  discard;
  return drawn(vec3f(0.0), 0.0, 0.0);
}

// ── The arcs ──

struct LashOut {
  @builtin(position) position: vec4f,
  @location(0) across: vec2f,
  @location(1) @interpolate(flat) rgb: vec3f,
  @location(2) @interpolate(flat) hot: vec3f,
}

fn some_point(b: Body, luck: vec3u) -> Point {
  let r = chance3(luck);
  let tri = min(u32(r.x * f32(b.count)), b.count - 1u);
  let s = sqrt(r.y);
  return body_point(b, tri, vec3f(1.0 - s, s * (1.0 - r.z), s * r.z));
}

@vertex
fn vs_lash(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> LashOut {
  let b = bodies[iid / kPerBody];
  let own = iid % kPerBody;
  let me = chance3(vec3u(own, b.seed, 3u));
  let rate = 2.2 + 2.0 * me.x;
  let clock = powers.time * rate + me.y;
  let turn = u32(floor(clock));
  let f = fract(clock);
  let luck = vec3u(own, turn, b.seed);
  let from_ = some_point(b, luck);
  var to_ = some_point(b, luck + 101u);
  let grounded = (own & 1u) == 0u && b.worn < 1.5 && b.feet < 0.0 + b.centre.y && b.centre.y - b.feet < 2.2;
  var arch = 0.45;
  if (b.worn > 1.5) {
    // Seen this near a long bolt is a line over the picture: the nearest of a few.
    for (var i = 1u; i < 4u; i++) {
      let other = some_point(b, luck + 101u + i * 17u);
      if (distance(other.at, from_.at) < distance(to_.at, from_.at)) {
        to_ = other;
      }
    }
  }
  if (grounded) {
    let r = chance3(luck + 7u);
    let a = r.x * 6.2831853;
    to_.at = vec3f(from_.at.x + cos(a) * b.radius * (0.2 + 0.8 * r.y), b.feet + 0.01,
                   from_.at.z + sin(a) * b.radius * (0.2 + 0.8 * r.y));
    arch = 0.15;
  }
  let k = vid / 6u;
  let corner = array<vec2f, 6>(vec2f(0.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0), vec2f(0.0, -1.0),
                               vec2f(1.0, 1.0), vec2f(0.0, 1.0))[vid % 6u];
  let long = distance(from_.at, to_.at);
  let out = normalize(0.5 * (from_.at + to_.at) - b.centre + vec3f(0.0, 0.02, 0.0));
  var pts: array<vec3f, 2>;
  let jump = u32(floor(powers.time * 34.0));
  for (var e = 0u; e < 2u; e++) {
    let i = k + e;
    let s = f32(i) / f32(kLashCuts);
    let env = sin(s * 3.14159265);
    // Three lengths of kink: two of the bolt's own, and the shiver that is new each instant.
    let c4 = f32(i) / 4.0;
    let big = mix(chance3(vec3u(u32(floor(c4)), turn, own + b.seed)), chance3(vec3u(u32(floor(c4)) + 1u, turn, own + b.seed)), fract(c4)) - 0.5;
    let mid = chance3(vec3u(i, turn + 57u, own + b.seed)) - 0.5;
    let small = chance3(vec3u(i, jump, own + b.seed)) - 0.5;
    pts[e] = mix(from_.at, to_.at, s) + out * (env * arch * long) + (big * 0.42 + mid * 0.17 + small * 0.08) * (env * long);
  }
  let p = pts[u32(corner.x)];
  let dist = max(length(p), 0.05);
  let side = normalize(cross(pts[1] - pts[0], p) + 1e-6);
  let thin = 0.012 * mix(0.8, 1.3, me.z) * fine(b);
  let wide = max(thin, dist * powers.pixel * 1.6);
  var o: LashOut;
  o.position = on_screen(p + side * (corner.y * wide), b);
  let alive = select(0.0, 1.0, f < 0.55) * (1.0 - f / 0.55) * (0.55 + 0.45 * chance3(vec3u(jump, own, 9u)).x);
  let go = alive * b.amount * thin / wide * select(1.0, 0.35 + four_beats(powers.time) * 1.6, b.kind == kStrength);
  let lit = white_luminance() * b.keys;
  o.across = vec2f(corner.y, go);
  o.rgb = b.rgb * lit * 3.0;
  o.hot = b.hot * lit * 9.0;
  if (go < 0.01) {
    o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  }
  return o;
}

@fragment
fn fs_lash(in: LashOut) -> Drawn {
  let d = abs(in.across.x);
  let core = exp(-d * d * 40.0);
  let halo = exp(-d * 3.2) * (1.0 - d);
  let c = (in.hot * core + in.rgb * halo) * in.across.y;
  return drawn(c, 0.0, clamp(core + halo, 0.0, 1.0) * in.across.y);
}

// ── The sparks, the drops and the specks ──

struct MoteOut {
  @builtin(position) position: vec4f,
  @location(0) q: vec2f,
  @location(1) @interpolate(flat) rgb: vec3f,
  @location(2) @interpolate(flat) body: u32,
  @location(3) @interpolate(flat) bead: vec4f,  // a drop's middle, from the eye; its size (0: a spark)
}

struct Flown {
  at: vec3f,
  size: f32,
  way: vec3f,   // what it is drawn out along, m
  light: f32,
}
fn fly(b: Body, own: u32) -> Flown {
  let me = chance3(vec3u(own, b.seed, 11u));
  let t = powers.time;
  var o: Flown;
  if (b.kind == kStrength) {
    // Thrown off by the beats, falling.
    let life = 0.45 + 0.5 * me.x;
    let clock = t / life + me.y;
    let f = fract(clock);
    let luck = vec3u(own, u32(floor(clock)), b.seed + 31u);
    let p = some_point(b, luck);
    let r = chance3(luck + 5u) - 0.5;
    let v = normalize(p.normal + r * 1.6) * (0.9 + 1.7 * me.z) * (0.4 + 0.6 * b.radius);
    let s = f * life;
    o.at = p.at + v * s - vec3f(0.0, 3.2 * s * s, 0.0) - b.going * (s * 0.8);
    o.way = (v - vec3f(0.0, 6.4 * s, 0.0) - b.going * 0.8) * 0.022;
    o.size = 0.0045;
    o.light = (1.0 - f) * (1.0 - f) * 7.0;
    return o;
  }
  if (b.kind == kWard) {
    if (own % 3u == 0u) {
      // A bead of the fluid itself, thrown up, hanging, falling home.
      let life = 1.5 + me.x;
      let clock = t / life + me.y;
      let f = fract(clock);
      let luck = vec3u(own, u32(floor(clock)), b.seed + 31u);
      let p = some_point(b, luck);
      let swing = turned(p.at - b.centre, sin(f * 3.14159) * 0.9 * (me.z - 0.5));
      o.at = b.centre + swing * (1.0 + 0.0 * f) + normalize(p.normal + vec3f(0.0, 0.5, 0.0)) * (sin(f * 3.14159) * b.radius * (0.35 + 0.35 * me.z));
      o.size = -b.radius * (0.02 + 0.03 * me.z) * smoothstep(0.0, 0.12, f) * smoothstep(1.0, 0.88, f);
      o.way = vec3f(0.0);
      o.light = 1.0;
      return o;
    }
    // What strikes it: straight in from the room, and off it again.
    let life = 0.55 + 0.35 * me.x;
    let clock = t / life + me.y;
    let f = fract(clock);
    let luck = vec3u(own, u32(floor(clock)), b.seed + 31u);
    let p = some_point(b, luck);
    let r = chance3(luck + 5u) - 0.5;
    let in_ = -normalize(p.normal + r * 1.5);
    let off = reflect(in_, p.normal);
    let hit = 0.32;
    let speed = b.radius * 3.4;
    if (f < hit) {
      o.at = p.at - in_ * ((hit - f) * life * speed * 2.2);
      o.way = in_ * 0.05;
      o.light = smoothstep(0.0, hit, f) * 2.0;
    } else {
      let s = (f - hit) * life;
      o.at = p.at + off * (s * speed) - vec3f(0.0, 2.4 * s * s, 0.0);
      o.way = off * 0.045 - vec3f(0.0, 0.1 * s, 0.0);
      o.light = pow(1.0 - (f - hit) / (1.0 - hit), 2.0) * 9.0;
    }
    o.size = 0.004;
    return o;
  }
  if (b.kind == kPact) {
    return hell_mote(b, own, me);
  }
  if (b.kind == kMend) {
    // Up from the floor round it, winding in, and home.
    let life = 1.3 + 0.9 * me.x;
    let clock = t / life + me.y;
    let f = fract(clock);
    let luck = vec3u(own, u32(floor(clock)), b.seed + 31u);
    let p = some_point(b, luck);
    let away = (1.0 - f) * (1.0 - f);
    let from_ = b.centre + turned(normalize(p.at - b.centre + 1e-4) * b.radius * 2.0, away * 2.4);
    var at = mix(p.at, from_, away);
    at.y = mix(at.y, max(b.feet, b.centre.y - b.radius * 1.4), away * 0.9);
    o.at = at;
    o.way = (p.at - at) * 0.04;
    o.size = 0.006;
    o.light = smoothstep(0.0, 0.25, f) * 3.4 * (0.5 + f);
    return o;
  }
  if (b.kind == kFlight) {
    // The floor's own dust and grit, let go.
    let life = 2.6 + 1.6 * me.x;
    let clock = t / life + me.y;
    let f = fract(clock);
    let luck = chance3(vec3u(own, u32(floor(clock)), b.seed + 31u));
    let a = luck.x * 6.2831853 + f * 0.8;
    let r = b.radius * (0.25 + 1.15 * sqrt(luck.y));
    let low = max(b.feet, b.centre.y - b.radius * 2.0);
    o.at = vec3f(b.centre.x + cos(a) * r, low + f * f * b.radius * (1.6 + 1.4 * luck.z), b.centre.z + sin(a) * r);
    o.way = vec3f(0.0, 0.004 + 0.012 * f, 0.0);
    o.size = 0.004 + 0.005 * luck.z;
    o.light = smoothstep(0.0, 0.12, f) * smoothstep(1.0, 0.6, f) * 1.7;
    return o;
  }
  if (b.kind == kHaste) {
    // Struck off by its own rush.
    let life = 0.3 + 0.3 * me.x;
    let clock = t / life + me.y;
    let f = fract(clock);
    let luck = vec3u(own, u32(floor(clock)), b.seed + 31u);
    let p = some_point(b, luck);
    let w = wind_at(b, p.at);
    let back = -w.xyz * (1.5 + 5.0 * w.w);
    let s = f * life;
    o.at = p.at + p.normal * 0.02 + back * s * 0.55 + p.normal * s * 0.3;
    o.way = back * 0.035;
    o.size = 0.0035;
    o.light = (1.0 - f) * 4.0;
    return o;
  }
  if (b.kind == kFilm) {
    // Drops that gather under it and let go.
    let life = 1.1 + 0.8 * me.x;
    let clock = t / life + me.y;
    let f = fract(clock);
    let luck = vec3u(own, u32(floor(clock)), b.seed + 31u);
    let p = some_point(b, luck);
    let s = max(f - 0.45, 0.0) * life;
    o.at = p.at + p.normal * (b.radius * 0.06) - vec3f(0.0, min(f, 0.45) * 0.06 + 4.9 * s * s, 0.0);
    o.way = vec3f(0.0);
    o.size = -(0.006 + 0.008 * me.z) * smoothstep(0.0, 0.3, f);
    o.light = 1.0;
    if (o.at.y < b.feet) {
      o.size = 0.0;
    }
    return o;
  }
  if (b.kind == kVeil) {
    // Specks that drift toward it and are not there when they arrive.
    let life = 1.8 + me.x;
    let clock = t / life + me.y;
    let f = fract(clock);
    let luck = chance3(vec3u(own, u32(floor(clock)), b.seed + 31u)) * 2.0 - 1.0;
    let d = normalize(luck + 1e-3);
    o.at = b.centre + turned(d, f * 1.6) * b.radius * (2.0 - 1.15 * f);
    o.way = -d * 0.012;
    o.size = 0.004;
    o.light = smoothstep(0.0, 0.3, f) * smoothstep(1.0, 0.8, f) * 2.0;
    return o;
  }
  o.size = 0.0;
  return o;
}

@vertex
fn vs_mote(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> MoteOut {
  let b = bodies[iid / kPerBody];
  // More of them than a body has instances: the vertex says which of its four.
  let own = (iid % kPerBody) * 4u + vid / 6u;
  var m = fly(b, own);
  m.size *= fine(b);
  m.way *= fine(b);
  let q = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, -1.0),
                          vec2f(1.0, 1.0), vec2f(-1.0, 1.0))[vid % 6u];
  var o: MoteOut;
  let dist = max(length(m.at), 0.05);
  let e = m.at / dist;
  let bead = m.size < 0.0;
  let r = max(abs(m.size), dist * powers.pixel * select(0.9, 1.4, bead));
  let flat_way = m.way - e * dot(m.way, e);
  let long = length(flat_way);
  let along = select(normalize(cross(vec3f(0.0, 1.0, 0.001), e)), flat_way / max(long, 1e-6), long > 1e-5);
  let across = cross(e, along);
  let p = m.at + along * (q.x * (r + long)) + across * (q.y * r);
  o.position = on_screen(p, b);
  o.q = q;
  let kept = min(abs(m.size) / r, 1.0);
  o.rgb = mix(b.rgb, b.hot, 0.6) * (white_luminance() * b.keys * m.light * b.amount * kept);
  o.bead = select(vec4f(0.0), vec4f(m.at, r), bead);
  o.body = iid / kPerBody;
  if (m.size == 0.0 || m.light <= 0.0 || b.amount <= 0.0) {
    o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  }
  return o;
}

@fragment
fn fs_mote(in: MoteOut) -> Drawn {
  let d2 = dot(in.q, in.q);
  if (in.bead.w > 0.0) {
    if (d2 > 1.0) {
      discard;
    }
    let to_eye = -normalize(in.bead.xyz);
    let right = normalize(cross(vec3f(0.0, 1.0, 0.001), -to_eye));
    let up = cross(-to_eye, right);
    let n = right * in.q.x + up * in.q.y + to_eye * sqrt(1.0 - d2);
    let b = bodies[in.body];
    if (b.kind == kWard) {
      return drawn(black_fluid(b, in.bead.xyz, n, to_eye, 0.0), 1.0, 0.6);
    }
    let seen = room_along(in.bead.xyz, reflect(-to_eye, n));
    let shine = pow(max(dot(n, normalize(to_eye + vec3f(0.0, 0.8, 0.0))), 0.0), 40.0);
    return drawn(seen * 1.1 + in.rgb * (0.12 + shine * 1.6), 0.9, 1.0);
  }
  let a = exp(-in.q.y * in.q.y * 3.0) * (1.0 - in.q.x * in.q.x) * (1.0 - in.q.y * in.q.y);
  return drawn(in.rgb * a, 0.0, clamp(a, 0.0, 1.0));
}
