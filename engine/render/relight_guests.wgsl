// THE GUESTS' VIEW (render/relight.hpp): a lamp that moves (a rocket, a blast, a muzzle's flash)
// asks each tile near it what it can see, this frame. One workgroup a tile: 9 x 9 rays to each guest
// through the world's tree; where the first rays disagree a shadow edge crosses the tile, and more
// go to points over the guest's disc. The shares land in a page the world's shader reads as it does
// a still lamp's, and the tile's mean light feeds the bounce.
//
// ge:summary Moving lamps' shadows by tile: rays from a tile's points to the guests near it
// ge:keywords relight guest-lamp rocket-light muzzle-flash moving-light visibility compute rays
// ge:skill render
#include "render/wgsl/trace.wgsl"
#include "render/wgsl/relight_types.wgsl"

struct Sheet {
  u: vec4f,
  v: vec4f,
  n: vec4f,  // w: the plane's distance
}

@group(0) @binding(0) var<uniform> info: RelightInfo;
@group(0) @binding(1) var<storage, read> jobs: array<vec2u>;     // a tile; its guests, 4 bits each
@group(0) @binding(2) var<storage, read> grounds: array<vec4u>;  // two a tile: sheet, x, y, albedo; shares
@group(0) @binding(3) var<storage, read> sheets: array<Sheet>;
@group(0) @binding(4) var<storage, read> book: array<u32>;
@group(0) @binding(5) var<storage, read_write> live: array<u32>;
@group(0) @binding(6) var<storage, read_write> means: array<vec4f>;
@group(0) @binding(7) var pages: texture_storage_2d<rgba8unorm, write>;

const kUnseen = 1u << 31u;  // on a job's tile: the frame doesn't show it, only its bounce is wanted

var<workgroup> share: array<vec4f, 81>;
var<workgroup> light: array<vec4f, 81>;
var<workgroup> mixed: array<atomic<u32>, 4>;

fn turn_of(p: vec2u, k: u32) -> f32 {
  var h = p.x * 374761393u + p.y * 668265263u + k * 2246822519u;
  h = (h ^ (h >> 13u)) * 1274126177u;
  return f32((h ^ (h >> 16u)) & 1023u) / 1023.0;
}

fn open_to(o: vec3f, target_pt: vec3f, radius: f32) -> bool {
  let d = target_pt - o;
  let len = length(d);
  return !trace_any(o, d / max(len, 1e-5), 0.0, max(len - radius, 0.0));
}

fn used(tile: u32, i: u32) -> bool {
  return ((book[info.counts.z + tile * kRelightTileWords + 13u + (i >> 5u)] >> (i & 31u)) & 1u) != 0u;
}

@compute @workgroup_size(9, 9)
fn guests_main(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_id) at: vec3u,
               @builtin(local_invocation_index) i: u32) {
  let job = group.x + group.y * 256u;
  if (job >= info.info.y) {
    return;
  }
  let tile = jobs[job].x & ~kUnseen;
  let unseen = jobs[job].x >= kUnseen;
  let names = jobs[job].y;
  let ground = grounds[2u * tile];
  let s = sheets[ground.x];
  let cell = vec2f(vec2i(ground.yz) * 8 + vec2i(at.xy)) * info.sizes_c.y;
  // The plane's nearest point to the origin, then across it.
  let p = s.n.xyz * s.n.w + s.u.xyz * cell.x + s.v.xyz * cell.y;
  let o = p + s.n.xyz * 0.02;
  // A tile out of sight: every fifth point, a knight's step apart, and no soft edges.
  let mine = used(tile, i) && (!unseen || (at.x + 2u * at.y) % 5u == 0u);
  var got = vec4f(0.0);
  if (mine) {
    for (var k = 0u; k < 4u; k++) {
      let who = (names >> (k * 4u)) & 15u;
      if (who == 15u) {
        continue;
      }
      let g = info.guests[who];
      if (dot(g.pos - p, s.n.xyz) > 0.0 && open_to(o, g.pos, g.radius)) {
        got[k] = 1.0;
      }
      atomicOr(&mixed[k], select(1u, 2u, got[k] > 0.5));
    }
  }
  workgroupBarrier();
  var lit = vec3f(0.0);
  if (mine) {
    for (var k = 0u; k < 4u; k++) {
      let who = (names >> (k * 4u)) & 15u;
      if (who == 15u) {
        continue;
      }
      let g = info.guests[who];
      let to = g.pos - p;
      let dist = max(length(to), 1e-4);
      if (!unseen && atomicLoad(&mixed[k]) == 3u && dot(to, s.n.xyz) > 0.0) {
        let w = to / dist;
        let ax = normalize(cross(select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(w.y) > 0.9), w));
        let ay = cross(w, ax);
        // A blast has no hard edge, and the points are a hand apart: at least a hand's softness.
        let size = max(g.radius, 0.5 * info.sizes_c.y * dist);
        var open = 0.0;
        for (var r = 0u; r < 8u; r++) {
          let a = (f32(r) + turn_of(at.xy, k)) * 2.39996323;
          let d = sqrt((f32(r) + 0.5) / 8.0) * min(size, 0.35);
          open += select(0.0, 1.0, open_to(o, g.pos + (ax * cos(a) + ay * sin(a)) * d, g.radius));
        }
        got[k] = open / 8.0;
      }
      let q = dist * g.inv_reach;
      let q4 = q * q * q * q;
      let fall = max(1.0 - q4, 0.0) * max(1.0 - q4, 0.0) / (dist * dist + g.near2);
      lit += g.colour * fall * max(relight_facing(g, dot(to, s.n.xyz), dist), 0.0) * got[k];
    }
  }
  share[i] = got;
  light[i] = vec4f(lit, select(0.0, 1.0, mine));
  workgroupBarrier();
  var out = got;
  if (!mine) {  // no face reads this point: what the nearest that one does saw
    var best = 1000.0;
    for (var j = 0u; j < 81u; j++) {
      let d = vec2f(f32(j % 9u), f32(j / 9u)) - vec2f(at.xy);
      let far = dot(d, d);
      if (light[j].w > 0.5 && far < best) {
        best = far;
        out = share[j];
      }
    }
  }
  let row = info.rows.x;
  textureStore(pages, vec2u(job % row, job / row) * 9u + at.xy, out);
  if (i == 0u) {
    var sum = vec4f(0.0);
    for (var j = 0u; j < 81u; j++) {
      sum += light[j];
    }
    means[tile] = vec4f(sum.rgb / max(sum.w, 1.0), bitcast<f32>(info.counts.w));
    live[2u * tile] = info.counts.w;
    live[2u * tile + 1u] = (job << 16u) | names;
  }
}
