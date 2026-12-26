// THE BRIGHT EDGES LAB'S LAMP (gpu_bright_edges_lab.cpp): a lit glass disc behind a dark ring and
// five dark bars, on a dim wall, worked out exactly at each sample's place in the picture. Its
// edges run at every angle and are as sharp as a mesh's, each sample wholly glass or wholly metal.
// Brightness is in the exposed picture's units (1: a white face), so the glass is past white.
#include "render/wgsl/frame.wgsl"

struct Lamp {
  at: vec4f,     // the lamp's centre and its radius (output px); w: output px a render px
  moved: vec4f,  // xy: how far it moved since the last frame (output px); zw: one over the output's size
  look: vec4f,   // the glass's brightness, the metal's, the wall's; w: 1 the glass is brighter in its middle
}
@group(1) @binding(0) var<uniform> lamp: Lamp;

struct VertexOut {
  @builtin(position) position: vec4f,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VertexOut {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u)) * 2.0 - 1.0;
  var out: VertexOut;
  out.position = vec4f(p, 0.0, 1.0);
  return out;
}

struct Out {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
  @builtin(frag_depth) depth: f32,
}

@fragment
fn fs_main(in: VertexOut) -> Out {
  let p = ((in.position.xy - frame.jitter.xy) * lamp.at.w - lamp.at.xy) / lamp.at.z;
  let r = length(p);
  // The nearest bar's middle line: five spokes, turned a little off the picture's axes.
  var bar = 1e9;
  for (var k = 0; k < 5; k++) {
    let a = 0.13 + 2.0 * PI * f32(k) / 5.0;
    let d = vec2f(cos(a), sin(a));
    if (dot(p, d) > 0.0) {
      bar = min(bar, abs(p.x * d.y - p.y * d.x));
    }
  }
  var out: Out;
  var c = vec3f(0.5, 0.34, 0.2) * lamp.look.z * (1.0 + 0.3 * sin(9.0 * p.x + 4.0 * p.y));
  var z = 0.010;
  if (r < 1.0) {
    c = vec3f(1.0, 0.82, 0.55) * lamp.look.x * mix(1.0, 1.3 - 0.6 * r * r, lamp.look.w);
    z = 0.012;
    if (r > 0.86 || abs(r - 0.55) < 0.05 || bar < 0.035) {
      c = vec3f(0.6, 0.5, 0.42) * lamp.look.y;
      z = 0.016;
    }
  }
  out.colour = vec4f(c / exposure(), 1.0);
  out.motion = vec4f(lamp.moved.xy * lamp.moved.zw, 0.0, 0.0);
  out.depth = z;
  return out;
}
