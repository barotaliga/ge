// THE WINDOWS LAB'S WORLD (gpu_glass_stage.cpp): plain faces with their textures under the
// lightmap the world came with, or under its lamps with no shadows when it came with none.
//
// ge:summary The windows lab's plain walls: textured, lit by the world's lightmap or its lamps
// ge:keywords lab glass window world-shader lightmap lamps
// ge:skill render labs
#include "render/wgsl/frame.wgsl"

struct Lamp {
  at: vec4f,
  colour: vec4f,
}
struct LabBlock {
  bright: f32,
  lit: f32,  // 1: the world has a lightmap
  lamps: f32,
  spare: f32,
  lamp: array<Lamp, 8>,
}
@group(1) @binding(0) var<uniform> lab: LabBlock;
@group(1) @binding(1) var old_light: texture_2d<f32>;
@group(1) @binding(2) var old_sampler: sampler;
@group(2) @binding(0) var skin: texture_2d<f32>;
@group(2) @binding(1) var skin_sampler: sampler;
@group(2) @binding(2) var<uniform> stuff: vec4f;  // relight_scene.hpp's Stuff; yzw: how far a figure has walked

struct VertexIn {
  @location(0) at: vec3f,
  @location(1) normal: vec3f,
  @location(2) uv: vec2f,
  @location(3) light_uv: vec2f,
}
struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) at: vec3f,
  @location(1) @interpolate(flat) normal: vec3f,
  @location(2) uv: vec2f,
  @location(3) light_uv: vec2f,
}

@vertex
fn vs_main(in: VertexIn) -> VertexOut {
  let at = in.at + stuff.yzw;
  return VertexOut(frame.view_proj * vec4f(at - frame.eye.xyz, 1.0), at, in.normal, in.uv, in.light_uv);
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let texel = textureSample(skin, skin_sampler, in.uv);
  var light = vec3f(1.0);
  if (stuff.x == 0.0 || stuff.x >= 4.0) {
    if (lab.lit > 0.0 && stuff.x == 6.0) {
      light = vec3f(0.42, 0.36, 0.30) * (0.75 + 0.45 * dot(in.normal, normalize(vec3f(0.5, 0.6, -0.6))));
    } else if (lab.lit > 0.0) {
      light = textureSampleLevel(old_light, old_sampler, in.light_uv, 0.0).rgb;
    } else {
      light = vec3f(0.05) + 0.05 * max(in.normal.y, 0.0);
      for (var i = 0; i < i32(lab.lamps); i++) {
        let l = lab.lamp[i].at.xyz - in.at;
        light += lab.lamp[i].colour.rgb * max(dot(normalize(l), in.normal), 0.0) / (0.3 + dot(l, l));
      }
    }
    light += texel.a * 1.8;
  }
  var out: FragmentOut;
  out.colour = vec4f(texel.rgb * light * lab.bright * white_luminance(),
                     select(1.0, 0.0, stuff.x == 3.0));  // a face of sky: a kept room holds it as sky
  out.motion = vec4f(0.0);
  return out;
}
