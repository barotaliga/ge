// THE SHADE ON THE GROUND UNDER A FIGURE (kits/brush/app/ground_shades.hpp): a box round each
// figure and the ground by it. A pixel in it is a point of what was drawn there, off the depth; of
// the light that comes down to it, the body keeps off what its lowest surface over that point's
// surroundings covers: a patch dA, h over the point and d beside it, takes h^2 dA / (pi (h^2 +
// d^2)^2) of it. The patches are drawn as light from an even sky falls through a sheet kStands
// over the ground, so where the body stands each counts alike and few do.
//
// What the body keeps off so is the light that comes from all round. A lamp, a torch, the sun, a
// rocket or a gun's flash is one place: its light reaches the floor from the side and washes the
// shade out, and where the body stands before it the shadow it throws is there already. So the
// shade is weighed by how much of the light at each point comes from all round (`round_share`).
//
// ge:summary Ground shades: the light a figure keeps off the ground by it, off its tile from below
// ge:keywords ground-shade contact-shadow ambient-occlusion form-factor shade-atlas decal-box r_ao
// ge:keywords direct-light lamp torch rocket flash room-light washed-out round_share fs_shade
// ge:skill brush render

#include "render/wgsl/frame.wgsl"
#include "render/wgsl/surface.wgsl"
#include "render/wgsl/relight.wgsl"
#include "render/wgsl/relight_body.wgsl"

struct Shade {
  at: vec4f,    // the round's middle, world m, and the round
  tile: vec4f,  // its tile's corner and side, 0..1 of the atlas, and how much of the shade shows
  // x: its lowest point over the round's middle, m (under 0); y: its number among the living
  // light's figures, -1 when its light is not known; z: the moving lights within its round, a bit
  // each, which its light leaves out.
  foot: vec4f,
}
struct Shades {
  how: vec4f,  // the strength, how far beside a body the ground still loses light (m)
  list: array<Shade, 16>,
}

@group(1) @binding(0) var<uniform> ground: Shades;
@group(1) @binding(1) var from_below: texture_depth_2d;
@group(1) @binding(2) var depth_tex: texture_depth_2d;

// What stands on the ground stands this tall over it at least, m: a sole on the floor is the
// bottom of a leg, whose sides take the light from the ground beside it as a cover that high does.
const kStands = 0.32;
// A sole this far under the floor it stands on still stands on it, m.
const kSunk = 0.07;
// The floor by a body loses more than the open sky's light: what reaches it at all comes low, past
// the body's sides, off walls and lamps that are not all round. The share left, to this power, is
// as dark as the eye expects where a foot meets a floor.
const kDeep = 8.0;
// Less than this of its light kept off is no shade, but the grain of a few far patches.
const kFaint = 0.045;
// How high over its soles a surface may lie and still be shaded, m.
const kLid = 0.6;
const kGolden = 2.39996323;

struct Out {
  @builtin(position) clip: vec4f,
  @location(0) @interpolate(flat) which: u32,
}

// The box's corner `i` of 36, -1..1 a way, each face's turn seen from outside.
fn corner_of(i: u32) -> vec3f {
  let face = i / 6u;
  var on = array<vec2f, 6>(vec2f(-1, -1), vec2f(1, -1), vec2f(1, 1), vec2f(-1, -1), vec2f(1, 1),
                           vec2f(-1, 1));
  let q = on[i % 6u];
  let side = select(-1.0, 1.0, (face & 1u) == 1u);
  let p = vec3f(q.x * side, q.y, side);
  switch face / 2u {
    case 0u: { return p; }
    case 1u: { return p.zxy; }
    default: { return p.yzx; }
  }
}

@vertex
fn vs_shade(@builtin(vertex_index) i: u32, @builtin(instance_index) which: u32) -> Out {
  let s = ground.list[which];
  // From a little over its soles down to a reach under them.
  let across = s.at.w + ground.how.y;
  let mid = s.at.xyz + vec3f(0.0, s.foot.x + 0.5 * (kLid - ground.how.y), 0.0);
  let box = vec3f(across, 0.5 * (kLid + ground.how.y), across);
  var o: Out;
  o.clip = frame.view_proj * vec4f(mid + corner_of(i) * box - frame.eye.xyz, 1.0);
  o.which = which;
  return o;
}

struct Kept {
  @location(0) share: vec4f,   // the share of each colour kept off
  @location(1) motion: vec4f,  // not written: the ground's own stays
}

// A pixel's noise, 0..1: from frame to frame another where the picture is smoothed over a few (its
// samples are jittered then).
fn turn_of(px: vec2f, smoothed: bool) -> f32 {
  let later = select(0.0, frame.time.y % 64.0, smoothed);
  return fract(52.9829189 * fract(dot(floor(px), vec2f(0.06711056, 0.00583715))) +
               0.61803399 * later);
}

