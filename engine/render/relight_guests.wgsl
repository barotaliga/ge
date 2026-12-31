// THE GUESTS' VIEW (render/relight.hpp): a lamp that moves (a rocket, a blast, a muzzle's flash)
// asks each tile near it what it can see. One workgroup a tile, and only for the guests that have
// gone some way since the tile last asked: a blast that stands still is traced once, however long it
// burns. A few rays round the tile's rim and through its middle come first; where they agree the
// whole tile is lit or dark, where they don't a shadow's edge crosses it and every point sends rays
// to a round of places over the guest. The shares land in a page the world's shader reads as it does
// a still lamp's, and each guest's mean over the tile feeds the bounce. A beam that only turned sends
// no ray: its tiles take their means anew from the shares they have.
//
// ge:summary Moving lamps' shadows by tile: rays from a tile's points to the guests near it
// ge:keywords relight guest-lamp rocket-light muzzle-flash moving-light visibility compute rays
// ge:keywords kept-shadow spot-beam
// ge:skill render
#include "render/wgsl/trace.wgsl"
#include "render/wgsl/relight_types.wgsl"

struct Sheet {
  u: vec4f,
  v: vec4f,
  n: vec4f,  // w: the plane's distance
}

@group(0) @binding(0) var<uniform> info: RelightInfo;
// A tile; the guests it is lit by, 4 bits each, and the channels to trace again (a bit each, from
// bit 16; kDrop: it is lit by none any more); its page.
@group(0) @binding(1) var<storage, read> jobs: array<vec4u>;
@group(0) @binding(2) var<storage, read> grounds: array<vec4u>;  // two a tile: sheet, x, y, albedo; shares
@group(0) @binding(3) var<storage, read> sheets: array<Sheet>;
@group(0) @binding(4) var<storage, read> book: array<u32>;
// A tile's guests and page, the nodes' bounce, then each page's shares as they were last traced.
@group(0) @binding(5) var<storage, read_write> live: array<u32>;
@group(0) @binding(6) var<storage, read_write> means: array<vec4f>;  // a tile's mean of each guest's light
@group(0) @binding(7) var pages: texture_storage_2d<rgba8unorm, write>;

const kUnseen = 1u << 31u;  // on a job's tile: the frame doesn't show it, only its bounce is wanted
const kDrop = 1u << 20u;
const kFew = 24u;  // points a tile may have and still send a ray from each at once

// Eight places over a disc of 1, no two at one height or one width, so an edge passes them one by
// one whichever way it runs; the first four are spread over all of it by themselves. The same for
// every point: turned by a point's own noise, a wide soft edge breaks up into blotches.
const kDisc = array<vec2f, 8>(vec2f(-0.875, 0.125), vec2f(0.875, -0.125), vec2f(-0.375, 0.875),
                              vec2f(0.375, -0.875), vec2f(-0.625, -0.625), vec2f(0.625, 0.625),
                              vec2f(-0.125, -0.375), vec2f(0.125, 0.375));

var<workgroup> share: array<vec4f, 81>;
var<workgroup> light: array<vec4f, 81>;
var<workgroup> mixed: array<atomic<u32>, 4>;

fn open_to(o: vec3f, target_pt: vec3f, radius: f32) -> bool {
  let d = target_pt - o;
  let len = length(d);
  return !trace_any(o, d / max(len, 1e-5), 0.0, max(len - radius, 0.0));
}

fn used(tile: u32, i: u32) -> bool {
  return ((book[info.counts.z + tile * kRelightTileWords + 13u + (i >> 5u)] >> (i & 31u)) & 1u) != 0u;
}

// The points asked first: every second round the rim, so no shadow comes in unseen, and a knight's
// step apart inside it, so none a point wide runs through.
fn first_asked(at: vec2u) -> bool {
  let rim = any(at == vec2u(0u)) || any(at == vec2u(8u));
  return select((at.x + 2u * at.y) % 5u == 0u, ((at.x + at.y) & 1u) == 0u, rim);
}

