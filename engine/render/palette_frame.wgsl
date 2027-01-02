// A PALETTE FRAME'S SURFACES (render/palette_frame.hpp): flat faces of palette numbers, a texel at a
// time with no smoothing, each pixel through the light table's row its surface's light and its own
// distance take; the holes cut out.
#include "render/wgsl/palette_light.wgsl"
#include "render/wgsl/sprite_quad.wgsl"

struct Vertex {
  x: f32,
  y: f32,
  z: f32,  // world, m
  u: f32,
  v: f32,  // texels, v down; the picture repeats
  surface: u32,
}
struct Surface {
  picture: u32,
  table: u32,
  rule: u32,
  light: u32,
  shift: vec2f,  // texels added to u and v
  row: u32,      // + 1; 0: by the rule
  pad: u32,
}
@group(2) @binding(0) var<storage, read> vertices: array<Vertex>;
@group(2) @binding(1) var<storage, read> surfaces: array<Surface>;

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) uv: vec2f,
  @location(1) away: f32,
  @location(2) @interpolate(flat) surface: u32,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VertexOut {
  let p = vertices[i];
  let rel = vec3f(p.x, p.y, p.z) - pv.eye.xyz;
  var out: VertexOut;
  out.position = pv.view_proj * vec4f(rel, 1.0);
  out.away = dot(rel, pv.look.xyz);
  out.uv = vec2f(p.u, p.v) + surfaces[p.surface].shift;
  out.surface = p.surface;
  return out;
}

@fragment
fn fs_main(in: VertexOut) -> @location(0) u32 {
  let s = surfaces[in.surface];
  let r = atlas_rect(s.picture);
  // Repeated both ways, below 0 too.
  let at = vec2i(floor(in.uv - floor(in.uv / r.size) * r.size));
  let t = textureLoad(atlas, r.lo + clamp(at, vec2i(0), vec2i(r.size) - 1), r.page, 0);
  if (t.a < 0.5) {
    discard;
  }
  return seen_number(recoloured(number_of(t), s.table), s.rule, s.light, s.row, in.away);
}
