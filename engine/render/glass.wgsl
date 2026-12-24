// GLASS (render/glass.hpp, docs/rendering.md § Glass): a window's pane drawn as what it is, a slab
// with two surfaces. Two draws a pane over the finished world:
//
//   fs_through  what the pane keeps of the light from behind it, multiplied into the picture
//   fs_light    what the pane itself sends the eye, added: the room mirrored by both surfaces, the
//               ground and painted parts lit by both rooms, dirt, broken rims, the lamps' glints
//
// THE MIRRORED ROOM comes from cubes that stand inside the panes (render/room_probe.hpp, still
// rooms). A ray that leaves the pane starts a step or two off the cube's own centre, so what it meets
// must be known. The level turned over the pane's plane says it (`ray_ends`, glass_shape.wgsl): the
// cube then only gives the light of that one place, from a stand that sees it (`room_shown`), and an
// edge of the room lies where it does in a true mirror. Without the level the wall is searched for
// along the ray in the cube (`wall_along`): empty stretches are skipped whole by the softened levels,
// and a wall, a straight line in the cube's nearness, is landed on in one step.
#include "render/wgsl/frame.wgsl"

struct Sheet {
  middle: vec4f,  // world m; w: how thick, m
  normal: vec4f,  // toward who sees it; w: 0 a pane, 1 a slab's rim, 2 a window painted on a wall
  across: vec4f,  // the sheet's frame; w: half its size along it, m
  up: vec4f,
  u_way: vec4f,  // where the picture's columns run in the world; w: the window's own number, 0..1
  v_way: vec4f,  // where its rows run (down the picture)
  stand_way: vec4f,  // dot(at, xyz) + w: how far along the stands a point lies
  tint: vec4f,       // what the glass keeps of light straight through; w: its plane in `ends_whose`
  first_edge: u32,
  edges: u32,
  first_stand: u32,
  stands: u32,
}

struct Corner {
  at: vec3f,
  u: f32,
  place: vec2f,
  v: f32,
  sheet: u32,
}

struct Settings {
  reflect: f32,  // the surfaces' mirror against window glass's own (1)
  dirt: f32,
  levels: f32,  // the cube's softened levels
  size: f32,    // its texels a face
  pixel: f32,   // rad a pixel at the view's middle
  lamps: f32,
  waver: f32,  // how far from flat the panes are, rad
  time: f32,
  mirror: vec4f,     // the plane the figures were mirrored in: dot(p, xyz) = w
  mirror_at: vec4f,  // x: 1 when they were; y: the near plane; z: the light behind painted windows;
                     // w: 1 when `ends` holds this frame's level
}

struct Lamp {
  at: vec4f,     // world m; w: its size, m
  light: vec4f,  // its luminance times its size's square (candela), the frame's units; w 1: it
                 // lights a white wall 1 m off as `rgb` whites
  image: vec4f,  // x: the share of `light` its image in the pane shines with
}

@group(1) @binding(0) var<storage, read> corners: array<Corner>;
@group(1) @binding(1) var<storage, read> sheets: array<Sheet>;
@group(1) @binding(2) var<storage, read> edges: array<vec4f>;  // a, b; b.x + kFree: free
// Each stand: world m; w: -1 no room kept, else the room's number and how far it has faded in
// (0 .. 0.99).
@group(1) @binding(3) var<storage, read> stands: array<vec4f>;
@group(1) @binding(4) var<uniform> settings: Settings;
@group(1) @binding(5) var rooms: texture_cube_array<f32>;
@group(1) @binding(6) var room_sampler: sampler;
@group(1) @binding(7) var<uniform> lamps: array<Lamp, 8>;

@group(1) @binding(8) var figures: texture_2d<f32>;       // the figures the mirrored eye sees
@group(1) @binding(9) var figures_depth: texture_depth_2d;
@group(1) @binding(10) var ends: texture_depth_2d;       // where the mirrored rays end
@group(1) @binding(11) var ends_whose: texture_2d<u32>;  // a pixel's plane, 0 none; kInSky

@group(2) @binding(0) var coat_map: texture_2d<f32>;
@group(2) @binding(1) var form_map: texture_2d<f32>;
@group(2) @binding(2) var picture_sampler: sampler;

const kFree = 1000.0;
const kPlane = 0x7fu;  // `ends_whose`: whose plane (glass_shape.cpp)
const kInSky = 0x80u;  // and that the mirrored way ends on a face of sky
const kSky = 2000.0;  // m: how far off a kept room holds its sky (room_probe_keep.wgsl)
const kMostStretches = 24;  // along a mirrored ray, for the wall it meets
const kGround = 0.52;   // how much of what comes through ground glass scatters
const kSteepest = 0.6;  // glass/picture.hpp's

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) uv: vec2f,
  @location(2) place: vec2f,
  @location(3) @interpolate(flat) sheet: u32,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VertexOut {
  let c = corners[i];
  let s = sheets[c.sheet];
  var out: VertexOut;
  out.rel = c.at - frame.eye.xyz;
  if (s.normal.w == 2.0) {
    // A window painted on a wall lies in the wall's own plane: its shine is drawn just before it.
    out.rel += s.normal.xyz * (0.002 + 0.0006 * length(out.rel));
  }
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.uv = vec2f(c.u, c.v);
  out.place = c.place;
  out.sheet = c.sheet;
  return out;
}

