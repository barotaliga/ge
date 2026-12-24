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

fn kept(in: VertexOut) -> vec4f {
  let px = vec2i(in.position.xy);
  let z = textureLoad(depth, px, 0);
  let c = textureLoad(drawn, px, 0);
  var dist = 0.0;
  if (z > 0.0 && c.a > 0.0) {
    let uv = in.position.xy * frame.size.zw;
    let w = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
    dist = length(w.xyz / w.w);
  }
  // One texel that is no number would be softened over half the room.
  let light = select(vec3f(0.0), min(c.rgb, vec3f(6e4)), c.rgb >= vec3f(0.0));
  return vec4f(light, dist);
}

@fragment
fn fs_main(in: VertexOut) -> @location(0) vec4f {
  return kept(in);
}

// A room that stands still keeps its sky too, far off: what a pane there mirrors past the world.
const kFarOff = 2000.0;  // room_probe.hpp's kRoomProbeFar
override kSky: f32 = 1.0;  // RoomProbeSettings::sky

@fragment
fn fs_still(in: VertexOut) -> @location(0) vec4f {
  let c = kept(in);
  if (c.a > 0.0) {
    return c;
  }
  return vec4f(min(c.rgb * kSky, vec3f(6e4)), kFarOff);
}
