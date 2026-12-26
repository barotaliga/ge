// THE FIGURES IN A POOL'S MIRROR (kits/brush/app/water_figures.hpp): what was drawn left for right
// over a cleared picture, laid into the pool's planar mirror the right way round where it stands
// nearer than the walls there. Its depth goes in with it, for the ways the water marches through
// the mirror and the flames' stop.
//
// ge:summary Lays a turned picture of the figures into a pool's planar mirror, by depth
// ge:keywords water-figures planar-mirror figures frag-depth turned-picture
// ge:skill brush render water

@group(0) @binding(0) var figures: texture_2d<f32>;
@group(0) @binding(1) var figures_depth: texture_depth_2d;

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
  o.colour = vec4f(textureLoad(figures, at_image, 0).rgb, 1.0);
  o.depth = z;
  return o;
}
