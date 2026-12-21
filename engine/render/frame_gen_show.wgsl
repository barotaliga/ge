// A frame of frame generation shown (render/frame_gen.hpp): the made or the drawn frame, RGBA8 at
// the window's size, written into the surface's texture as it is, one fragment a pixel.
//
// ge:summary Frame generation's frame written into the window's surface texture
// ge:keywords render frame-generation frame_gen show surface copy
// ge:skill render
// ge:test tests/render_frame_gen_test.cpp

@group(0) @binding(0) var source: texture_2d<f32>;

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let corner = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(corner * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_main(@builtin(position) at: vec4f) -> @location(0) vec4f {
  return textureLoad(source, vec2i(at.xy), 0);
}