fn hash(p: vec2f) -> f32 {
  let q = fract(p * vec2f(0.1031, 0.1137));
  let r = q + dot(q, q.yx + 33.33);
  return fract((r.x + r.y) * r.x * 7.31);
}

fn noise(p: vec2f) -> f32 {
  let i = floor(p);
  let f = p - i;
  let u = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash(i), hash(i + vec2f(1.0, 0.0)), u.x),
             mix(hash(i + vec2f(0.0, 1.0)), hash(i + vec2f(1.0, 1.0)), u.x), u.y);
}

// How far the pane's surface leans from flat at `p` (m), as slopes: glass is drawn or rolled in one
// direction and lies in slow waves across it, which is what makes a mirrored lamp swim as one walks.
fn waver(p: vec2f, seed: f32) -> vec2f {
  let a = seed * 61.0;
  let bend = sin(p.y * 1.9 + a) + 0.6 * sin(p.y * 4.3 + 2.1 * a);
  return vec2f(0.60 * sin(p.x * 6.1 + bend + a) + 0.40 * sin(p.x * 13.7 - 1.7 * bend + 3.0 * a),
               0.45 * sin(p.y * 3.3 + 0.8 * sin(p.x * 2.7 + a) + a) + 0.2 * sin(p.y * 9.1 + p.x * 2.3));
}

// How far along the last ray looked up its wall was, m.
var<private> met: f32;

// How near the kept room's surface is the way `d`, 1/m. Across an edge the texels' own values run from
// one surface to the other through depths where nothing is, so there it is the nearer one's as long
// as a little of it covers the look: the colour, which runs across too, then fades it out.
fn near_at(room: i32, d: vec3f) -> f32 {
  let near = textureSampleLevel(rooms, room_sampler, d, room, 0.0).a;
  let four = textureGather(3, rooms, room_sampler, d, room);
  let most = max(max(four.x, four.y), max(four.z, four.w));
  let least = min(min(four.x, four.y), min(four.z, four.w));
  if (most < least * 1.25) {
    return near;
  }
  return select(least, most, near > mix(least, most, 0.15));
}

// Where the ray from `q` (off the stand) along `r` first meets the kept room, as 1 / its way there.
//
// Written by s = 1 / t the ray's point lies the way r + s q from the stand, 1 / near times s off, so
// it is behind what the cube shows there where g(s) = near * |r + s q| - s is above 0. A flat wall
// makes g a straight line, and near (1 / distance) runs straight over a wall from texel to texel, so
// a step along the line lands on it, between texels too.
//
// From the glass outward (s falls to 0): a stretch whose nearest thing lies beyond the ray is skipped
// whole, and the next is longer. Where one has something in it, two looks side by side give the line
// of the wall there, a third half way along it says that it is one wall all the way, and a fourth
// lands on it; else the stretch is halved. A jump of g is no hit: there the ray passed behind an edge
// the stand sees in front of it, and may come out again.
fn wall_along(room: i32, q: vec3f, r: vec3f) -> f32 {
  let texels = length(q - r * dot(q, r)) * settings.size * 0.6366;  // crossed as s goes by 1, near 0
  // No nearer than the nearest thing the look could cross.
  let nearest = nearest_in(room, q, r, 0.0, 1.0, texels) * 1.1;
  var s = min(8.0, 1.0 / max(1.0 / nearest - length(q), 0.12));
  var stretch = 0.25 * s;
  var beside = -1.0;  // where it went in behind the last edge, until it comes out
  for (var i = 0; i < kMostStretches && s > 1.0 / kFree; i++) {
    stretch = min(stretch, s);
    if (beside >= 0.0) {
      s -= stretch;
      stretch *= 1.5;
      if (beyond(room, q, r, s) < 0.0) {
        beside = -1.0;
        stretch = 0.25 * s;
      }
      continue;
    }
    let d = r + q * s;
    let pace = 1.5 * dot(d, d) / max(texels, 1.0);
    if (stretch > pace) {
      let near = nearest_in(room, q, r, s - stretch, s, texels) * 1.03;
      if (near < s - stretch) {
        s -= stretch;
        stretch *= 2.0;
        continue;
      }
      s = min(s, near);
    }
    stretch = max(0.5 * stretch, pace);
    var g = beyond(room, q, r, s);
    if (g >= 0.0) {
      return s;
    }
    var behind = max(s - pace, 0.0);
    var g_behind = beyond(room, q, r, behind);
    if (g_behind < 0.0) {
      let rise = (g_behind - g) / (s - behind);
      let meets = behind + g_behind / rise;
      s = behind;
      g = g_behind;
      if (rise <= 0.0 || meets <= 0.0) {
        continue;
      }
      let g_half = beyond(room, q, r, 0.5 * (s + meets));
      if (g_half >= 0.0 || abs(g_half - 0.5 * g) > 0.05 * abs(g) + 0.001 * s) {
        continue;
      }
      behind = meets;
      g_behind = beyond(room, q, r, meets);
      if (abs(g_behind) < 0.002 * meets) {
        return meets;
      }
      if (g_behind < 0.0) {
        s = meets;
        continue;
      }
    }
    for (var j = 0; j < 4; j++) {
      // Along the line first, then by halves, in turn.
      let part = select(0.5, clamp(g / (g - g_behind), 0.0, 1.0), (j & 1) == 0);
      let at = mix(s, behind, part);
      let g_at = beyond(room, q, r, at);
      if (g_at < 0.0) {
        s = at;
        g = g_at;
      } else {
        behind = at;
        g_behind = g_at;
      }
    }
    if (g_behind - g < 3.0 * (s - behind) + 0.001 * s) {
      return behind;
    }
    beside = s;
    s = behind;
    stretch = pace;
  }
  // Never out again: what lies beside the edge goes on.
  return select(s, beside, beside >= 0.0);
}

