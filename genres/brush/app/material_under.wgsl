// THE FRAME UNDER A DRAW OVER IT (genres/brush/app/material_over.hpp): the frame's colour copied
// texel for texel into a picture of its own, which the stages that blend over what is there read
// while they draw into the frame (a target cannot be read while it is drawn into).
//
// ge:summary The modern frame's colour copied for the stages over it that read what is there
// ge:keywords material over frame-under under-copy display-blend modern-look smoke blend
// ge:skill brush render

@group(0) @binding(0) var frame_colour: texture_2d<f32>;

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let xy = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(xy * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_main(@builtin(position) at: vec4f) -> @location(0) vec4f {
  return textureLoad(frame_colour, vec2i(at.xy), 0);
}
