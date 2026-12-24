// THE ROOM ROUND THE EYE KEPT (render/room_probe.hpp): one face the game drew, into the cube's
// layer: its colour, and in alpha how far from the eye each texel's surface lies (m; 0 where
// nothing was drawn, and where the drawn colour's alpha is 0: a sky face, which the readers leave
// to their own sky).
#include "render/wgsl/frame_types.wgsl"

@group(0) @binding(0) var drawn: texture_2d<f32>;
@group(0) @binding(1) var depth: texture_depth_2d;
@group(0) @binding(2) var<uniform> frame: Frame;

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

fn kept(px: vec2i) -> vec4f {
  let z = textureLoad(depth, px, 0);
  let c = textureLoad(drawn, px, 0);
  var dist = 0.0;
  if (z > 0.0 && c.a > 0.0) {
    let uv = (vec2f(px) + 0.5) * frame.size.zw;
    let w = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
    dist = length(w.xyz / w.w);
  }
  // One texel that is no number would be softened over half the room.
  let light = select(vec3f(0.0), min(c.rgb, vec3f(6e4)), c.rgb >= vec3f(0.0));
  return vec4f(light, dist);
}

@fragment
fn fs_main(in: VertexOut) -> @location(0) vec4f {
  return kept(vec2i(in.position.xy));
}

// A room that stands still keeps its sky too, far off: what a pane there mirrors past the world.
// In alpha it keeps how near the surface is (1/m), which runs straight over a wall from texel to texel.
// Its face may be drawn finer than it is kept, so that an edge in it is a slope, not a stair.
const kFarOff = 2000.0;  // room_probe.hpp's kRoomProbeFar
override kSky: f32 = 1.0;  // RoomProbeSettings::sky
override kFine: i32 = 1;   // RoomProbeSettings::fine

@fragment
fn fs_still(in: VertexOut) -> @location(0) vec4f {
  var sum = vec4f(0.0);
  for (var i = 0; i < kFine * kFine; i++) {
    let c = kept(vec2i(in.position.xy) * kFine + vec2i(i % kFine, i / kFine));
    if (c.a > 0.0) {
      sum += vec4f(c.rgb, 1.0 / c.a);
    } else {
      sum += vec4f(min(c.rgb * kSky, vec3f(6e4)), 1.0 / kFarOff);
    }
  }
  return sum / f32(kFine * kFine);
}
