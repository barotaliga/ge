// VIRTUAL TEXTURES' SHADER TEXT (M105h; render/virtual_texture.hpp): the reads a material holds
// (render/wgsl/virtual_texture.wgsl), then the debug view, which draws a window of the virtual
// texture over the whole target (a lab's picture of what is streamed in). `VirtualTexture::wgsl`
// hands a material the text above the debug view's marker only.
//
// ge:summary Virtual textures' shader: the reads a material holds and the debug view
// ge:keywords virtual-texture vt_sample debug-view vt_view
// ge:skill render
#include "render/wgsl/virtual_texture.wgsl"

// ── vt debug view ──

struct VtView { uv0: vec2f, uv1: vec2f }
@group(0) @binding(0) var<uniform> vt_view: VtView;

struct VtViewOut {
  @builtin(position) at: vec4f,
  @location(0) uv: vec2f,
}

@vertex
fn vt_view_vs(@builtin(vertex_index) i: u32) -> VtViewOut {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return VtViewOut(vec4f(p * 2.0 - 1.0, 0.0, 1.0),
                   mix(vt_view.uv0, vt_view.uv1, vec2f(p.x, 1.0 - p.y)));
}

@fragment
fn vt_view_fs(in: VtViewOut) -> @location(0) vec4f {
  return vt_sample(in.uv);
}
