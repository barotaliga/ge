// THE FRAME'S WHITE (genres/brush/app/material_over.hpp): one texel that holds the luminance a
// white face has in the frame, the level every surface of the frame is lit against. A pass with
// a shader of its own (a material's stage played over the frame) reads it there and needs
// nothing else of the frame's block.
//
// ge:summary The frame's white level written into one texel for passes outside the frame's module
// ge:keywords material over frame-white white-level white_luminance one-texel modern-look
// ge:skill brush render

#include "render/wgsl/frame.wgsl"

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let xy = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(xy * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_main() -> @location(0) vec4f {
  return vec4f(vec3f(white_luminance()), 1.0);
}