// The nearest thing the look crosses as s goes from `begin` to `end`, as the s it lies at there.
fn nearest_in(room: i32, q: vec3f, r: vec3f, begin: f32, end: f32, texels: f32) -> f32 {
  let mid = r + q * mix(begin, end, 0.5);
  let across = min(log2(max((end - begin) * texels / dot(mid, mid), 1.0)) + 1.0, settings.levels);
  return textureSampleLevel(rooms, room_sampler, mid, room, across).a * length(mid);
}

fn beyond(room: i32, q: vec3f, r: vec3f, s: f32) -> f32 {
  let d = r + q * s;
  return near_at(room, d) * length(d) - s;
}

// One room's light along `r` from the world point `at`, `level` softened levels down, and how far
// the room has faded in (a). `again`: a ray beside the last one looked up, whose wall is its own.
fn room_from(k: u32, at: vec3f, r: vec3f, level: f32, again: bool) -> vec4f {
  let stand = stands[k];
  if (stand.w < 0.0) {
    return vec4f(0.0);
  }
  let room = i32(stand.w);
  let q = at - stand.xyz;
  var s = 0.0;
  if (again) {
    let was = 1.0 / met;
    let d = r + q * was;
    let now = near_at(room, d) * length(d);
    s = select(was, now, abs(now - was) < 0.3 * was);
  } else {
    s = wall_along(room, q, r);
  }
  met = 1.0 / max(s, 1e-4);
  let faded = fract(stand.w) / 0.99;
  return vec4f(textureSampleLevel(rooms, room_sampler, r + q * s, room, level).rgb * faded, faded);
}

struct Stood {
  first: u32,
  next: u32,
  mix: f32,
}

// The stands a point of the sheet looks from: its nearest, and the next one near the middle between
// the two, where one gives way to the other.
fn stood(s: Sheet, at: vec3f) -> Stood {
  let x = clamp(dot(at, s.stand_way.xyz) + s.stand_way.w, 0.0, f32(s.stands) - 1.0);
  let i = min(u32(x), s.stands - 1u);
  let n = min(i + 1u, s.stands - 1u);
  return Stood(s.first_stand + i, s.first_stand + n, smoothstep(0.3, 0.7, x - f32(i)));
}

fn room_light(w: Stood, at: vec3f, r: vec3f, level: f32, again: bool) -> vec4f {
  var c = vec4f(0.0);
  if (w.mix < 1.0) {
    c += room_from(w.first, at, r, level, again) * (1.0 - w.mix);
  }
  if (w.mix > 0.0) {
    c += room_from(w.next, at, r, level, again) * w.mix;
  }
  return c;
}

// How far along `r`, from the pane's point `rel` at the pixel `px`, the level is met: m, kSky where it
// never is, below 0 where the level turned over this pane's plane is not drawn. It is drawn as a
// flat pane shows it; one that leans looks a little beside its own pixel, by as much as what it
// meets there is far, so the look is moved there and read again.
fn ray_ends(s: Sheet, rel: vec3f, r: vec3f, px: vec2f) -> f32 {
  let whose = u32(s.tint.w);
  var p = vec2i(px);
  if (settings.mirror_at.w < 1.0 || whose == 0u || (textureLoad(ends_whose, p, 0).r & kPlane) != whose) {
    return -1.0;
  }
  let size = vec2f(textureDimensions(ends));
  let deep = vec4f(frame.view_proj[0].w, frame.view_proj[1].w, frame.view_proj[2].w, frame.view_proj[3].w);
  let on = r - 2.0 * dot(r, s.normal.xyz) * s.normal.xyz;  // the ray, had the pane let it through
  let w0 = dot(vec4f(rel, 1.0), deep);
  let w_on = dot(on, deep.xyz);
  var t = kSky;
  for (var i = 0; i < 3; i++) {
    let z = textureLoad(ends, p, 0);
    let far = settings.mirror_at.y / max(z, 1e-7);  // along the view's middle
    if (i == 0 || w_on < 0.1) {
      t = (far / w0 - 1.0) * length(rel);
    } else {
      t = (far - w0) / w_on;
    }
    let open = z <= 0.0 || (textureLoad(ends_whose, p, 0).r & kInSky) != 0u;
    t = select(clamp(t, 0.0, kSky), kSky, open);
    let clip = frame.view_proj * vec4f(rel + on * t, 1.0);
    let to = vec2i((clip.xy / clip.w * vec2f(0.5, -0.5) + 0.5) * size);
    if (w_on < 0.1 || all(to == p) || any(to < vec2i(0)) || any(to >= vec2i(size)) ||
        (textureLoad(ends_whose, to, 0).r & kPlane) != whose) {
      break;
    }
    p = to;
  }
  return t;
}

