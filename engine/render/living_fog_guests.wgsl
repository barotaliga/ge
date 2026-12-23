// WHAT THE AIR SEES OF THE GUESTS (render/living_fog.hpp): each cell near a rocket or a blast asks by
// three rays, from three places in it, whether the light reaches it. A cell on the list with no
// guest left near it forgets.
//
// ge:summary Air cells ask by rays which moving lights they see, two bits a guest
// ge:keywords living-fog guest-lamp rocket-glow air-cell visibility rays compute
// ge:skill render
#include "render/wgsl/trace.wgsl"
#include "render/wgsl/relight_types.wgsl"
#include "render/wgsl/living_fog_types.wgsl"

@group(0) @binding(0) var<uniform> fa: FogAir;
@group(0) @binding(1) var<uniform> info: RelightInfo;
@group(0) @binding(2) var<storage, read> jobs: array<u32>;  // how many, then the cells
@group(0) @binding(3) var<storage, read> cells: array<AirCell>;
@group(0) @binding(4) var<storage, read_write> views: array<u32>;

const kPlaces = array<vec3f, 3>(vec3f(0.3, 0.24, -0.27), vec3f(-0.31, -0.05, 0.02), vec3f(0.03, -0.28, 0.3));

@compute @workgroup_size(64)
fn seen_main(@builtin(global_invocation_id) id: vec3u) {
  if (id.x >= jobs[0]) {
    return;
  }
  let i = jobs[1u + id.x];
  let nx = fa.air_n.x;
  let ny = fa.air_n.y;
  let at = vec3f(vec3u(i % nx, i / nx % ny, i / nx / ny));
  let middle = fa.air_lo.xyz + (at + 0.5) * fa.air_lo.w;
  var out = 0u;
  if ((cells[i].more >> 24u) == 255u) {
    // The places drawn in from the walls beside the cell.
    let a = unpack4x8unorm(cells[i].wall_a) * (255.0 / 64.0);
    let z = unpack4x8unorm(cells[i].wall_b) * (255.0 / 64.0);
    let lo = -0.8 * vec3f(a.x, a.z, z.x);
    let hi = 0.8 * vec3f(a.y, a.w, z.y);
    var places = kPlaces;
    for (var g = 0u; g < 15u; g++) {
      let l = info.guests[g];
      let reach = select(1e9, 1.0 / max(l.inv_reach, 1e-6), l.inv_reach > 0.0) + fa.air_lo.w;
      let to = l.pos - middle;
      if (dot(l.colour, vec3f(1.0)) <= 0.0 || dot(to, to) > reach * reach) {
        continue;
      }
      var see = 0u;
      for (var k = 0u; k < 3u; k++) {
        let o = middle + clamp(places[k], lo, hi) * fa.air_lo.w;
        let d = l.pos - o;
        let len = max(length(d), 1e-5);
        see += select(1u, 0u, trace_any(o, d / len, 0.0, max(len - max(l.radius, 0.05), 0.0)));
      }
      out |= see << (2u * g);
    }
  }
  views[i] = out;
}
