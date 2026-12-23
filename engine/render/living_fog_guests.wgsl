// WHAT THE AIR SEES OF THE GUESTS (render/living_fog.hpp): a cell near a rocket or a blast asks by
// three rays, from three places in it, whether the light reaches it. A lane traces one ray and no
// more: a GPU waits for its slowest lane, so a cell that asked about fourteen rockets one ray after
// another made the whole pass wait for forty-two.
//
// ge:summary Air cells ask by rays which moving lights they see, three bits a guest
// ge:keywords living-fog guest-lamp rocket-glow air-cell visibility rays compute
// ge:skill render
#include "render/wgsl/trace.wgsl"
#include "render/wgsl/relight_types.wgsl"
#include "render/wgsl/living_fog_types.wgsl"

@group(0) @binding(0) var<uniform> fa: FogAir;
@group(0) @binding(1) var<uniform> info: RelightInfo;
@group(0) @binding(2) var<storage, read> jobs: array<u32>;  // how many, then cell | guest << 28
@group(0) @binding(3) var<storage, read> cells: array<AirCell>;
@group(0) @binding(4) var<storage, read_write> views: array<atomic<u32>>;

const kPlaces = array<vec3f, 3>(vec3f(0.3, 0.24, -0.27), vec3f(-0.31, -0.05, 0.02), vec3f(0.03, -0.28, 0.3));

@compute @workgroup_size(64)
fn seen_main(@builtin(global_invocation_id) id: vec3u) {
  let job = id.x / 3u;
  let ray = id.x % 3u;
  if (job >= jobs[0]) {
    return;
  }
  let i = jobs[1u + job] & 0xfffffffu;
  let g = jobs[1u + job] >> 28u;
  let nx = fa.air_n.x;
  let ny = fa.air_n.y;
  let at = vec3f(vec3u(i % nx, i / nx % ny, i / nx / ny));
  // The place drawn in from the walls beside the cell.
  let a = unpack4x8unorm(cells[i].wall_a) * (255.0 / 64.0);
  let z = unpack4x8unorm(cells[i].wall_b) * (255.0 / 64.0);
  var places = kPlaces;
  let place = clamp(places[ray], -0.8 * vec3f(a.x, a.z, z.x), 0.8 * vec3f(a.y, a.w, z.y));
  let o = fa.air_lo.xyz + (at + 0.5 + place) * fa.air_lo.w;
  let to = info.guests[g].pos - o;
  let len = max(length(to), 1e-5);
  let bit = view_bit(g, ray);
  if (trace_any(o, to / len, 0.0, max(len - max(info.guests[g].radius, 0.05), 0.0))) {
    atomicAnd(&views[2u * i + bit.x], ~bit.y);
  } else {
    atomicOr(&views[2u * i + bit.x], bit.y);
  }
}