// What the stand `k` sees the way `d`, where something `near` (1/m) is known to lie: its light, and in
// a whether the stand sees that at all. Across an edge the cube's texels hold one thing or the
// other or some of both, so there only those as near as `near` count.
fn stand_sees(k: u32, d: vec3f, near: f32, level: f32) -> vec4f {
  let room = i32(stands[k].w);
  if (level > 1.5) {
    return vec4f(textureSampleLevel(rooms, room_sampler, d, room, level).rgb, 1.0);  // too soft for edges
  }
  let four = textureGather(3, rooms, room_sampler, d, room);
  let most = max(max(four.x, four.y), max(four.z, four.w));
  let least = min(min(four.x, four.y), min(four.z, four.w));
  if (most < 1.2 * least) {
    var c = textureSampleLevel(rooms, room_sampler, d, room, 0.0);
    let there = f32(abs(c.a - near) < 0.06 * near);
    if (level > 0.0) {
      // A softened texel that reaches over the edge of something nearer has its colour in it.
      let soft = textureSampleLevel(rooms, room_sampler, d, room, level);
      c = mix(soft, c, smoothstep(1.1 * near, 1.4 * near, soft.a));
    }
    return vec4f(c.rgb, there);
  }
  let fits = max(1.0 - abs(four / near - 1.0) / 0.35, vec4f(0.0));
  let shares = gathered(d) * fits * fits;
  let sum = shares.x + shares.y + shares.z + shares.w;
  if (sum <= 0.0) {
    return vec4f(0.0);
  }
  return vec4f(dot(textureGather(0, rooms, room_sampler, d, room), shares),
               dot(textureGather(1, rooms, room_sampler, d, room), shares),
               dot(textureGather(2, rooms, room_sampler, d, room), shares), sum) / sum;
}

// The shares of the four texels a gather off the cube the way `d` returns, as a linear look mixes
// them; none is nothing, so a lone texel that counts is enough.
fn gathered(d: vec3f) -> vec4f {
  let a = abs(d);
  var st = vec2f(select(d.x, -d.x, d.z < 0.0), -d.y) / a.z;
  if (a.x >= a.y && a.x >= a.z) {
    st = vec2f(select(-d.z, d.z, d.x < 0.0), -d.y) / a.x;
  } else if (a.y >= a.z) {
    st = vec2f(d.x, select(d.z, -d.z, d.y < 0.0)) / a.y;
  }
  let f = fract((st * 0.5 + 0.5) * settings.size - 0.5);
  return max(vec4f((1.0 - f.x) * f.y, f.x * f.y, f.x * (1.0 - f.y), (1.0 - f.x) * (1.0 - f.y)),
             vec4f(0.01));
}

// What no stand sees goes on as what the stand `k` sees round the thing that hides it: rings of looks
// farther and farther out, each as soft as it is far. A softened texel holds the nearest of what it
// covers, so one no nearer than `near` has nothing of the hiding thing in it; where it has, the
// sharp room at that very point may still be clear of it (a sky seen through a small opening).
fn round_it(k: u32, d: vec3f, near: f32) -> vec3f {
  let room = i32(stands[k].w);
  let way = normalize(d);
  let side = normalize(cross(way, select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(way.y) > 0.8)));
  let up = cross(side, way);
  let texel = 1.5708 / settings.size;
  var sum = vec4f(0.0);   // what lies about as far off as the place
  var past = vec4f(0.0);  // what lies far behind it: only where nothing better is found
  var off = 3.0;
  for (var i = 0; i < 9; i++) {
    let level = clamp(log2(off * 0.15), 0.0, settings.levels);
    for (var j = 0; j < 6; j++) {
      let turn = f32(j) * 1.0472 + f32(i) * 2.4;
      let to = way + (cos(turn) * side + sin(turn) * up) * (off * texel);
      var c = textureSampleLevel(rooms, room_sampler, to, room, level);
      if (level > 0.0 && c.a > 1.3 * near) {
        c = textureSampleLevel(rooms, room_sampler, to, room, 0.0);
      }
      let clean = 1.0 - smoothstep(1.1 * near, 1.6 * near, c.a);
      let same = smoothstep(0.3 * near, 0.7 * near, c.a);
      let share = clean / (off * off * off);
      sum += vec4f(c.rgb, 1.0) * (share * same);
      past += vec4f(c.rgb, 1.0) * (share * (1.0 - same));
    }
    if (sum.w * off * off * off > 3.0) {
      break;  // what is farther out would count for little
    }
    off *= 1.7;
  }
  if (sum.w <= 0.0) {
    sum = past;
  }
  if (sum.w <= 0.0) {
    return textureSampleLevel(rooms, room_sampler, d, room, settings.levels).rgb;
  }
  return sum.rgb / sum.w;
}

