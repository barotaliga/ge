// THE SHADOWS BODIES CAST ON THE CLASSIC PICTURE (kits/brush/app/cast_shadows.hpp): a side of a
// shadow swept from its edge and counted, then the pixels that count dimmed.
//
// ge:summary Cast shadows: a side swept from an edge and counted, the counted pixels dimmed
// ge:keywords cast-shadows stencil-shadow shadow-volume silhouette count dim
// ge:skill brush render

struct Cast {
  clip: mat4x4f,  // map units to clip space
  keep: vec4f,    // drawn where a point's dot with it, less its fourth, is not negative
  dim: vec4f,     // x: what a pixel in shadow keeps
}

@group(0) @binding(0) var<uniform> thrown: Cast;
@group(1) @binding(0) var counted: texture_2d<f32>;

struct SideOut {
  @builtin(position) clip: vec4f,
  @location(0) kept: f32,
}

@vertex
fn vs_side(@builtin(vertex_index) corner: u32, @location(0) start: vec3f, @location(1) end: vec3f,
           @location(2) sweep: vec3f) -> SideOut {
  // Two triangles over start, start swept, end, end swept: bit i of the masks is corner i's.
  let at_end = ((0x2cu >> corner) & 1u) == 1u;
  let swept = ((0x32u >> corner) & 1u) == 1u;
  let at = select(start, end, at_end) + select(vec3f(0.0), sweep, swept);
  var o: SideOut;
  o.clip = thrown.clip * vec4f(at, 1.0);
  o.kept = dot(at, thrown.keep.xyz) - thrown.keep.w;
  return o;
}

@fragment
fn fs_side(in: SideOut) -> @location(0) vec4f {
  if (in.kept < 0.0) {
    discard;
  }
  return vec4f(1.0 / 255.0, 0.0, 0.0, 1.0);
}

@vertex
fn vs_whole(@builtin(vertex_index) corner: u32) -> @builtin(position) vec4f {
  return vec4f(f32(corner & 1u) * 4.0 - 1.0, f32(corner >> 1u) * 4.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_dim(@builtin(position) at: vec4f) -> @location(0) vec4f {
  if (textureLoad(counted, vec2u(at.xy), 0).r == 0.0) {
    discard;
  }
  return vec4f(thrown.dim.xxx, 1.0);
}
