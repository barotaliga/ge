// THE LIGHT A WATER THROWS ON ITS ROOM (render/water.hpp; docs/water.md § Dapples): `fs_dapple`
// over the shared half (render/wgsl/water_surface.wgsl), drawn in the "water" pass before the
// bodies as the FAR FACES of the box of air a body's light can reach, kept where the scene stands
// in front of them: the depth test drops every pixel past the box, on the bed or in the sky before
// it is shaded. It multiplies the frame's colour. Each pixel's opaque point (the depth copy) up to
// `kDappleTop` m over the level that looks toward the water takes the net the surface throws up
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

const kDappleTop = 5.0;    // m over the level: the highest it is drawn (render/water.hpp's)
const kDappleFade = 2.6;   // m: it falls by e in this
const kDapple = 0.7;       // how much a thread of light adds on the light there, at the water
const kDappleFloor = 0.6;  // the net's light that is the room's own: only what is over it shows
const kDappleSoft = 1.2;   // how hard a thread is eased: past 1/this over the floor it hardly grows
const kDappleSlant = 0.45; // a wall's light comes in this low, so a wave's glint runs tall on it

// The box's corner `i` of its fourteen (one strip round it): the plan of the level's bodies grown by
// how far their light leans out by the top, the level to `kDappleTop` m over it. One box a level:
// the sheet it reads holds them all, and a box a body would light a wall once for each.
@vertex
fn vs_box(@builtin(vertex_index) i: u32) -> DappleVertex {
  let bit = 1u << i;
  let at = select(vec3f(0.0), vec3f(1.0), (vec3u(0x287au, 0x02afu, 0x31e3u) & vec3u(bit)) != vec3u(0u));
  let grow = 0.3 + kDappleTop * max(kDappleSlant, length(key_lean()));
  let lo = vec3f(body.room.x - grow, body.info.x, body.room.y - grow);
  let hi = vec3f(body.room.z + grow, body.info.x + kDappleTop, body.room.w + grow);
  var out: DappleVertex;
  out.position = frame.view_proj * vec4f(mix(lo, hi, at) - frame.eye.xyz, 1.0);
  return out;
}

// How far the key light mirrored off level water leans, m a metre up.
fn key_lean() -> vec2f {
  return body.key.xz / max(-body.key.y, 0.2) * 1.333;
}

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
    return DappleOut();
  }
  var n = normalize(cross(dx, dy) + vec3f(0.0, 1e-7, 0.0));
  n *= -sign(dot(n, p.xyz));
  // A floor looks away from the water; a wall's light comes slanting off the water before it, a
  // ceiling's straight up off the key light.
  let wall = length(n.xz);
  let looks = 1.0 - smoothstep(0.25, 0.6, n.y);
  let up = mix(key_lean(),
               -kDappleSlant * n.xz / max(wall, 1e-3), smoothstep(0.3, 0.8, wall));
  let q = world.xz - up * h + n.xz * 0.15;
  let over = smoothstep(-0.15, 0.35, sheet_inside(q));
  let strength = looks * over * exp(-h / kDappleFade) * (1.0 - smoothstep(0.7, 1.0, h / kDappleTop));
  if (strength <= 0.003) {
    discard;
    return DappleOut();
  }
  let foot = max(length(dx), length(dy));
  let net = net_over(q, 1.5 * h * sqrt(1.0 + dot(up, up)), foot);
  // The water only ever adds light to a room: its threads run over the wall, and between them the
  // wall is as it was, never darker.
  let over_floor = max(net - kDappleFloor, 0.0);
  let thread = over_floor / (1.0 + kDappleSoft * over_floor);
  let share = select(-body.wind.w, body.sun.x, body.wind.w > 0.0);
  let lit = strength * min(share, 1.0) * kDapple * thread;
  var out: DappleOut;
  out.colour = vec4f(vec3f(1.0 + lit), 1.0);
  out.motion = vec4f(0.0);
  return out;
}