// The rooms' light from where a ray that left `at` along `r` ends, `t` m on.
fn room_shown(s: Sheet, w: Stood, at: vec3f, r: vec3f, t: f32, level: f32) -> vec4f {
  let sky = t >= 0.99 * kSky;
  let end = at + r * t;
  var sum = vec4f(0.0);
  var shares = 0.0;
  var whole = -1;  // a stand with a room, for what none sees
  // The two the pane looks from here, then any other of its stands.
  for (var i = 0u; i < s.stands + 2u; i++) {
    var k = s.first_stand + i - 2u;
    var share = 1.0;
    if (i == 0u) {
      k = w.first;
      share = 1.0 - w.mix;
    } else if (i == 1u) {
      k = w.next;
      share = w.mix;
    } else if (shares > 0.0) {
      break;
    }
    if (share <= 0.0 || stands[k].w < 0.0) {
      continue;
    }
    if (whole < 0) {
      whole = i32(k);
    }
    var d = r;
    var near = 1.0 / kSky;
    if (!sky) {
      d = end - stands[k].xyz;
      near = 1.0 / length(d);
    }
    let c = stand_sees(k, d, near, level);
    if (c.a > 0.0) {
      let faded = fract(stands[k].w) / 0.99;
      sum += vec4f(c.rgb, 1.0) * (faded * share);
      shares += share;
    }
  }
  if (shares > 0.0) {
    return sum / shares;
  }
  if (whole < 0) {
    return vec4f(0.0);
  }
  let faded = fract(stands[whole].w) / 0.99;
  let d = select(end - stands[whole].xyz, r, sky);
  return vec4f(round_it(u32(whole), d, select(1.0 / length(d), 1.0 / kSky, sky)), 1.0) * faded;
}

// The room a ray from the pane's point `rel` meets; `again`: a ray beside the last one looked up.
fn room_met(s: Sheet, w: Stood, rel: vec3f, r: vec3f, px: vec2f, level: f32, again: bool) -> vec4f {
  let at = rel + frame.eye.xyz;
  let t = ray_ends(s, rel, r, px);
  if (t < 0.0) {
    return room_light(w, at, r, level, again);
  }
  met = max(t, 0.01);
  // A little softness is not worth what bleeds in from beyond an edge with it.
  return room_shown(s, w, at, r, t, max(1.5 * level - 1.0, 0.0));
}

// The room's light with whoever stands before the pane laid over it. The mirrored eye drew them where
// their image stands behind the glass, left and right swapped; the pane's lean moves the look.
fn with_figures(s: Sheet, room: vec4f, rel: vec3f, r: vec3f, depth: f32) -> vec4f {
  let m = settings.mirror;
  if (settings.mirror_at.x < 1.0 || dot(m.xyz, s.normal.xyz) < 0.999 ||
      abs(dot(s.middle.xyz, m.xyz) - m.w) > 0.02) {
    return room;
  }
  // The way the ray would go on through an open pane, and where on the screen it is a few steps on.
  let on = r - 2.0 * dot(r, s.normal.xyz) * s.normal.xyz;
  let clip = frame.view_proj * vec4f(rel + on * 2.5, 1.0);
  let uv = vec2f(0.5 - clip.x / clip.w * 0.5, 0.5 - clip.y / clip.w * 0.5);
  let size = vec2f(textureDimensions(figures));
  if (any(uv < vec2f(0.0)) || any(uv > vec2f(1.0))) {
    return room;
  }
  // Of the four texels round the point, those that stand before the wall: one that is behind it lends
  // no colour, not even at its rim. A glow holds no depth (0) and always shows.
  let at = uv * size - 0.5;
  let low = floor(at);
  let part = at - low;
  let last = vec2i(size) - 1;
  var c = vec4f(0.0);
  for (var i = 0; i < 4; i++) {
    let step = vec2i(i & 1, i >> 1);
    let texel = clamp(vec2i(low) + step, vec2i(0), last);
    let z = textureLoad(figures_depth, texel, 0);
    // Its distance past the pane along this ray, against the wall's.
    let far = (settings.mirror_at.y / max(z, 1e-7) / depth - 1.0) * length(rel);
    if (z > 0.0 && (far < 0.0 || far > met + 0.3)) {
      continue;
    }
    let side = select(1.0 - part, part, step == vec2i(1));
    c += textureLoad(figures, texel, 0) * (side.x * side.y);
  }
  let a = clamp(c.a, 0.0, 1.0);
  return vec4f(room.rgb * (1.0 - a) + c.rgb, max(room.a, a));
}

