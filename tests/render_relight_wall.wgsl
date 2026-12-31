// A point of a wall under the living light, for tests/render_relight_still_test.cpp: its light
// written as it is, by whichever group is bound.
//
// ge:summary Test shader: a point of a wall under the living light, its light as a number
// ge:keywords test wgsl relight relight_surface wall still_group
// ge:skill render testing
const PI = 3.14159265358979;
#include "render/wgsl/surface.wgsl"
#include "render/wgsl/relight.wgsl"

override at_x: f32 = 0;  // the point, m, on a floor that faces up
override at_y: f32 = 0;
override at_z: f32 = 0;
override cell_x: f32 = 0;  // its place (render/relight.hpp's RelightSheet)
override cell_y: f32 = 0;
override box_x: i32 = 0;
override box_y: i32 = 0;
override box_z: i32 = 0;
override box_w: i32 = -1;

@vertex
fn vs_wall(@builtin(vertex_index) vid: u32) -> @builtin(position) vec4f {
  return vec4f(vec2f(f32(vid & 1u), f32(vid >> 1u)) * 4 - 1, 0, 1);
}

@fragment
fn fs_wall() -> @location(0) vec4f {
  let up = vec3f(0, 1, 0);
  let place = RelightPlace(vec2f(cell_x, cell_y), vec4i(box_x, box_y, box_z, box_w));
  let at = vec3f(at_x, at_y, at_z);
  return vec4f(relight_surface(place, matte(vec3f(0.5)), at, up, up, up, 0.5).diffuse, 1);
}
