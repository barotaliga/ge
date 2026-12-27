// THE LIVE BOUNCE (render/relight.hpp): what the lamps' changes and the guests add to the light that
// bounces round a room, over what the field was built with. Two passes, a frame each, over links worked
// out once: in one frame every tile sends on what it now gets more (or less) of, in the next every
// tile corner sums what the tiles it sees send it. The corners' light goes back into the tiles after
// that, so every second frame the light goes round once more.
//
// ge:summary The live bounce: tiles send their change of light, corners gather it over links
// ge:keywords relight bounce radiosity delta links indirect-light flicker rocket-light compute
// ge:skill render
#include "render/wgsl/relight_types.wgsl"

@group(0) @binding(0) var<uniform> info: RelightInfo;
@group(0) @binding(1) var<storage, read> grounds: array<vec4u>;
@group(0) @binding(2) var<storage, read> book: array<u32>;
@group(0) @binding(3) var<storage, read> changes: array<vec4f>;  // a lamp's colour now less its own
@group(0) @binding(4) var<storage, read> means: array<vec4f>;    // the mean of each guest's light a tile
@group(0) @binding(5) var<storage, read> links: array<u32>;      // nodes + 1 firsts, then the links
@group(0) @binding(6) var<storage, read_write> live: array<u32>;
@group(0) @binding(7) var<storage, read_write> sent: array<vec2u>;
// Doorways (render/relight_doors.cpp): the head, then what is seen through one, the tiles lit
// through one and their lamps.
@group(0) @binding(8) var<storage, read> gates: array<vec4u>;

fn lights(s: vec2u) -> vec3f {
  return vec3f(unpack2x16float(s.x), unpack2x16float(s.y).x);
}

fn packed(e: vec3f) -> vec2u {
  return vec2u(pack2x16float(e.rg), pack2x16float(vec2f(e.b, 0.0)));
}

// The map's gain on tile record `rec`, over its corners.
fn tile_gain(rec: u32) -> f32 {
  return 0.25 * dot(vec2f(1.0), unpack2x16float(book[rec + 7u]) + unpack2x16float(book[rec + 8u]));
}

fn door_open(door: u32) -> f32 {
  if (door == 0xffffu) {  // no second one
    return 1.0;
  }
  return changes[gates[0].z + door].x;
}

fn node_light(n: u32) -> vec3f {
  let at = info.info.x + 2u * n;
  return vec3f(unpack2x16float(live[at]), unpack2x16float(live[at + 1u]).x);
}

@compute @workgroup_size(64)
fn send_main(@builtin(global_invocation_id) id: vec3u) {
  let t = id.x + id.y * 16384u;
  if (t >= info.counts.x) {
    return;
  }
  let rec = info.counts.z + t * kRelightTileWords;
  let named = (book[rec + 4u] >> 8u) & 255u;
  let shares = grounds[2u * t + 1u];
  var e = vec3f(0.0);
  for (var k = 0u; k < named; k++) {
    let lamp = (book[rec + (k >> 1u)] >> ((k & 1u) * 16u)) & 0xffffu;
    e += changes[lamp].rgb * unpack2x16float(shares[k >> 1u])[k & 1u];
  }
  let g = tile_gain(rec);
  if (info.rows.x != 0u) {
    e *= g;
  }
  if (info.rows.w > 0u && live[2u * t] != 0u) {
    let names = live[2u * t + 1u];
    var guests = vec3f(0.0);
    for (var k = 0u; k < 4u; k++) {
      let who = (names >> (k * 4u)) & 15u;
      if (who != 15u) {
        guests += info.guests[who].colour * means[t][k];
      }
    }
    // A guest shines past the mood's gain, which the shader puts on all that bounces.
    e += select(guests / max(g, 0.05), guests, info.rows.x != 0u);
  }
  for (var c = 0u; c < 4u; c++) {
    e += 0.25 * node_light(book[rec + 9u + c]);
  }
  e *= unpack4x8unorm(grounds[2u * t].w).rgb;
  sent[t] = packed(e);
}

// After the tiles have sent: a lamp whose light reaches a tile by a doorway lights it only as far as
// that stands open.
@compute @workgroup_size(64)
fn door_lamps_main(@builtin(global_invocation_id) id: vec3u) {
  let i = id.x + id.y * 16384u;
  if (i >= gates[0].y) {
    return;
  }
  let to = gates[1u + gates[0].x + i];
  let first = 1u + gates[0].x + gates[0].y + to.y;
  var e = vec3f(0.0);
  for (var k = first; k < first + to.z; k++) {
    e += changes[gates[k].x].rgb * bitcast<f32>(gates[k].y);
  }
  if (info.rows.x != 0u) {
    e *= tile_gain(info.counts.z + to.x * kRelightTileWords);
  }
  sent[to.x] = packed(lights(sent[to.x]) + e * unpack4x8unorm(grounds[2u * to.x].w).rgb);
}

// Before the corners gather: what each sender is worth through its doorway, less what it was worth
// when the field was built with the door open.
@compute @workgroup_size(64)
fn through_main(@builtin(global_invocation_id) id: vec3u) {
  let i = id.x + id.y * 16384u;
  if (i >= gates[0].x) {
    return;
  }
  let g = gates[1u + i];
  let was = lights(g.zw);
  var now = was;
  if (g.x != 0xffffffffu) {
    now += lights(sent[g.x]);
  }
  sent[gates[0].w + i] =
      packed(now * door_open(g.y & 0xffffu) * door_open(g.y >> 16u) - was);
}

@compute @workgroup_size(64)
fn gather_main(@builtin(global_invocation_id) id: vec3u) {
  let n = id.x + id.y * 16384u;
  if (n >= info.counts.y) {
    return;
  }
  var e = vec3f(0.0);
  for (var k = links[n]; k < links[n + 1u]; k++) {
    let link = links[k];
    e += lights(sent[link >> 10u]) * f32(link & 1023u);
  }
  e /= 1023.0 * 2.0;  // a weight is at most a half (render/relight.cpp)
  let at = info.info.x + 2u * n;
  live[at] = pack2x16float(e.rg);
  live[at + 1u] = pack2x16float(vec2f(e.b, 0.0));
}