// The light a rough spot gathers from the way `d`, the room's own blur (no point of it looked for).
fn soft_from(k: u32, d: vec3f, level: f32) -> vec3f {
  let stand = stands[k];
  if (stand.w < 0.0) {
    return vec3f(0.0);
  }
  return textureSampleLevel(rooms, room_sampler, d, i32(stand.w), level).rgb * (fract(stand.w) / 0.99);
}

fn soft_light(w: Stood, d: vec3f, level: f32) -> vec3f {
  var c = vec3f(0.0);
  if (w.mix < 1.0) {
    c += soft_from(w.first, d, level) * (1.0 - w.mix);
  }
  if (w.mix > 0.0) {
    c += soft_from(w.next, d, level) * w.mix;
  }
  return c;
}

// The share one surface between air and glass (n = 1.52) mirrors of unpolarised light that meets
// it at `cosine`.
fn mirrored(cosine: f32) -> f32 {
  let c = clamp(cosine, 0.0, 1.0);
  let t = sqrt(1.0 - (1.0 - c * c) / (1.52 * 1.52));  // the cosine inside
  let s = (c - 1.52 * t) / (c + 1.52 * t);
  let p = (1.52 * c - t) / (1.52 * c + t);
  return 0.5 * (s * s + p * p);
}

struct Rim {
  free: f32,    // m to the nearest broken length of the outline
  framed: f32,  // m to the nearest length set in a wall
  out: vec2f,   // toward that broken length, in the sheet's frame
}

fn rims(s: Sheet, p: vec2f) -> Rim {
  var r = Rim(100.0, 100.0, vec2f(0.0));
  for (var i = 0u; i < s.edges; i++) {
    let e = edges[s.first_edge + i];
    let free = e.z > kFree * 0.5;
    let b = vec2f(select(e.z, e.z - kFree, free), e.w);
    let ab = b - e.xy;
    let to = e.xy + ab * clamp(dot(p - e.xy, ab) / max(dot(ab, ab), 1e-8), 0.0, 1.0) - p;
    let d = length(to);
    if (free) {
      if (d < r.free) {
        r.free = d;
        r.out = to / max(d, 1e-5);
      }
    } else {
      r.framed = min(r.framed, d);
    }
  }
  return r;
}

// What both draws need to know of the point.
struct Pane {
  v: vec3f,         // toward the eye
  cosine: f32,
  form: vec4f,
  coat: vec4f,      // premultiplied
  paint: vec3f,     // the picture's own colour there
  etched: f32,
  dirt: f32,        // the share of the pane its dust and grime cover
  bevel: f32,       // 1 at a broken rim .. 0 where the pane's face is whole
  rim: Rim,
  through: vec3f,   // what the glass itself lets through
  mirror: f32,      // the first surface's mirror
}

fn surface(in: VertexOut, s: Sheet) -> Pane {
  var o: Pane;
  o.v = normalize(-in.rel);
  o.cosine = max(dot(o.v, s.normal.xyz), 0.02);
  o.form = textureSample(form_map, picture_sampler, in.uv);
  o.coat = textureSample(coat_map, picture_sampler, in.uv);
  o.paint = o.coat.rgb;
  o.coat = vec4f(o.coat.rgb * o.coat.a, o.coat.a);
  o.mirror = min(mirrored(o.cosine) * settings.reflect, 0.96);
  o.etched = select(o.form.b, 0.0, s.normal.w == 2.0);  // a painted window's: each piece's number
  o.rim = rims(s, in.place);
  // A slab's broken face curls away over its last centimetres, unevenly.
  let chip = noise(in.place * 23.0) * 0.7 + noise(in.place * 61.0) * 0.3;
  let width = clamp(s.middle.w * 0.35, 0.006, 0.035) * (0.45 + 1.1 * chip);
  o.bevel = (1.0 - smoothstep(0.25, 1.0, o.rim.free / width)) * step(o.rim.free, 50.0);
  // Dust runs with the picture's own streaks and gathers in the frame's corners, most at its foot.
  let grain = noise(in.place * vec2f(9.0, 5.0)) * 0.6 + noise(in.place * 37.0) * 0.4;
  let foot = 1.0 + 1.2 * smoothstep(0.3, -1.0, in.place.y / max(s.up.w, 0.01));
  let corner = exp(-o.rim.framed / (0.035 * (0.5 + grain))) * (0.35 + 0.5 * grain) * foot;
  o.dirt = settings.dirt * clamp(0.018 + corner * 0.55 + o.form.a * (0.05 + 0.07 * grain), 0.0, 0.7);
  // The way through: longer the more it slants, the glass's colour deeper with it.
  let inside = sqrt(1.0 - (1.0 - o.cosine * o.cosine) / (1.52 * 1.52));
  let path = (0.35 + 0.65 * clamp(s.middle.w / 0.2, 0.05, 1.0)) / inside;
  o.through = pow(s.tint.rgb, vec3f(path));
  return o;
}