// The shares at point `i`, evened out in a wide soft edge: eight rays make steps, and a step between
// two dark points shows. It is a wide one where half the points around are partly lit; beside a sharp
// edge fewer are, and it stays sharp. A point on the rim is mixed along the rim alone, where the tile
// beside has the same points and answers alike.
fn evened(i: u32, again: u32) -> vec4f {
  var out = share[i];
  let at = vec2i(vec2u(i % 9u, i / 9u));
  let step = select(vec2i(1), vec2i(0), (at == vec2i(0)) | (at == vec2i(8)));
  var total = vec4f(0.0);
  var weight = 0.0;
  var around = 0.0;
  var partly = vec4f(0.0);
  for (var y = -step.y; y <= step.y; y++) {
    for (var x = -step.x; x <= step.x; x++) {
      let j = u32((at.y + y) * 9 + at.x + x);
      if (light[j].x < 0.0) {
        continue;
      }
      let w = f32((2 - abs(x)) * (2 - abs(y)));
      total += share[j] * w;
      weight += w;
      if (j != i) {
        around += 1.0;
        partly += select(vec4f(0.0), vec4f(1.0), (share[j] > vec4f(0.0)) & (share[j] < vec4f(1.0)));
      }
    }
  }
  for (var k = 0u; k < 4u; k++) {
    // One kept from before is even already.
    if (((again >> k) & 1u) != 0u && around > 0.0 && 2.0 * partly[k] >= around) {
      out[k] = total[k] / weight;
    }
  }
  return out;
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
  let names = jobs[job].y & 0xffffu;
  let again = (jobs[job].y >> 16u) & 15u;
  let page = jobs[job].z;
  if ((jobs[job].y & kDrop) != 0u) {
    if (i == 0u) {
      live[2u * tile] = 0u;
    }
    return;
  }
  let ground = grounds[2u * tile];
  let s = sheets[ground.x];
  let cell = vec2f(vec2i(ground.yz) * 8 + vec2i(at.xy)) * info.sizes_c.y;
  // The plane's nearest point to the origin, then across it.
  let p = s.n.xyz * s.n.w + s.u.xyz * cell.x + s.v.xyz * cell.y;
  let o = p + s.n.xyz * 0.02;
  let words = info.counts.z + tile * kRelightTileWords + 13u;
  let points = countOneBits(book[words]) + countOneBits(book[words + 1u]) + countOneBits(book[words + 2u]);
  // A tile out of sight: every fifth point, and no edges.
  let mine = used(tile, i) && (!unseen || (at.x + 2u * at.y) % 5u == 0u);
  let first = mine && (unseen || points <= kFew || first_asked(at.xy));
  let slot = info.counts.w + page * 81u + i;
  var got = unpack4x8unorm(live[slot]);
  for (var k = 0u; k < 4u; k++) {
    let who = (names >> (k * 4u)) & 15u;
    if (who == 15u || ((again >> k) & 1u) == 0u) {
      continue;
    }
    got[k] = 0.0;
    if (first) {
      let g = info.guests[who];
      if (dot(g.pos - p, s.n.xyz) > 0.0 && open_to(o, g.pos, g.radius)) {
        got[k] = 1.0;
      }
      atomicOr(&mixed[k], select(1u, 2u, got[k] > 0.5));
    }
  }
  workgroupBarrier();
  var lit = vec4f(0.0);
  for (var k = 0u; k < 4u; k++) {
    let who = (names >> (k * 4u)) & 15u;
    if (who == 15u) {
      got[k] = 0.0;
      continue;
    }
    if (!mine) {
      continue;
    }
    let g = info.guests[who];
    let to = g.pos - p;
    let dist = max(length(to), 1e-4);
    let off = dot(to, s.n.xyz);
    if (((again >> k) & 1u) != 0u && !unseen) {
      let found = atomicLoad(&mixed[k]);
      if (found == 1u || found == 2u) {
        got[k] = f32(found - 1u);
      } else if (off > 0.0) {
        let w = to / dist;
        let ax = normalize(cross(select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(w.y) > 0.9), w));
        let ay = cross(w, ax);
        // A blast has no hard edge, and the points are a hand apart: at least a hand's softness.
        let size = min(max(g.radius, 0.5 * info.sizes_c.y * dist), 0.35);
        let across = ax * size;
        let up = ay * size;
        var open = 0.0;
        var sent = 4u;
        var disc = kDisc;
        for (var r = 0u; r < sent; r++) {
          open += select(0.0, 1.0, open_to(o, g.pos + across * disc[r].x + up * disc[r].y, g.radius));
          if (r == 3u && open > 0.0 && open < 4.0) {
            sent = 8u;  // an edge runs through it: a finer share
          }
        }
        got[k] = open / f32(sent);
      }
    }
    let q = dist * g.inv_reach;
    let q4 = q * q * q * q;
    let fall = max(1.0 - q4, 0.0) * max(1.0 - q4, 0.0) / (dist * dist + g.near2);
    // The cone is in the mean alone: the shares kept in the page hold however the beam turns.
    lit[k] = fall * relight_cone(g, to / dist) * max(relight_facing(g, off, dist), 0.0) * got[k];
  }
  share[i] = got;
  light[i] = select(vec4f(-1.0), lit, mine);
  workgroupBarrier();
  var near = i;
  if (!mine && !unseen) {  // nothing is asked from here: what the nearest that is saw
    var best = 1000.0;
    for (var j = 0u; j < 81u; j++) {
      let d = vec2f(f32(j % 9u), f32(j / 9u)) - vec2f(at.xy);
      let far = dot(d, d);
      if (light[j].x >= 0.0 && far < best) {
        best = far;
        near = j;
      }
    }
  }
  let out = select(evened(near, again), got, unseen);
  live[slot] = pack4x8unorm(out);
  let row = 1u << kRelightPageShift;
  textureStore(pages, vec2u(page % row, page / row) * 9u + at.xy, out);
  if (i == 0u) {
    var sum = vec4f(0.0);
    var asked = 0.0;
    for (var j = 0u; j < 81u; j++) {
      if (light[j].x >= 0.0) {
        sum += light[j];
        asked += 1.0;
      }
    }
    means[tile] = sum / max(asked, 1.0);
    live[2u * tile] = 1u;
    live[2u * tile + 1u] = (page << 16u) | names;
  }
}
