// A point of a figure under the living light, for tests/render_relight_test.cpp: a small face
// turned to the figure's first lamp, lit by `relight_body_lamps`, its light written as it is. It has
// no frame block, so it also holds the libraries it includes to theirs: a shader with a frame of its
// own can include every one of them.
//
// ge:summary Test shader: a face of a figure under the living light, with no frame block
// ge:keywords test wgsl relight relight_body figure own-frame-block shaded
// ge:skill render testing
const PI = 3.14159265358979;
#include "render/wgsl/surface.wgsl"
#include "render/wgsl/figure_skin.wgsl"
#include "render/wgsl/relight.wgsl"
#include "render/wgsl/relight_body.wgsl"

// What wgsl/figure_skin.wgsl asks of its includer.
fn warp_noise(p: vec3f) -> f32 {
  return fract(dot(p, vec3f(0.31, 0.57, 0.83)));
}

struct Face {
  @builtin(position) position: vec4f,
  @location(0) at: vec3f,
  @location(1) @interpolate(flat) who: u32,
}

override at_x: f32 = 0;  // the face's middle in the world, m
override at_y: f32 = 0;
override at_z: f32 = 0;

fn corner(vid: u32) -> vec2f {
  return vec2f(f32(vid & 1u), f32(vid >> 1u)) * 4 - 1;
}

// The whole target, a face a hand wide; the instance is the figure.
@vertex
fn vs_face(@builtin(vertex_index) vid: u32, @builtin(instance_index) who: u32) -> Face {
  let c = corner(vid);
  var out: Face;
  out.position = vec4f(c, 0, 1);
  out.at = vec3f(at_x, at_y, at_z) + vec3f(c.x, c.y, 0) * 0.05;
  out.who = who;
  return out;
}

@fragment
fn fs_face(in: Face) -> @location(0) vec4f {
  let n = normalize(relight_lamps[relight.bodies[in.who].lamps.x].pos - in.at);
  var s = matte(vec3f(0.5));
  s.albedo = morph_burn(vec4f(), s.albedo, in.at, 0).albedo;
  s.spec = kFigureSpec * paint_gleam(s.albedo);
  return vec4f(relight_body_lamps(in.who, s, in.at, n, n, n, 0.5).diffuse, 1);
}

// Something that fills a shade tile, half way through the figure's round.
@vertex
fn vs_fill(@builtin(vertex_index) vid: u32) -> @builtin(position) vec4f {
  return vec4f(corner(vid), 0.5, 1);
}
