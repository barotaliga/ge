// THE LAVA'S MAPS (render/lava.hpp), over the one tile every pool shares.
//
// `cs_map`: the four rafts nearest each texel's middle (their edges, not their middles), so a pixel
// asks four rafts and not a thousand. Read through cells a raft's reach wide.
//
// `cs_heat`: what the melt remembers, one step. x its HEAT: 1 fresh melt, 0 a skin gone dark. It is
// carried by the melt, kept hot under a raft (rock is a good lid), laid bare as the raft moves off
// and cooling from then on as a hot face does, faster the hotter it is; where the melt wells up it
// comes fresh. y the surface's HEIGHT (m) and z its rate (m/s): a thick liquid's, so a blow's ring
// runs out a metre or two and is gone. w how long the melt has lain open, for its film.
#include "render/wgsl/lava_rafts.wgsl"

struct Stamp {
  at: vec4f,    // x, z, radius (m), heat
  push: vec4f,  // m/s
}

@group(0) @binding(0) var<uniform> lake: LavaLakeRow;
@group(0) @binding(1) var<storage, read> rafts: array<RaftRow>;
@group(0) @binding(2) var<storage, read> cells: array<u32>;  // cells a side, then starts, then rows
@group(0) @binding(3) var<storage, read> stamps: array<Stamp>;
@group(0) @binding(4) var melt_motion: texture_2d<f32>;
@group(0) @binding(5) var heat_in: texture_2d<f32>;
@group(0) @binding(6) var map_in: texture_2d<f32>;
@group(0) @binding(7) var tile_repeat: sampler;
@group(0) @binding(8) var field_out: texture_storage_2d<rgba16float, write>;

@compute @workgroup_size(8, 8)
fn cs_map(@builtin(global_invocation_id) id: vec3u) {
  let p = (vec2f(id.xy) + 0.5) * (kLavaTile / kLavaMapSide);
  let n = i32(cells[0]);
  let c = min(vec2i(p * f32(n) / kLavaTile), vec2i(n - 1));
  var ids = vec4f(-1.0);
  var near = vec4f(9.0);
  for (var y = -1; y <= 1; y++) {
    for (var x = -1; x <= 1; x++) {
      let at = u32((c.y + y + n) % n) * u32(n) + u32((c.x + x + n) % n);
      let last = cells[at + 2u];
      for (var k = cells[at + 1u]; k < last; k++) {
        let i = cells[u32(n * n) + 2u + k];
        let r = rafts[i].at;
        let d = length(tile_gap(r.xy, p)) - r.z;
        if (d >= near.w || d > 0.7) {
          continue;
        }
        let v = f32(i);
        if (d < near.x) {
          near = vec4f(d, near.xyz);
          ids = vec4f(v, ids.xyz);
        } else if (d < near.y) {
          near = vec4f(near.x, d, near.yz);
          ids = vec4f(ids.x, v, ids.yz);
        } else if (d < near.z) {
          near = vec4f(near.xy, d, near.z);
          ids = vec4f(ids.xy, v, ids.z);
        } else {
          near.w = d;
          ids.w = v;
        }
      }
    }
  }
  textureStore(field_out, id.xy, ids);
}

@compute @workgroup_size(8, 8)
fn cs_heat(@builtin(global_invocation_id) id: vec3u) {
  let side = i32(textureDimensions(field_out).x);
  let texel = kLavaTile / f32(side);
  let p = (vec2f(id.xy) + 0.5) * texel;
  let dt = lake.step.x;
  let m = textureSampleLevel(melt_motion, tile_repeat, p / kLavaTile, 0.0);
  let was = textureSampleLevel(heat_in, tile_repeat, (p - m.xy * dt) / kLavaTile, 0.0);
  let c = vec2i(id.xy);
  let here = textureLoad(heat_in, c, 0);
  let e = textureLoad(heat_in, vec2i((c.x + 1) % side, c.y), 0).y;
  let w = textureLoad(heat_in, vec2i((c.x + side - 1) % side, c.y), 0).y;
  let s = textureLoad(heat_in, vec2i(c.x, (c.y + 1) % side), 0).y;
  let n = textureLoad(heat_in, vec2i(c.x, (c.y + side - 1) % side), 0).y;
  let ids = textureLoad(map_in, vec2i(p * (kLavaMapSide / kLavaTile)), 0);
  let raft = raft_over(p, ids, 0.0);
  let under = smoothstep(-0.03, 0.05, raft.s);
  var heat = was.x;
  var open = was.w;
  // Under a raft the melt stays molten; laid bare it cools as a hot face does.
  heat += under * (1.0 - heat) * min(1.0, dt * 1.2);
  heat -= (1.0 - under) * dt * (0.007 + 0.15 * heat * heat * heat);
  open = mix(open + dt * 0.12, 0.0, min(1.0, under * dt * 3.0));
  // Fresh melt where it wells up.
  let up = clamp(m.z - 0.35, 0.0, 2.0) * (1.0 - under);
  heat += (1.0 - heat) * min(1.0, dt * 0.28 * up);
  open *= 1.0 - min(1.0, dt * 0.5 * up);
  // A map worked in anew takes strides too long for the surface to follow: it starts flat.
  if (dt > 0.1) {
    let start = select(heat, 0.75, here.x == 0.0 && here.w == 0.0);
    textureStore(field_out, id.xy, vec4f(clamp(start, 0.0, 1.0), 0.0, 0.0, clamp(open, 0.001, 4.0)));
    return;
  }
  // The surface: a wave held back by the melt's thickness.
  var h = here.y;
  var v = here.z;
  let lap = (e + w + s + n - 4.0 * h) / (texel * texel);
  v += dt * (1.1 * lap - 5.0 * h - 2.4 * v);
  let count = u32(lake.step.y);
  for (var k = 0u; k < count; k++) {
    let st = stamps[k];
    let d = length(tile_gap(st.at.xy, p));
    let r = st.at.z;
    if (d > 2.2 * r) {
      continue;
    }
    // Torn, not round: its edge runs in and out by the place it struck.
    let way = tile_gap(p, st.at.xy) / max(d, 1e-3);
    let torn = sin(3.0 * way.x + 7.0 * way.y + 5.0 * st.at.x) * sin(6.0 * way.x - 4.0 * way.y + 3.0 * st.at.y);
    let u = d / r * (1.0 + 0.28 * torn);
    heat = max(heat, st.at.w * (1.0 - smoothstep(0.55, 1.15, u)));
    open *= smoothstep(0.5, 1.2, u);
    // A blow moves no melt away: what it pushes down comes up round it.
    v += st.push.x * (1.0 - u * u) * exp(-u * u);
  }
  h = clamp(h + dt * v, -0.35, 0.35);
  textureStore(field_out, id.xy, vec4f(clamp(heat, 0.0, 1.0), h, clamp(v, -6.0, 6.0),
                                       clamp(open, 0.0, 4.0)));
}