// The share of what lies behind that the pane lets by.
fn passes(o: Pane, s: Sheet) -> vec3f {
  if (s.normal.w == 2.0) {
    // Glass painted on a wall: the picture stays, a little darker for what the pane turns away.
    return vec3f(1.0 - o.form.a * min(0.12 + o.mirror, 0.9));
  }
  let bare = (1.0 - o.coat.a) * (1.0 - o.etched * kGround) * (1.0 - o.dirt);
  let slab = o.through * (1.0 - o.mirror) * (1.0 - o.mirror) / (1.0 - o.mirror * o.mirror);
  if (s.normal.w == 1.0) {
    return slab * 0.22;
  }
  return slab * bare * (1.0 - 0.8 * o.bevel);
}

@fragment
fn fs_through(in: VertexOut) -> @location(0) vec4f {
  let s = sheets[in.sheet];
  return vec4f(passes(surface(in, s), s), 1.0);
}

struct LightOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_light(in: VertexOut) -> LightOut {
  let s = sheets[in.sheet];
  let o = surface(in, s);
  let n0 = s.normal.xyz;
  let at = in.rel + frame.eye.xyz;
  let far = length(in.rel);
  let through = passes(o, s);
  let w = stood(s, at);
  let painted = s.normal.w == 2.0;
  let seed = s.u_way.w;

  // The surface's lean: its waves, what is carved in it, and the broken rim's curl.
  let carved = (o.form.rg - 0.5) * 2.0 * kSteepest;
  let waves = waver(in.place, seed) * settings.waver;
  var lean = -(carved.x * s.u_way.xyz + carved.y * s.v_way.xyz);
  lean += waves.x * s.across.xyz + waves.y * s.up.xyz;
  let shard = vec2f(noise(in.place * 41.0 + 7.0), noise(in.place * 41.0 + 91.0)) - 0.5;
  let curl = o.bevel * (o.rim.out * 0.9 + shard * 1.1);
  lean += curl.x * s.across.xyz + curl.y * s.up.xyz;
  if (s.normal.w == 1.0) {
    // A slab's broken side: shells and ridges, no flat of it larger than a thumb.
    let g = in.place * vec2f(17.0, 17.0);
    let shells = vec2f(noise(g + 3.0), noise(g + 47.0)) + 0.5 * vec2f(noise(g * 2.7), noise(g * 2.7 + 19.0)) - 0.75;
    lean += (shells.x * s.across.xyz + shells.y * s.up.xyz) * 0.9;
  }
  let n = normalize(n0 + lean);

  // THE MIRROR. The far surface's image is the same room looked at from beside the first one's, by
  // the slab's thickness and the slant: the doubled lamp every thick window shows.
  let texel = settings.pixel * settings.size * 0.6366;  // cube texels a pixel's turn covers
  let slope_px = length(fwidth(n)) * settings.size * 0.6366;
  let level = clamp(log2(max(max(texel, slope_px), 1.0)) + o.dirt * 2.0, 0.0, settings.levels);
  var r = reflect(-o.v, n);
  r = normalize(r + n0 * max(0.03 - dot(r, n0), 0.0));  // never back through the pane
  let axis = dot(vec4f(in.rel, 1.0), vec4f(frame.view_proj[0].w, frame.view_proj[1].w,
                                            frame.view_proj[2].w, frame.view_proj[3].w));
  let first = with_figures(s, room_met(s, w, in.rel, r, in.position.xy, level, false), in.rel, r, axis);
  // Inside a broken rim the light turns back whole, so its facets flash where the pane's face is clear.
  let glancing = max(min(mirrored(max(dot(o.v, n), 0.02)) * settings.reflect, 0.96),
                     0.55 * max(o.bevel, step(0.5, s.normal.w) * step(s.normal.w, 1.5)));
  let polish = (1.0 - o.etched) * (1.0 - o.dirt);
  var light = first.rgb * glancing * polish;
  var shown = glancing * polish * first.a;
  let second = glancing * (1.0 - glancing) * (1.0 - glancing);
  if (!painted) {
    let along = -o.v + n0 * o.cosine;  // the slant, over the pane
    let inside = sqrt(1.0 - (1.0 - o.cosine * o.cosine) / (1.52 * 1.52));
    let shift = along * (2.0 * s.middle.w / (1.52 * inside));
    // Drawn in one, the two faces wave nearly together: the second image lies close beside the first.
    let own = (waver(in.place * 1.13 + 5.0, seed + 0.37).x * settings.waver - waves.x) * 0.35;
    let both = waves.x * s.across.xyz + waves.y * s.up.xyz;
    let n2 = normalize(n0 + both + own * s.across.xyz + (lean - both) * 0.35);
    var r2 = reflect(-o.v, n2);
    r2 = normalize(r2 + n0 * max(0.03 - dot(r2, n0), 0.0));
    let back = with_figures(s, room_met(s, w, in.rel + shift, r2, in.position.xy, level + 0.5, true),
                            in.rel + shift, r2, axis);
    let clear = polish * (1.0 - o.coat.a);
    light += back.rgb * second * clear * o.through * o.through;
    shown += second * clear * back.a;
  }

