// A LOW STAGE SHOWN (render/low_stage.hpp): each of the window's pixels the stage's one under its
// middle, worked in whole numbers as `stage_pixel` is; the border round it.

struct Look {
  rect: vec4u,   // x, y, width, height in the window
  stage: vec4u,  // the stage's size, 1 when its columns are doubled
  border: vec4f,
}
@group(0) @binding(0) var<uniform> look: Look;
@group(0) @binding(1) var picture: texture_2d<f32>;

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  return vec4f(f32(i & 1u) * 4.0 - 1.0, f32(i >> 1u) * 4.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_main(@builtin(position) p: vec4f) -> @location(0) vec4f {
  let at = vec2u(p.xy) - look.rect.xy;  // left of or above the rectangle it wraps, past its size
  if (any(at >= look.rect.zw)) {
    return look.border;
  }
  var s = ((2u * at + 1u) * look.stage.xy) / (2u * look.rect.zw);
  if (look.stage.z != 0u) {
    s.x = s.x & ~1u;
  }
  return vec4f(textureLoad(picture, s, 0).rgb, 1.0);
}
