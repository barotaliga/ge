// THE FIGURES IN A POOL'S MIRROR (kits/brush/app/water_figures.hpp): what was drawn left for right
// over a cleared picture, laid into the pool's planar mirror the right way round where it stands
// nearer than the walls there. Its depth goes in with it, for the ways the water marches through
// the mirror and the flames' stop.
//
// A lamp or a flame is held on the screen to a few times a white face, where a real one is hundreds
// of times as bright. Water shows a thirtieth of what stands steeply over it, so by what the screen
// shows its image would vanish: what shines goes into the mirror kShineMore times as bright.
//
// ge:summary Lays a turned picture of the figures into a pool's planar mirror, by depth
// ge:keywords water-figures planar-mirror figures frag-depth turned-picture mirrored-glow kShineMore
// ge:skill brush render water

#include "render/wgsl/frame.wgsl"

const kShineMore = 4.0;

@group(1) @binding(0) var figures: texture_2d<f32>;
@group(1) @binding(1) var figures_depth: texture_depth_2d;

struct LaidIn {
  @location(0) colour: vec4f,
  @builtin(frag_depth) depth: f32,
};

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let xy = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(xy * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_main(@builtin(position) at: vec4f) -> LaidIn {
  let wide = i32(textureDimensions(figures).x);
  let at_image = vec2i(wide - 1 - i32(at.x), i32(at.y));
  let z = textureLoad(figures_depth, at_image, 0);
  if (z <= 0.0) {
    discard;
  }
  var o: LaidIn;
  let c = textureLoad(figures, at_image, 0).rgb;
  let whites = max(c.r, max(c.g, c.b)) / max(white_luminance(), 1e-9);
  o.colour = vec4f(c * mix(1.0, kShineMore, smoothstep(1.5, 2.5, whites)), 1.0);
  o.depth = z;
  return o;
}

// The flames, drawn from the eye's image over nothing: added to the mirror.
@fragment
fn fs_fires(@builtin(position) at: vec4f) -> @location(0) vec4f {
  return vec4f(textureLoad(figures, vec2i(at.xy), 0).rgb * kShineMore, 0.0);
}
