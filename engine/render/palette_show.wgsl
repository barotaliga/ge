// A PALETTE FRAME SHOWN: each pixel's number made the colour it has in the palette shown now.

struct PaletteView {
  view_proj: mat4x4f,
  eye: vec4f,
  look: vec4f,
  info: vec4u,  // width, height, the view's one row + 1, the palette shown
  show: vec4u,
}
@group(0) @binding(0) var<uniform> pv: PaletteView;
@group(0) @binding(1) var numbers: texture_2d<u32>;
@group(0) @binding(2) var<storage, read> palettes: array<u32>;  // 256 each, red in the low byte

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  return vec4f(f32(i & 1u) * 4.0 - 1.0, f32(i >> 1u) * 4.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_main(@builtin(position) p: vec4f) -> @location(0) vec4f {
  let n = textureLoad(numbers, vec2i(p.xy), 0).r;
  return vec4f(unpack4x8unorm(palettes[pv.info.w * 256u + n]).rgb, 1.0);
}
