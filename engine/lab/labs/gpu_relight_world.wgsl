// THE LIVING-LIGHT LAB'S WORLD (gpu_relight_lab.cpp): a room's faces with their textures, lit by
// wgsl/relight.wgsl, or by the lightmap the world came with, or shown as the light alone.
//
// ge:summary The living-light lab's faces: textured, bumped, lit live or by the world's old
// ge:summary lightmap
// ge:keywords lab relight world-shader lightmap-compare light-alone lava sky bump
// ge:skill render labs
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/relight.wgsl"

struct LabBlock {
  mode: u32,  // 0 the picture, 1 the light alone, 2 the old lightmap, 3 the lightmap alone
  bump: f32,
  bright: f32,
  open_sky: f32,  // 1: the sky faces show the frame's sky and hide what stands behind them
}
@group(1) @binding(0) var<uniform> lab: LabBlock;
@group(1) @binding(1) var old_light: texture_2d<f32>;
@group(1) @binding(2) var old_sampler: sampler;
// How near the nearest sky face is at each pixel (0: none), drawn before the world (`fs_sky`).
@group(1) @binding(3) var sky_faces: texture_depth_2d;

struct Skin {
  stuff: u32,  // 0 solid, 1 liquid, 2 lava, 3 sky
  rough: f32,
  spec: f32,
  spare: f32,
  mean: vec4f,
}
@group(2) @binding(0) var<uniform> skin: Skin;
@group(2) @binding(1) var skin_colour: texture_2d<f32>;
@group(2) @binding(2) var skin_bump: texture_2d<f32>;
@group(2) @binding(3) var skin_sampler: sampler;

struct VertexIn {
  @location(0) at: vec3f,
  @location(1) normal: vec3f,
  @location(2) tangent: vec3f,
  @location(3) bitangent: vec3f,
  @location(4) uv: vec2f,
  @location(5) light_uv: vec2f,
  @location(6) cell: vec2f,
  @location(7) box: vec4i,
}

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) at: vec3f,
  @location(1) @interpolate(flat) normal: vec3f,
  @location(2) @interpolate(flat) tangent: vec3f,
  @location(3) @interpolate(flat) bitangent: vec3f,
  @location(4) uv: vec2f,
  @location(5) light_uv: vec2f,
  @location(12) cell: vec2f,
  @location(13) @interpolate(flat) box: vec4i,
}

@vertex
fn vs_main(in: VertexIn) -> VertexOut {
  var out: VertexOut;
  out.position = frame.view_proj * vec4f(in.at - frame.eye.xyz, 1.0);
  out.at = in.at;
  out.normal = in.normal;
  out.tangent = in.tangent;
  out.bitangent = in.bitangent;
  out.uv = in.uv;
  out.light_uv = in.light_uv;
  out.cell = in.cell;
  out.box = in.box;
  return out;
}

// A sky face's depth alone, for `sky_faces`: one seen from its back is nothing to the eye.
@fragment
fn fs_sky(in: VertexOut) {
  if (dot(in.normal, frame.eye.xyz - in.at) <= 0.0) {
    discard;
  }
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let texel = textureSample(skin_colour, skin_sampler, in.uv);
  let tilt = textureSample(skin_bump, skin_sampler, in.uv);
  let v = normalize(frame.eye.xyz - in.at);
  var out: FragmentOut;
  out.motion = vec4f(0.0);
  var shown = vec3f(0.0);
  // The frame's sky is drawn where the world left no depth: a sky face leaves none, and neither
  // does a room that stands behind one.
  if (lab.open_sky > 0.0 && (skin.stuff == 3u || in.position.z <
                             textureLoad(sky_faces, vec2i(in.position.xy), 0))) {
    discard;
  }
  if (skin.stuff == 3u) {
    shown = skin.mean.rgb * 0.5;
  } else if (skin.stuff == 2u) {
    shown = texel.rgb * 2.2;
  } else {
    var s = matte(texel.rgb);
    s.rough = clamp(skin.rough + (tilt.a - 0.5) * 0.3, 0.05, 1.0);
    // A dark, rough stone shines less than a pale one: no grey veil over it.
    s.spec = skin.spec * clamp(dot(texel.rgb, vec3f(0.3, 0.6, 0.1)) * 12.0, 0.0, 1.0);
    var n = in.normal;
    if (lab.mode == 1u || lab.mode == 3u) {
      s = matte(vec3f(0.5));
    } else {
      let t = (tilt.xy * 2.0 - 1.0) * lab.bump;
      n = normalize(in.normal + in.tangent * t.x + in.bitangent * t.y);
    }
    if (lab.mode >= 2u) {
      shown = s.albedo * textureSampleLevel(old_light, old_sampler, in.light_uv, 0.0).rgb;
    } else {
      let turn = trace_noise(in.position.xy);
      let sum = relight_surface(RelightPlace(in.cell, in.box), s, in.at, in.normal, n, v, turn);
      shown = s.albedo * sum.diffuse + sum.specular;
    }
    shown += texel.rgb * texel.a * 1.5 * f32(lab.mode == 0u || lab.mode == 2u);
  }
  out.colour = vec4f(local_fog(shown * lab.bright * white_luminance(),
                               in.position.xy * frame.size.zw, length(in.at - frame.eye.xyz)), 1.0);
  return out;
}

fn trace_noise(px: vec2f) -> f32 {
  return fract(52.9829189 * fract(dot(px, vec2f(0.06711056, 0.00583715))));
}