  // WHAT SCATTERS: ground glass glows with what lies behind it and shines a little with what lies
  // before; paint and dust are lit by the room they face.
  let top = settings.levels;
  let turned = lean - dot(lean, n0) * n0;
  let front = soft_light(w, normalize(n0 + turned * (1.0 - 0.25 * o.etched)), max(top - 0.6 * o.etched, 0.0));
  if (painted) {
    // Each leaded piece takes the room at its own angle; the wall under it is the picture's.
    light += soft_light(w, r, max(top - 2.5, 0.0)) * (0.12 + glancing);
    light *= o.form.a;
    shown *= o.form.a;
    // LIT FROM BEHIND: day or a hall's lamps come through each piece in its deepened colour, one piece
    // more than the next, thinner in its middle than at its leads, stirring in the glass's waves.
    let piece = o.form.b;
    let thin = 1.0 - 0.7 * smoothstep(0.02, 0.35, length(carved));
    let deep = o.paint * mix(vec3f(1.0), o.paint / max(max(o.paint.r, max(o.paint.g, o.paint.b)), 1e-3), 0.6);
    let stir = 1.0 + 0.25 * clamp(dot(waves, vec2f(1.0, 0.7)) + dot(o.v, s.across.xyz) * (piece - 0.5), -1.0, 1.0);
    light += deep * (settings.mirror_at.z * white_luminance() * o.form.a * thin * stir * (0.7 + 0.6 * piece));
  } else {
    let behind = soft_light(w, normalize(-o.v + turned * 0.65), max(top - 1.0 - 1.8 * o.etched, 0.0));
    let ground = behind * o.through * 1.05 + front * 0.36 +
                 0.10 * vec3f(dot(front + behind, vec3f(0.2126, 0.7152, 0.0722)));  // the milk of it
    let lit = 1.0 - o.coat.a;
    light += ground * o.etched * kGround * lit * (1.0 - o.dirt);
    light += o.coat.rgb * (front * 0.95 + behind * 0.12) * (1.0 - o.dirt);
    light += vec3f(0.30, 0.27, 0.22) * (front * 0.7 + behind * 0.45) * o.dirt * lit;
    if (s.normal.w == 1.0) {
      // Light that entered by the faces leaves by the broken side, greened by all it went through.
      let green = pow(s.tint.rgb * vec3f(0.80, 0.97, 0.90), vec3f(2.4));
      let inner = soft_light(w, normalize(refract(-o.v, n, 0.66)), max(top - 3.0, 0.0));
      light += (inner * 1.6 + front * 0.35) * green;
    } else {
      let green = s.tint.rgb * vec3f(0.84, 0.98, 0.92);
      let inner = soft_light(w, normalize(refract(-o.v, n, 0.66) + n0 * 0.05), max(top - 3.0, 0.0));
      light += (inner * 1.5 + front * 0.4) * green * o.bevel * lit;
    }
  }

  // THE LAMPS' GLINTS: a shot's flash or a rocket seen in the pane, for what no kept room holds.
  for (var i = 0; i < i32(settings.lamps); i++) {
    let l = lamps[i].at.xyz - at;
    let d2 = dot(l, l);
    let size = lamps[i].at.w;
    if (dot(l, n0) <= 0.0) {
      continue;
    }
    let miss = 1.0 - dot(normalize(l), r);
    let wide = size * size / (2.0 * d2) + 2e-5;
    let seen = exp(-miss / wide) + 0.012 * exp(-miss / (wide * 40.0 + 0.002));
    let e = lamps[i].light.rgb * select(1.0, PI * white_luminance(), lamps[i].light.w > 0.5);
    light += e * (lamps[i].image.x * seen * (glancing + second) * polish / (size * size));
    light += e * (dot(normalize(l), n0) / (PI * max(d2, 0.02))) *
             (o.etched * 0.4 + o.dirt * 0.25);
  }

  let gone = 1.0 - dot(through, vec3f(0.2126, 0.7152, 0.0722));
  let fogged = local_fog_over(vec4f(light, gone), in.position.xy * frame.size.zw, far);
  var out: LightOut;
  out.colour = vec4f(fogged.rgb, 0.0);
  // What the pane mirrors moves apart from the pane: the frames gathered over time let go of it.
  out.motion = vec4f(0.0, 0.0, clamp(shown * 0.8, 0.0, 0.5), 0.0);
  return out;
}
