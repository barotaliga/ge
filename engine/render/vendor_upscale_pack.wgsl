// A vendor's upscaler's inputs packed for the Vulkan side path (render/vendor_upscale.hpp): each
// render pixel's depth as an R32F colour (the side path's shared images hold no depth format) and
// its screen motion (rg of the motion target, in uv) as RG16F. A full-screen triangle, one
// fragment a render pixel.
//
// ge:summary A vendor upscaler's depth and motion, written into the Vulkan side path's images
// ge:keywords render dlss vendor-upscaler upscale pack-depth motion-vectors native-side-path
// ge:skill render
// ge:test tests/render_vendor_upscale_test.cpp

@group(0) @binding(0) var depth: texture_depth_2d;
@group(0) @binding(1) var motion: texture_2d<f32>;

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let corner = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(corner * 2.0 - 1.0, 0.0, 1.0);
}

struct Packed {
  @location(0) depth: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_main(@builtin(position) at: vec4f) -> Packed {
  let px = vec2i(at.xy);
  var out: Packed;
  out.depth = vec4f(textureLoad(depth, px, 0), 0.0, 0.0, 0.0);
  out.motion = vec4f(textureLoad(motion, px, 0).xy, 0.0, 0.0);
  return out;
}
