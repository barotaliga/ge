// THE CLASSIC PICTURE SHOWN (genres/brush/app/material_show.hpp): the picture a 46 map's
// materials drew, eight bits a channel, brightened as the display brightened it (each channel
// doubled a bit at a time and stopped at its top, then the display's gamma) and written into a
// surface as it stands: no tone curve, no encode.
//
// ge:summary The classic picture copied into a surface: the display's brightening and gamma
// ge:keywords material show classic-picture display-bits overbright gamma surface quality-0
// ge:skill brush render

struct Show {
  gain: f32,       // two to the display's bits
  power: f32,      // one over the display's gamma
  pad0: f32,
  pad1: f32,
}

@group(0) @binding(0) var<uniform> show: Show;
@group(0) @binding(1) var picture: texture_2d<f32>;
@group(0) @binding(2) var picture_sampler: sampler;

struct Corner {
  @builtin(position) position: vec4f,
  @location(0) uv: vec2f,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> Corner {
  let xy = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  var out: Corner;
  out.position = vec4f(xy * 2.0 - 1.0, 0.0, 1.0);
  out.uv = vec2f(xy.x, 1.0 - xy.y);
  return out;
}

@fragment
fn fs_main(in: Corner) -> @location(0) vec4f {
  let drawn = textureSampleLevel(picture, picture_sampler, in.uv, 0.0).rgb;
  let bright = min(drawn * show.gain, vec3f(1.0));
  return vec4f(pow(bright, vec3f(show.power)), 1.0);
}
