// The living light's records as the GPU holds them (render/relight.cpp writes them), shared by the
// world's shader (relight.wgsl) and the compute passes (relight_guests.wgsl, relight_bounce.wgsl).
//
// ge:summary The living light's GPU records: lamps, figures' shades and light, the frame's block
// ge:keywords relight wgsl types RelightLamp RelightShade RelightBody RelightInfo
// ge:skill render
const kRelightPoint = 0u;
const kRelightSpot = 1u;
const kRelightSun = 2u;
const kRelightTileWords = 16u;
const kRelightPageShift = 8u;  // render/relight.cpp's kPageRow and kRestRow: pages a row, 1 << these
const kRelightRestShift = 9u;
const kRelightWaySide = 16u;  // render/relight_ways.hpp
const kRelightLent = 0x80000000u;  // relight/field.hpp: on a tile named where no face covers
const kRelightOpenMost = 1.6;  // relight/field.hpp: what a rest point's openness is over

struct RelightLamp {
  pos: vec3f,
  near2: f32,  // the near limit squared: 1 / (d^2 + near2)
  colour: vec3f,  // now: its level in it
  inv_reach: f32,  // 0: never fades
  dir: vec3f,
  kind: u32,
  radius: f32,
  cone0: f32,
  cone1: f32,
  // What moves before it, 0 nothing. The figures: the first of `shades`, its square of ways + 1 << 8.
  // The doors: where its square of ways begins, in 512 words past the first << 16 (relight_door_ways.hpp).
  shades: u32,
}

// The ball a lamp glows as, m: a quarter of its near limit. A spot's near limit says how its light
// falls, not how big it is, so it glows as its own radius.
fn relight_glow(l: RelightLamp) -> f32 {
  return select(select(l.radius, 0.0, l.kind == kRelightSun), sqrt(l.near2) * 0.25,
                l.kind == kRelightPoint);
}

// How far a face is turned to a lamp `dist` m away and `off` m along its normal, below 0 when it
// faces away: relight/field.hpp's lamp_turn, where the glow is told of.
fn relight_facing(l: RelightLamp, off: f32, dist: f32) -> f32 {
  let glow = relight_glow(l);
  return (off + glow) / (dist + glow);
}

// The share of a spot's light that goes its way, `w` the way back to it: full inside the first of its
// cones, none outside the second, 1 for every other lamp.
fn relight_cone(l: RelightLamp, w: vec3f) -> f32 {
  if (l.kind != kRelightSpot) {
    return 1.0;
  }
  let x = saturate((-dot(w, l.dir) - l.cone1) / max(l.cone0 - l.cone1, 1e-6));
  return x * x * (3.0 - 2.0 * x);
}

// A figure seen from a lamp: a cone round it, its depth in a tile of the shade atlas.
struct RelightShade {
  axis: vec4f,   // xyz from the lamp to the figure's middle (unit); w the tangent of half the cone
  range: vec4f,  // x, y the figure's near and far side along the axis, m; z, w the flame's sway, x, y
  place: vec4f,  // xy its tile's corner, z its side (the atlas's shares), w its strength
  across: vec4f,  // xyz the tile's x in the world (unit); its y is the axis x this; w the sway's z
}

// The light on a figure (relight/body.hpp): the lamps that reach it and how much of each its feet,
// middle and head see, and the room's light on a face turned each of six ways.
struct RelightBody {
  lamps: vec4u,  // into the still lamps, then the guests; 0xffff none
  seen: vec4u,   // a lamp each: feet, middle, head, 8 bits a share
  place: vec4f,  // x its middle's height (m, the world's), y one over its half height, z the gain,
                 // w 1 when no figure's shadow falls on it (RelightFigure::shaded)
  cube: array<vec4f, 6>,  // irradiance toward +x -x +y -y +z -z
}

struct RelightInfo {
  counts: vec4u,   // tiles, nodes, the tiles' first word in the book, the guest
                   // pages' first in the live buffer
  rows: vec4u,     // x 1 when the tiles send past their gain (relight/field.hpp's sent_held), y spare, 1 when the bounce is live, 1 when a tile has guests
  info: vec4u,     // x the nodes' first word in the live buffer, y jobs, z lamps, w the first
                   // figures' ways in the live buffer (relight_ways.hpp), the
                   // doors' behind them
  sizes_a: vec4f,  // one over the pages' atlas (w, h), one over the rest's
  sizes_b: vec4f,  // x one over the guest pages' width, y the shade atlas's side, zw one over it
  sizes_c: vec4f,  // x the guest atlas's width over its height, y the lattice's spacing (m), z `bright`,
                   // w `dark`
  guests: array<RelightLamp, 16>,
  shades: array<RelightShade, 64>,
  bodies: array<RelightBody, 64>,
  doors: array<array<vec4f, 2>, 255>,  // a box that lets no light by: its low and high corner, m
}
