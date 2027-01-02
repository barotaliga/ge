// SPRITES INTO A PALETTE FRAME (render/palette_frame.hpp): a sprite's own palette numbers, recoloured
// by its table and darkened through the light table's row its light and its distance take. Whole or
// not there, never smoothed. A shadow is the number behind it, a little off, through one dark row.
#include "render/wgsl/palette_light.wgsl"
#include "render/wgsl/sprite_quad.wgsl"

@group(0) @binding(2) var under: texture_2d<u32>;  // the numbers' copy a shadow reads

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) uv: vec2f,
  @location(1) @interpolate(flat) sprite: u32,
  @location(2) @interpolate(flat) away: f32,  // the sprite's distance along the way the eye looks
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) -> VertexOut {
  let s = sprites[k];
  let c = sprite_corner(s, vid);
  var out: VertexOut;
  out.uv = c.uv;
  out.sprite = k;
  if ((s.info.w & STAGE) != 0u) {
    out.position = vec4f(c.clip, 0.5, 1.0);
    out.away = 0.0;
  } else {
    out.position = pv.view_proj * vec4f(s.centre.xyz + c.along, 1.0);
    out.away = dot(s.centre.xyz, pv.look.xyz);
  }
  return out;
}

fn texel_at(uv: vec2f, picture: u32) -> vec4f {
  let r = atlas_rect(picture);
  let at = clamp(vec2i(floor(uv * r.size)), vec2i(0), vec2i(r.size) - 1);
  return textureLoad(atlas, r.lo + at, r.page, 0);
}

@fragment
fn fs_number(in: VertexOut) -> @location(0) u32 {
  let s = sprites[in.sprite];
  let t = texel_at(in.uv, s.info.x);
  if (t.a * s.colour.a < 0.5) {
    discard;
  }
  let n = recoloured(number_of(t), s.numbers.x);
  return seen_number(n, s.numbers.y, s.numbers.z, s.numbers.w, in.away);
}

@fragment
fn fs_shadow(in: VertexOut) -> @location(0) u32 {
  let s = sprites[in.sprite];
  if (texel_at(in.uv, s.info.x).a * s.colour.a < 0.5) {
    discard;
  }
  let last = vec2f(textureDimensions(under)) - 1.0;
  let px = floor(in.position.xy) + shadow_offset(in.position.xy, s.info.w);
  return lit_number(shadow.row.x, textureLoad(under, vec2i(clamp(px, vec2f(0.0), last)), 0).r);
}
