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
    let g = 0.25 * dot(vec2f(1.0), unpack2x16float(book[rec + 7u]) + unpack2x16float(book[rec + 8u]));
    e += guests / max(g, 0.05);
  }
  for (var c = 0u; c < 4u; c++) {
    e += 0.25 * node_light(book[rec + 9u + c]);
  }
  e *= unpack4x8unorm(grounds[2u * t].w).rgb;
  sent[t] = vec2u(pack2x16float(e.rg), pack2x16float(vec2f(e.b, 0.0)));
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
    let s = sent[link >> 10u];
    e += vec3f(unpack2x16float(s.x), unpack2x16float(s.y).x) * f32(link & 1023u);
  }
  e /= 1023.0 * 2.0;  // a weight is at most a half (render/relight.cpp)
  let at = info.info.x + 2u * n;
  live[at] = pack2x16float(e.rg);
  live[at + 1u] = pack2x16float(vec2f(e.b, 0.0));
}