// What was drawn at a pixel, from the round's middle; w 0 where nothing was.
fn seen_at(px: vec2f, s: Shade) -> vec4f {
  let depth = textureLoad(depth_tex, vec2i(px), 0);
  let uv = px * frame.size.zw;
  let seen = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, depth, 1.0);
  return vec4f(seen.xyz / seen.w + frame.eye.xyz - s.at.xyz, select(1.0, 0.0, depth <= 0.0));
}

// The share of the even light from above that body `s` keeps off the ground at `p`; 0 past its reach.
fn kept_off(s: Shade, p: vec3f, turn: f32, patches: u32) -> f32 {
  let round = s.at.w;
  let reach = ground.how.y;
  if p.y > s.foot.x + kLid || p.y < s.foot.x - reach || dot(p.xz, p.xz) > (round + reach) * (round + reach) {
    return 0.0;
  }
  let sheet = kStands * kStands;
  let reached = reach * reach / (reach * reach + sheet);  // the sheet's light within the reach
  let side = s.tile.z * f32(textureDimensions(from_below).x);
  let corner = s.tile.xy * f32(textureDimensions(from_below).x);
  var kept = 0.0;
  for (var i = 0u; i < patches; i++) {
    let share = (f32(i) + 0.5) / f32(patches) * reached;
    let d2 = sheet * share / (1.0 - share);
    let way = (f32(i) + turn) * kGolden + turn * 6.2831853;
    let at = (p.xz + sqrt(d2) * vec2f(cos(way), sin(way))) / round;
    if any(abs(at) >= vec2f(1.0)) { continue; }
    let texel = vec2i(corner + vec2f(0.5 + 0.5 * at.x, 0.5 - 0.5 * at.y) * side);
    let low = textureLoad(from_below, texel, 0);
    if low >= 1.0 { continue; }
    let over = low * 2.0 * round - round - p.y;
    let h2 = max(over, kStands) * max(over, kStands);
    let fall = (d2 + sheet) / (h2 + d2);
    kept += smoothstep(-kSunk, -0.3 * kSunk, over) * fall * fall * h2 / sheet;
  }
  kept *= reached / f32(patches);
  // What is higher than its soles is a step beside it, or its own legs where they are drawn
  // already: less and less of it.
  kept *= 1.0 - smoothstep(0.2 * kLid, kLid, p.y - s.foot.x);
  let shade = 1.0 - pow(1.0 - clamp(kept - kFaint, 0.0, 1.0), kDeep);
  return shade * ground.how.x * s.tile.w;
}

// How much of the light on the ground at `at` (world m) comes from all round, a colour each: the
// rest is the lamps' there, less what the figures keep of it. As the light is known at the feet of
// figure `k`, with the moving lights `own` by him.
fn round_share(k: u32, own: u32, at: vec3f, turn: f32) -> vec3f {
  let up = vec3f(0.0, 1.0, 0.0);
  let floor_of = matte(vec3f(1.0));
  let b = relight.bodies[k];
  var lamps: RelightSum;  // none
  var near = own;
  for (var i = 0u; i < 4u; i++) {
    let who = b.lamps[i];
    if who == 0xffffu { continue; }
    var seen = unpack4x8unorm(b.seen[i]).x;
    var l: RelightLamp;
    if who < relight.info.z {
      l = relight_lamps[who];
      seen *= b.place.z;
    } else {
      let g = (who - relight.info.z) & 15u;
      near &= ~(1u << g);
      l = relight.guests[g];
    }
    if seen > 0.004 { relight_lamp(&lamps, l, seen, floor_of, at, up, vec3f(), up, up, turn); }
  }
  for (; near != 0u; near &= near - 1u) {
    relight_lamp(&lamps, relight.guests[firstTrailingBit(near)], 1.0, floor_of, at, up, vec3f(), up,
                 up, turn);
  }
  let room = relight_room(b, up) + 1e-5;
  return room / (room + lamps.diffuse);
}

@fragment
fn fs_shade(in: Out) -> Kept {
  let s = ground.list[in.which];
  let p = seen_at(in.clip.xy, s);
  if p.w == 0.0 { discard; }
  let smoothed = any(frame.jitter != vec4f(0.0));
  let turn = turn_of(in.clip.xy, smoothed);
  let kept = kept_off(s, p.xyz, turn, select(24u, 16u, smoothed));
  if kept <= 0.0 { discard; }
  var share = vec3f(1.0);
  if s.foot.y >= 0.0 { share = round_share(u32(s.foot.y), u32(s.foot.z), p.xyz + s.at.xyz, turn); }
  return Kept(vec4f(kept * share, 0.0), vec4f(0.0));
}
