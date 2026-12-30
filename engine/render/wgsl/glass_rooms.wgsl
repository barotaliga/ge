// THE ROOMS A PANE MIRRORS (render/glass.hpp), for every sheet that stands in a level: a window's glass
// (glass.wgsl) and a teleporter's standing water (portal_water.wgsl).
//
// THE MIRRORED ROOM comes from cubes that stand inside the panes (render/room_probe.hpp, still
// rooms). A ray that leaves the pane starts a step or two off the cube's own centre, so what it meets
// must be known. The level turned over the pane's plane says it (`ray_ends`, glass_shape.wgsl): the
// cube then only gives the light of that one place, from a stand that sees it (`room_shown`), and an
// edge of the room lies where it does in a true mirror. Where the level is not turned over a pane (a
// slab's rim, a pane past the few a frame has the level for) the ray's end is guessed from the cube
// in a few steps (`wall_near`): right on a flat wall, loose at its edges.
//
// ge:summary The rooms a pane or a portal's water mirrors: the kept cubes, the figures, soft light
// ge:keywords render glass portal mirror room cube room_met with_figures soft_light stand sheet
// ge:skill render
// ge:test tests/render_glass_test.cpp
#include "render/wgsl/frame.wgsl"

struct Sheet {
  middle: vec4f,  // world m; w: how thick, m
  normal: vec4f,  // toward who sees it; w: 0 a pane, 1 a slab's rim, 2 a painted window, 3 a portal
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
  image: vec4f,  // x: the share of `light` its image in the pane shines with; yz: its cone's inner and
                 // outer cosines (outer -1: every way); w: 1 / its reach (0: no end)
  aim: vec4f,    // the way it shines, unit; w: its core's square, m^2
}

// The share of a lamp's light that goes a place's way, `l` from there to the lamp: its cone and reach.
fn lamp_goes(lamp: Lamp, l: vec3f) -> f32 {
  let d2 = dot(l, l);
  let q2 = d2 * lamp.image.w * lamp.image.w;
  let near = max(1.0 - q2 * q2, 0.0);
  if (lamp.image.z <= -1.0) {
    return near * near;
  }
  let along = -dot(l, lamp.aim.xyz) / max(sqrt(d2), 1e-4);
  let x = saturate((along - lamp.image.z) / max(lamp.image.y - lamp.image.z, 1e-4));
  return near * near * x * x * (3.0 - 2.0 * x);
}

// What of it lights a face turned to it there, 1/m^2 (render/glass.hpp's glass_lamp_lights).
fn lamp_lights(lamp: Lamp, l: vec3f, least: f32) -> f32 {
  return lamp_goes(lamp, l) / (max(dot(l, l), least) + lamp.aim.w);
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

const kPlane = 0x7fu;  // `ends_whose`: whose plane (glass_shape.cpp)
const kInSky = 0x80u;  // and that the mirrored way ends on a face of sky
const kSky = 2000.0;  // m: how far off a kept room holds its sky (room_probe_keep.wgsl)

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

// Where the ray from `q` (off the stand) along `r` meets the kept room, as 1 / its way there, from a
// first guess `s`. The ray's point lies the way r + s q from the stand; what the cube shows there says
// how far along the ray that is, and so again.
fn wall_near(room: i32, q: vec3f, r: vec3f, guess: f32, steps: i32) -> f32 {
  var s = guess;
  for (var i = 0; i < steps; i++) {
    let d = r + q * s;
    s = min(near_at(room, d) * length(d), 8.0);
  }
  return s;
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
    let now = wall_near(room, q, r, was, 1);
    s = select(was, now, abs(now - was) < 0.3 * was);
  } else {
    s = wall_near(room, q, r, 0.0, 4);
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
    for (var j = 0; j < 10; j++) {
      let turn = f32(j) * 0.62832 + f32(i) * 2.4;
      let to = way + (cos(turn) * side + sin(turn) * up) * (off * texel);
      var c = textureSampleLevel(rooms, room_sampler, to, room, level);
      if (level > 0.0 && c.a > 1.3 * near) {
        c = textureSampleLevel(rooms, room_sampler, to, room, 0.0);
      }
      let clean = 1.0 - smoothstep(1.1 * near, 1.6 * near, c.a);
      let same = smoothstep(0.3 * near, 0.7 * near, c.a);
      let share = clean / (off * off);
      sum += vec4f(c.rgb, 1.0) * (share * same);
      past += vec4f(c.rgb, 1.0) * (share * (1.0 - same));
    }
    if (sum.w * off * off > 24.0) {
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
