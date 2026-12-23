// WHAT THE MELT GIVES THE AIR OVER A POOL (render/lava_air.hpp), a map over the pool and a margin of
// nothing round it, with mips: how brightly each cell shines up (r, 1 the hottest melt), how much
// smoke it gives off (g, 0..1), how open it lies to the air (b) and how high that air stands (a,
// m). It reads the lake as it stands this frame (its rafts and its heat map), so the smoke rises
// and glows over the melt that is open now and lies dark over a raft. A mip up is the melt as seen
// from higher: a point of the air reads the one as wide as its own height.
#include "render/wgsl/lava_rafts.wgsl"

struct AirMapRow {
  box: vec4f,   // the pool's x0, z0, x1, z1 (m)
  map: vec4f,   // the map's corner x, z (m), a cell's width (m), the melt's kelvin
  tile: vec4f,  // the pool's offset onto its lake's tile (m), the frame past the last step (s), 0
  tops: vec4f,  // the tops' cells across x and z (0: all open), the air's height (m), 0
}

@group(0) @binding(0) var<uniform> row: AirMapRow;
@group(0) @binding(1) var<storage, read> rafts: array<RaftRow>;
@group(0) @binding(2) var<storage, read> tops: array<u32>;  // a cell a byte, x fastest
@group(0) @binding(3) var raft_map: texture_2d<f32>;
@group(0) @binding(4) var heat_map: texture_2d<f32>;
@group(0) @binding(5) var tile_repeat: sampler;
@group(0) @binding(6) var map_out: texture_storage_2d<rgba16float, write>;

const kTopStep = 0.05;  // m: render/lava_air.hpp's kAirTopStep

// How high the air stands over a cell of the tops, m: none outside them.
fn top_cell(i: i32, j: i32) -> f32 {
  let n = vec2i(row.tops.xy);
  if (i < 0 || j < 0 || i >= n.x || j >= n.y) {
    return 0.0;
  }
  let k = u32(j * n.x + i);
  let b = (tops[k / 4u] >> (8u * (k % 4u))) & 255u;
  return select(f32(b) * kTopStep, row.tops.z, b == 255u);
}

// The open share and the height at a world point: the four cells round it blended.
fn air_over(w: vec2f) -> vec2f {
  if (row.tops.x < 0.5) {
    return vec2f(1.0, row.tops.z);
  }
  let c = (w - row.box.xy) / max(row.box.zw - row.box.xy, vec2f(1e-3)) * row.tops.xy - 0.5;
  let f = floor(c);
  let t = c - f;
  let i = i32(f.x);
  let j = i32(f.y);
  let h = vec4f(top_cell(i, j), top_cell(i + 1, j), top_cell(i, j + 1), top_cell(i + 1, j + 1));
  let k = vec4f((1.0 - t.x) * (1.0 - t.y), t.x * (1.0 - t.y), (1.0 - t.x) * t.y, t.x * t.y);
  let open = k * step(vec4f(0.02), h);
  let share = open.x + open.y + open.z + open.w;
  return vec2f(share, dot(open, h) / max(share, 1e-4));
}

// The light and the smoke the lake sends up at the tile's point `p`, both 0..1. The light is a
// black body's red against the hottest melt's, at the temperatures lava.wgsl draws.
fn sent_up(p: vec2f) -> vec2f {
  let side = vec2i(textureDimensions(raft_map));
  let ids = textureLoad(raft_map, vec2i(fract(p / kLavaTile) * vec2f(side)) % side, 0);
  let hit = raft_over(p, ids, row.tile.z);
  let f = textureSampleLevel(heat_map, tile_repeat, p / kLavaTile, 0.0);
  let core = row.map.w;
  let heat = clamp(f.x + 0.35 * exp(min(hit.s, 0.0) / 0.045), 0.0, 1.0);
  let cool = 1.0 - heat;
  let kelvin = core + 40.0 * (heat - 0.5) - 165.0 * cool * sqrt(cool) - 0.4 * (45.0 + 185.0 * cool);
  let melt = exp(-23980.0 * (1.0 / kelvin - 1.0 / core));
  var rock = 0.03;
  var warm = 0.05;
  if (hit.id >= 0) {
    let r = rafts[u32(hit.id)];
    let struck = clamp(r.sink.z, 0.0, 1.0);
    let young = exp(-3.5 * r.at.w);
    rock += 0.18 * struck + 0.08 * young + 0.25 * exp(-max(hit.s, 0.0) / 0.05);
    warm += 0.35 * struck + 0.15 * young;
  }
  let on = smoothstep(-0.02, 0.02, hit.s);
  return mix(vec2f(melt, smoothstep(0.3, 0.95, heat)), vec2f(rock, warm), on);
}

@compute @workgroup_size(8, 8)
fn cs_map(@builtin(global_invocation_id) id: vec3u) {
  let cell = row.map.z;
  let w = row.map.xy + (vec2f(id.xy) + 0.5) * cell;
  let gap = max(row.box.xy - w, w - row.box.zw);
  let inside = clamp(0.5 - max(gap.x, gap.y) / cell, 0.0, 1.0);
  if (inside <= 0.0) {
    textureStore(map_out, id.xy, vec4f(0.0, 0.0, 0.0, row.tops.z));
    return;
  }
  let air = air_over(w);
  var sum = vec2f(0.0);
  for (var k = 0; k < 9; k++) {
    let o = (vec2f(f32(k % 3), f32(k / 3)) - 1.0) * (cell / 3.0);
    sum += sent_up(w + o + row.tile.xy);
  }
  let open = inside * air.x;
  textureStore(map_out, id.xy, vec4f(sum / 9.0 * open, open, air.y));
}

@group(0) @binding(0) var half_out: texture_storage_2d<rgba16float, write>;
@group(0) @binding(1) var half_in: texture_2d<f32>;

@compute @workgroup_size(8, 8)
fn cs_half(@builtin(global_invocation_id) id: vec3u) {
  let c = vec2i(id.xy) * 2;
  let sum = textureLoad(half_in, c, 0) + textureLoad(half_in, c + vec2i(1, 0), 0) +
            textureLoad(half_in, c + vec2i(0, 1), 0) + textureLoad(half_in, c + vec2i(1, 1), 0);
  textureStore(half_out, id.xy, 0.25 * sum);
}
