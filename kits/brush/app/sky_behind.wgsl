// WHAT LIES BEHIND A MAP THAT PLAYS ITS OWN SKY (kits/brush/app/sky_behind.hpp): the pixels a view
// left at the cleared depth take the sky scene's finished picture, or with no scene the flat fog's
// colour by its share over the sky, so a sky whose layers only add light stands in the fog too.
//
// ge:summary The far land's view and the fog's colour put behind a map's own sky
// ge:keywords sky-behind sky-scene far-land skybox-view flat-fog own-sky modern-look
// ge:skill brush render

#include "render/wgsl/frame.wgsl"

// rgb the fog's colour times its share over the sky, w 1 where a scene was drawn.
@group(1) @binding(0) var<uniform> behind: vec4f;
@group(1) @binding(1) var scene_colour: texture_2d<f32>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;

// The scene's room is walled by sky, and a crack between two of those walls lets a texel or two of
// what lies past them through: one with no more than one solid neighbour is the sky's, its colour
// a neighbour's.
fn scene_at(at: vec2i) -> vec4f {
  let own = textureLoad(scene_colour, at, 0);
  if (textureLoad(scene_depth, at, 0) <= 0.0) {
    return own;
  }
  let last = vec2i(textureDimensions(scene_depth)) - 1;
  var solid = 0;
  var sky = own;
  for (var y = -1; y <= 1; y++) {
    for (var x = -1; x <= 1; x++) {
      if (x == 0 && y == 0) {
        continue;
      }
      let near = clamp(at + vec2i(x, y), vec2i(0), last);
      if (textureLoad(scene_depth, near, 0) > 0.0) {
        solid++;
      } else {
        sky = textureLoad(scene_colour, near, 0);
      }
    }
  }
  return select(own, sky, solid <= 1);
}

// At the cleared depth, so the depth test keeps every surface.
@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let xy = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(xy * 2.0 - 1.0, 0.0, 1.0);
}

fn behind_at(at: vec2f) -> vec4f {
  if (behind.w > 0.5) {
    return scene_at(vec2i(at));
  }
  return vec4f(behind.rgb * white_luminance(), 0.0);
}

@fragment
fn fs_main(@builtin(position) at: vec4f) -> @location(0) vec4f {
  return behind_at(at.xy);
}

struct Moving {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

// The same with the motion of what is endlessly far, which the scene's land is too: its eye stands
// still and only turns.
@fragment
fn fs_moving(@builtin(position) at: vec4f) -> Moving {
  let d = view_ray(frame, at.xy * frame.size.zw);
  return Moving(behind_at(at.xy), vec4f(screen_motion(frame, vec4f(d, 0.0), at.xy), 0.0, 0.0));
}
