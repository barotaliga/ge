// THE SPRITES' SHARED HALF (render/sprites.hpp): their buffers, the corners of a sprite's quad, the
// atlas's rectangles and the numbers' recolouring. render/sprites.wgsl draws them into the lit
// picture, render/sprites_numbers.wgsl into a palette frame.

struct Sprite {
  centre: vec4f,  // camera-relative position, m
  last: vec4f,    // the frame before's, relative to this frame's eye
  right: vec4f,   // unit
  up: vec4f,      // unit
  extent: vec4f,  // the quad along right (left, right) and up (bottom, top), m
  colour: vec4f,  // linear rgb times the texels; a: the opacity
  light: vec4f,   // glow, outdoor
  ambient: vec4f,
  info: vec4u,    // frame, blend (0 cutout, 1 over, 2 add, 3 painted, 4 shadow), 1 if smooth, the
                  // flags: 1 hazed, 2 mirrored, 4 before the eye, and a shadow's start above 8 bits
  numbers: vec4u, // for palette numbers: the recolouring table, the rule, the light, the row + 1
}
const HAZED = 1u;
const MIRRORED = 2u;
const STAGE = 4u;  // centre and extent in clip units, `last` the way the eye looks

// The shadow look (SpriteShadow): `looks` squares of `pixel` px a pixel's picture is read away.
struct ShadowLook {
  count: u32,
  column_step: u32,
  row_step: u32,
  pixel: f32,
  keep: vec4f,
  row: vec4u,  // the light table's row a palette frame's shadow is drawn through
  looks: array<vec2i>,
}

// x, y, w, h + page * 65536 + 2^31 when its texels are palette numbers
@group(1) @binding(0) var<storage, read> rects: array<vec4u>;
@group(1) @binding(1) var<storage, read> sprites: array<Sprite>;
@group(1) @binding(2) var atlas: texture_2d_array<f32>;
@group(1) @binding(3) var behind: texture_2d<f32>;  // the picture under a shadow
@group(1) @binding(4) var<storage, read> shadow: ShadowLook;
// The palette the lit picture colours numbers by (256 of them), then the recolouring tables,
// 64 words each, the first the identity.
@group(1) @binding(5) var<storage, read> colours: array<u32>;

struct AtlasRect {
  lo: vec2i,
  size: vec2f,
  page: u32,
  numbers: bool,
}
fn atlas_rect(picture: u32) -> AtlasRect {
  let r = rects[picture];
  return AtlasRect(vec2i(r.xy), vec2f(f32(r.z), f32(r.w & 0xFFFFu)), (r.w >> 16u) & 0x7FFFu,
                   (r.w >> 31u) != 0u);
}

// A palette number through recolouring table `table`.
fn recoloured(number: u32, table: u32) -> u32 {
  return (colours[256u + table * 64u + (number >> 2u)] >> ((number & 3u) * 8u)) & 0xFFu;
}
fn number_of(texel: vec4f) -> u32 {
  return u32(texel.r * 255.0 + 0.5);
}

struct Corner {
  along: vec3f,  // from the sprite's place, m
  clip: vec2f,   // a stage's: its clip position
  uv: vec2f,     // 0..1 across the frame, v down
}
// Two triangles: 0 1 2, 0 2 3 over the corners bottom-left, top-left, top-right, bottom-right.
fn sprite_corner(s: Sprite, vid: u32) -> Corner {
  let corner = array<u32, 6>(0u, 1u, 2u, 0u, 2u, 3u)[vid];
  let fx = select(0.0, 1.0, corner == 2u || corner == 3u);
  let fy = select(0.0, 1.0, corner == 1u || corner == 2u);
  let at = vec2f(mix(s.extent.x, s.extent.y, fx), mix(s.extent.z, s.extent.w, fy));
  let u = select(fx, 1.0 - fx, (s.info.w & MIRRORED) != 0u);
  return Corner(at.x * s.right.xyz + at.y * s.up.xyz, s.centre.xy + at, vec2f(u, 1.0 - fy));
}

// How far off a shadow's pixel looks, px.
fn shadow_offset(px: vec2f, info: u32) -> vec2f {
  let square = vec2u(px / shadow.pixel);
  let at = square.x * shadow.column_step + square.y * shadow.row_step + (info >> 8u);
  return vec2f(shadow.looks[at % shadow.count]) * shadow.pixel;
}
