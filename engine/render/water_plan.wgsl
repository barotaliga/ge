// WHERE A SHEET'S WALLS ARE (render/water_plan.hpp, "water.plan"): off the outline of the water at
// its level (straight pieces, any order), a map over its plan of the way to the nearest wall and
// how far inside the water a place is. A wall's image (render/water_sheet.wgsl's `cs_walls`) is
// twice that way from the place, so a map coarser than the sheet still gives a straight wall
// exactly. Made once a sheet's bodies change.
//
// ge:summary The water's walls as a map: the way to the nearest wall and the signed distance
// ge:keywords water sheet walls plan signed-distance outline winding nearest compute
// ge:skill render water
// ge:test tests/render_water_plan_test.cpp
#include "render/wgsl/water_sheet_types.wgsl"

@group(0) @binding(0) var<uniform> step: SheetStep;
@group(0) @binding(1) var<storage, read> walls: array<vec4f>;  // each a piece: x0, z0, x1, z1
@group(0) @binding(2) var out: texture_storage_2d<rgba16float, write>;

@compute @workgroup_size(8, 8)
fn cs_main(@builtin(global_invocation_id) id: vec3u) {
  if (any(id.xy >= textureDimensions(out))) {
    return;
  }
  let p = step.plan.xy + (vec2f(id.xy) + 0.5) * step.plan.z;
  var way = vec2f(1e3, 0.0);
  var best = 1e6;
  var turns = 0.0;  // the outline's winding round the place: a turn inside, none outside
  let n = u32(step.info.y);
  for (var i = 0u; i < n; i++) {
    let a = walls[i].xy - p;
    let b = walls[i].zw - p;
    let e = b - a;
    let q = a + e * clamp(-dot(a, e) / max(dot(e, e), 1e-12), 0.0, 1.0);
    let d = dot(q, q);
    if (d < best) {
      best = d;
      way = q;
    }
    turns += atan2(a.x * b.y - a.y * b.x, dot(a, b));
  }
  let inside = abs(turns) > 3.14159265;
  let d = min(sqrt(best), 1e3);
  textureStore(out, id.xy, vec4f(way, select(-d, d, inside), 1.0));
}
