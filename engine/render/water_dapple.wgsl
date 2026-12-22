// THE LIGHT A WATER THROWS ON ITS ROOM (render/water.hpp; docs/water.md § Dapples): `fs_dapple`
// over the shared half (render/wgsl/water_surface.wgsl), drawn in the "water" pass before the
// bodies as a full-screen triangle, held to the slab of the screen a body's light can reach,
// multiplying the frame's colour. Each pixel's opaque point (the depth copy) up to `kDappleTop` m
// over the level that looks toward the water takes the net of light the living surface throws up
// off its waves (render/water_net.wgsl's heights): a ceiling over the pool by the key light
// mirrored, a wall beside it by the light that comes slanting off the water before it. So a splash
// runs over the walls as it runs over the water.
//
// ge:summary The light the living water throws on the walls and the ceiling round it
// ge:keywords water dapple caustics ceiling wall reflected light net room multiply
// ge:skill render water
#include "render/wgsl/water_surface.wgsl"

struct DappleVertex {
  @builtin(position) position: vec4f,
}

@vertex
fn vs_full(@builtin(vertex_index) i: u32) -> DappleVertex {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u)) * 2.0 - 1.0;
  var out: DappleVertex;
  out.position = vec4f(p, 0.0, 1.0);
  return out;
}

const kDappleTop = 5.0;    // m over the level: the highest it is drawn (render/water.hpp's)
const kDappleFade = 2.6;   // m: it falls by e in this
const kDapple = 0.55;      // how much of the light there moves with it, at the water
const kDappleLift = 0.10;  // the light it adds on the mean

struct DappleOut {
  @location(0) colour: vec4f,  // multiplies the frame's
  @location(1) motion: vec4f,  // not written
}

@fragment
fn fs_dapple(in: DappleVertex) -> DappleOut {
  let p = scene_rel(vec2i(in.position.xy), in.position.xy * frame.size.zw);
  // The face there, off its points' screen derivatives (before anything can discard).
  let dx = dpdx(p.xyz);
  let dy = dpdy(p.xyz);
  let world = p.xyz + frame.eye.xyz;
  let h = world.y - body.info.x;
  if (p.w < 0.5 || h <= 0.02 || h >= kDappleTop) {
    discard;
  }
  var n = normalize(cross(dx, dy) + vec3f(0.0, 1e-7, 0.0));
  n *= -sign(dot(n, p.xyz));
  // A floor looks away from the water; a wall's light comes slanting off the water before it, a
  // ceiling's straight up off the key light.
  let wall = length(n.xz);
  let looks = 1.0 - smoothstep(0.25, 0.6, n.y);
  let up = mix(vec2f(body.key.x, body.key.z) / max(-body.key.y, 0.2) * 1.333,
               -0.9 * n.xz / max(wall, 1e-3), smoothstep(0.3, 0.8, wall));
  let q = world.xz - up * h + n.xz * 0.15;
  let over = smoothstep(-0.15, 0.35, sheet_inside(q));
  let strength = looks * over * exp(-h / kDappleFade) * (1.0 - smoothstep(0.7, 1.0, h / kDappleTop));
  if (strength <= 0.003) {
    discard;
  }
  let foot = max(length(dx), length(dy));
  let net = net_over(q, h * sqrt(1.0 + dot(up, up)), foot);
  let share = select(-body.wind.w * 1.6, body.sun.x, body.wind.w > 0.0);
  let lit = strength * min(share, 1.0) * (kDapple * (net - 1.0) + kDappleLift);
  var out: DappleOut;
  out.colour = vec4f(vec3f(max(1.0 + lit, 0.6)), 1.0);
  out.motion = vec4f(0.0);
  return out;
}
