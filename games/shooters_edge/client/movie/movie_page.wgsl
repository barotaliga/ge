// What was drawn of a page's figures laid over the page (client/movie/movie_page.hpp): each pixel
// the average of four of the drawn picture's, and as much of the page hidden as of those four hold
// a figure. What shines and hides nothing (a muzzle's flash) adds its light.
//
// ge:summary A film page's figures laid over its colour or picture by their depth, edges smoothed
// ge:keywords movie page title-page figure composite depth coverage smooth-edges
// ge:skill render movie
// ge:test tests/shooters_edge_movie_set_test.cpp

struct Over {
  size: vec2f,   // of what it is laid on, px
  empty: f32,    // the depth where nothing was drawn
  spare: f32,
}

@group(0) @binding(0) var<uniform> over: Over;
@group(0) @binding(1) var drawn: texture_2d<f32>;
@group(0) @binding(2) var depth: texture_depth_2d;

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let corner = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(corner * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_main(@builtin(position) at: vec4f) -> @location(0) vec4f {
  let drawn_size = vec2f(textureDimensions(drawn));
  let depth_size = vec2f(textureDimensions(depth));
  var sum = vec4f(0.0);
  for (var y = 0; y < 2; y++) {
    for (var x = 0; x < 2; x++) {
      let uv = (floor(at.xy) + (vec2f(f32(x), f32(y)) + 0.5) * 0.5) / over.size;
      let d = textureLoad(depth, vec2i(uv * depth_size), 0);
      let c = textureLoad(drawn, vec2i(uv * drawn_size), 0).rgb;
      sum += vec4f(c, select(0.0, 1.0, d != over.empty));
    }
  }
  return sum * 0.25;
}
