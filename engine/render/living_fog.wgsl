// THE LIVING FOG'S LIGHT (render/living_fog.hpp). "airfog.sky" blurs the frame's sky into two lobes;
// "airfog.light" works out in each froxel the light fog there sends to the eye and how open to the
// sky it lies, blended with the last frame's; living_fog_gather.wgsl sums it along the eye's rays.
//
// A froxel's light is what a thick fog there would show: the sky's, as far as the place is open to
// it; the room's; and each lamp's the cells round it name, by the share of them that sees it.
//
// ge:summary The living fog's light: the sky in two lobes, each froxel's sky, room, lamps, guests
// ge:keywords living-fog wgsl light_main sky-lobe octahedral lamp-halo air-cell phase
// ge:skill render
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/clouded_sky.wgsl"
#include "render/wgsl/relight_types.wgsl"
#include "render/wgsl/living_fog_types.wgsl"
#include "render/wgsl/living_fog_shape.wgsl"

const kRays = 256u;
const kNarrow = 26.0;  // how tight each lobe is, exp(k (cos - 1))
const kWide = 1.6;

@group(1) @binding(0) var<uniform> fa: FogAir;
@group(1) @binding(1) var<storage, read_write> rays: array<vec4f, 256>;
@group(1) @binding(2) var lobes_out: texture_storage_2d<rgba16float, write>;

// ── The sky ──

// A direction over the horizon, evenly spread.
fn sky_way(i: u32) -> vec3f {
  let y = (f32(i) + 0.5) / f32(kRays);
  let a = f32(i) * 2.39996323;
  let r = sqrt(1.0 - y * y);
  return vec3f(r * cos(a), y, r * sin(a));
}

@compute @workgroup_size(64)
fn rays_main(@builtin(global_invocation_id) id: vec3u) {
  let d = sky_way(id.x);
  rays[id.x] = vec4f(min(clouded_sky(d) * sky_lift(), vec3f(30000.0)), 0.0);
}

fn octa_way(uv: vec2f) -> vec3f {
  let p = uv * 2.0 - 1.0;
  var d = vec3f(p.x, 1.0 - abs(p.x) - abs(p.y), p.y);
  if (d.y < 0.0) {
    let q = (1.0 - abs(d.zx)) * select(vec2f(-1.0), vec2f(1.0), d.xz >= vec2f(0.0));
    d = vec3f(q.x, d.y, q.y);
  }
  return normalize(d);
}

@compute @workgroup_size(8, 8)
fn lobes_main(@builtin(global_invocation_id) id: vec3u) {
  let p = vec2i(id.xy);
  if (p.x >= 2 * kLobeSide || p.y >= kLobeSide) {
    return;
  }
  let k = select(kNarrow, kWide, p.x >= kLobeSide);
  // The outermost texels name the edge itself, so nothing is read across the two.
  var d = octa_way(vec2f(vec2i(p.x % kLobeSide, p.y)) / f32(kLobeSide - 1));
  // Under the horizon the fog has the horizon's light.
  d = normalize(vec3f(d.x, max(d.y, 0.02), d.z) + vec3f(1e-5, 0.0, 0.0));
  var sum = vec4f(0.0);
  for (var i = 0u; i < kRays; i++) {
    let w = exp(k * (dot(d, sky_way(i)) - 1.0));
    sum += vec4f(rays[i].rgb * w, w);
  }
  textureStore(lobes_out, p, vec4f(sum.rgb / sum.w, 1.0));
}

// ── The froxels ──

@group(1) @binding(3) var history: texture_3d<f32>;
@group(1) @binding(4) var media_out: texture_storage_3d<rgba16float, write>;
@group(1) @binding(5) var spark_out: texture_storage_3d<rgba16float, write>;
@group(1) @binding(6) var lobes: texture_2d<f32>;
@group(1) @binding(7) var<storage, read> cells: array<AirCell>;
@group(1) @binding(8) var<storage, read> views: array<u32>;  // a cell's sight of each guest, 2 bits
@group(1) @binding(9) var<uniform> info: RelightInfo;
@group(1) @binding(10) var<storage, read> lamps: array<RelightLamp>;
@group(1) @binding(11) var<storage, read> halos: array<vec2f>;  // relight/air.hpp's AirLamp

fn unpack_rgb9e5(v: u32) -> vec3f {
  let e = exp2(f32(v >> 27u) - 24.0);
  return vec3f(f32(v & 511u), f32((v >> 9u) & 511u), f32((v >> 18u) & 511u)) * e;
}

// Fog scatters most of a lamp's light onward: brighter toward the lamp than away from it, over what
// even scattering gives. Half of it has bounced about and lost its way.
const kLobeG = 0.6;
fn lobe(c: f32) -> f32 {
  let k = 1.0 + kLobeG * kLobeG - 2.0 * kLobeG * c;
  return 0.5 + 0.5 * (1.0 - kLobeG * kLobeG) / (k * sqrt(k));
}

// The share of lamp `l`'s colour that fog at `p` sends along -d, all of it seen: a quarter of what it gives a face
// there, in the light of an even round, by the lobe. `near2`: its near limit squared.
// `size`: the froxel's, over which it is a mean.
fn lamp_share(l: RelightLamp, near2: f32, p: vec3f, d: vec3f, size: f32) -> f32 {
  if (l.kind == kRelightSun) {
    return 0.25 * lobe(-dot(d, l.dir));
  }
  let to = l.pos - p;
  let d2 = dot(to, to);
  let q = d2 * l.inv_reach * l.inv_reach;
  let near = max(1.0 - q * q, 0.0);
  if (near <= 0.0) {
    return 0.0;
  }
  let w = to / sqrt(max(d2, 1e-6));
  var fall = near * near / (d2 + max(near2, size * size));
  if (l.kind == kRelightSpot) {
    fall *= smooth01((-dot(w, l.dir) - l.cone1) / (l.cone0 - l.cone1));
  }
  // Within its near limit there is no one direction to it.
  let c = dot(d, w) * d2 / (d2 + max(near2, size * size));
  return 0.25 * fall * lobe(c);
}

// Whether any guest's light can reach `p`: most froxels lie far from them all.
fn near_guest(p: vec3f) -> bool {
  for (var g = 0u; g < 15u; g++) {
    let to = info.guests[g].pos - p;
    let k = info.guests[g].inv_reach;
    if (info.guests[g].colour.x + info.guests[g].colour.y + info.guests[g].colour.z > 0.0 &&
        dot(to, to) * k * k < 1.0) {
      return true;
    }
  }
  return false;
}

struct Around {
  at: array<u32, 8>,
  weight: array<f32, 8>,
}

// The cells round `p` and how far each speaks for it: by nearness, none that is in solid or past a
// wall. In a corner no cell reaches, the nearest that hold anything.
fn cells_round(p: vec3f) -> Around {
  let q = (p - fa.air_lo.xyz) / fa.air_lo.w - 0.5;
  let top = vec3f(fa.air_n.xyz) - 1.0;
  let g = clamp(q, vec3f(0.0), top);
  let b = min(floor(g), max(top - 1.0, vec3f(0.0)));
  let f = g - b;
  var out: Around;
  var poor: array<f32, 8>;
  var sum = 0.0;
  var poor_sum = 0.0;
  for (var c = 0u; c < 8u; c++) {
    let o = vec3f(f32(c & 1u), f32((c >> 1u) & 1u), f32(c >> 2u));
    let at = vec3u(min(b + o, top));
    let i = at.x + fa.air_n.x * (at.y + fa.air_n.y * at.z);
    out.at[c] = i;
    let near = mix(1.0 - f, f, o);
    var w = near.x * near.y * near.z + 1e-4;
    let open = cells[i].more >> 24u;
    if (open == 0u) {
      w = 0.0;
    }
    poor[c] = w;
    poor_sum += w;
    if (open != 255u) {
      w *= 0.02;
    }
    // How far past each wall of the cell the point lies, cells: a soft edge, so none shows.
    let off = q - vec3f(at);
    let a = unpack4x8unorm(cells[i].wall_a) * (255.0 / 64.0);
    let z = unpack4x8unorm(cells[i].wall_b) * (255.0 / 64.0);
    let past = max(max(max(off.x - a.y, -off.x - a.x), max(off.y - a.w, -off.y - a.z)),
                   max(off.z - z.y, -off.z - z.x));
    w *= 1.0 - smooth01((past - 0.02) * 8.0);
    out.weight[c] = w;
    sum += w;
  }
  for (var c = 0u; c < 8u; c++) {
    out.weight[c] = select(poor[c] / max(poor_sum, 1e-9), out.weight[c] / max(sum, 1e-9), sum > 0.002);
  }
  return out;
}

// Where froxel `id` lay in the last frame's: its light then and its openness (a), a below 0 for none.
fn last_light(id: vec3u) -> vec4f {
  if (fa.look.y > 0.0) {
    let n = vec3f(fa.grid.xyz);
    let s = (f32(id.z) + 0.5) / n.z;
    let rel = view_ray(frame, (vec2f(id.xy) + 0.5) / n.xy) * (fa.look.x * s * s);
    let back = rel + frame.eye_delta.xyz;
    let clip = frame.prev_view_proj * vec4f(back, 1.0);
    if (clip.w > 0.0) {
      let uv = vec2f(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5);
      let w = sqrt(length(back) / fa.look.x);
      if (all(uv >= vec2f(0.0)) && all(uv <= vec2f(1.0)) && w <= 1.0) {
        return textureSampleLevel(history, linear_clamp, vec3f(uv, w), 0.0);
      }
    }
  }
  return vec4f(0.0, 0.0, 0.0, -1.0);
}

// A square of four froxels: one is worked out anew each frame, by turns, and the others carry what
// they had. Those just come into view have nothing and never wait. The one whose turn it is comes
// first in every lane, so the lanes work and rest together.
@compute @workgroup_size(4, 4, 4)
fn light_main(@builtin(global_invocation_id) id: vec3u) {
  for (var k = 0u; k < 4u; k++) {
    let who = (id.x + id.z + fa.volume.w + k) & 3u;
    let at = vec3u(2u * id.xy + vec2u(who & 1u, who >> 1u), id.z);
    if (any(at >= fa.grid.xyz)) {
      continue;
    }
    let last = last_light(at);
    if (k == 0u || last.a < 0.0) {
      light_froxel(at, last, true);
    } else {
      textureStore(media_out, at, last);
      if (fa.grid.w != 0u) {
        light_froxel(at, last, false);  // the guests' light alone
      }
    }
  }
}

// The light in froxel `id`, `last` what it had (last_light): all of it, or with `due` false only
// the guests'.
fn light_froxel(id: vec3u, last: vec4f, due: bool) {
  let n = vec3f(fa.grid.xyz);
  let uv = (vec2f(id.xy) + 0.5 + fa.nudge.xy) / n.xy;
  let s = (f32(id.z) + fa.look.z) / n.z;
  let dist = fa.look.x * s * s;
  let d = view_ray(frame, uv);
  let p = frame.eye.xyz + d * dist;
  if (!due && !near_guest(p)) {
    textureStore(spark_out, id, vec4f(0.0));
    return;
  }
  // Half the froxel's mean side.
  let size = 0.5 * max(dist * fa.law.w, 0.35 * fa.look.x * (2.0 * s + 1.0 / n.z) / n.z);
  var open = 1.0;
  var lit = vec3f(0.0);
  var guests = vec3f(0.0);
  if (fa.air_n.w != 0u) {
    let around = cells_round(p);
    var sky = 0.0;
    var lean = vec3f(0.0);
    var sees = array<f32, 15>();
    var seen_any = 0u;
    for (var c = 0u; c < 8u; c++) {
      let w = around.weight[c];
      if (w <= 0.001) {
        continue;
      }
      let i = around.at[c];
      if (fa.grid.w != 0u) {
        // Two bits a guest: how many of the cell's three rays reach it.
        seen_any |= views[i];
        for (var g = 0u; g < 15u && (views[i] >> (2u * g)) != 0u; g++) {
          sees[g] += w * f32((views[i] >> (2u * g)) & 3u) / 3.0;
        }
      }
      if (!due) {
        continue;
      }
      let more = unpack4x8unorm(cells[i].more);
      sky += w * more.z;
      lean += w * more.z * unpack4x8snorm(cells[i].sky_way).xyz;
      let way = unpack4x8snorm(cells[i].room_way).xyz;
      let seen = unpack4x8unorm(cells[i].seen);
      var given = 0.0;
      var full = 0.0;
      for (var k = 0u; k < 6u; k++) {
        let who = (cells[i].lamps[k >> 1u] >> (16u * (k & 1u))) & 0xffffu;
        if (who == 0xffffu) {
          break;
        }
        let share = select(more[k - 4u], seen[k], k < 4u);
        let l = lamps[who];
        let halo = halos[who];
        let e = lamp_share(l, halo.x, p, d, size) * share;
        lit += l.colour * (e * w);
        let now = max(l.colour.x, max(l.colour.y, l.colour.z));
        given += e * now;
        full += e / halo.y;
      }
      // The room's light came from its lamps full on: it sinks and flickers with those seen here.
      lit += unpack_rgb9e5(cells[i].room) *
             (w * max(1.0 + 1.2 * dot(way, d), 0.0) * (given + 1e-6) / (full + 1e-6));
    }
    // A guest's light is worked out once, whatever cells see it.
    for (var g = 0u; g < 15u && (seen_any >> (2u * g)) != 0u; g++) {
      if (sees[g] > 0.0) {
        let l = info.guests[g];
        guests += l.colour * (lamp_share(l, l.near2, p, d, size) * sees[g]);
      }
    }
    // Half of a yard's round is ground: open to all the sky there is over one.
    open = clamp(mix(2.0 * sky, 2.0 * sky + 3.0 * dot(lean, d), 0.5), 0.0, 1.0);
    // The eye opens in the dark as it does for the walls (relight.wgsl's relight_eye).
    lit *= info.sizes_c.z;
    guests *= info.sizes_c.z;
    var still = dot(lit, kLuma);
    if (!due) {
      still = dot(last.rgb, kLuma) / (white_luminance() * max(dot(fa.tint.rgb, kLuma), 0.01));
    }
    let more = 1.0 + info.sizes_c.w * 0.06 / (0.06 + still + dot(guests, kLuma));
    let white = white_luminance() * more;
    lit *= white;
    guests *= white;
  }
  let sky = fog_sky(lobes, d);
  let live = (sky * open + lit) * fa.tint.rgb;
  let flat_light = frame.flat_fog[0].rgb * white_luminance();
  var out = vec4f(min(mix(flat_light, live, fa.look.w), vec3f(30000.0)), open);
  if (last.a >= 0.0) {
    out = mix(out, last, fa.look.y);
  }
  if (due) {
    textureStore(media_out, id, out);
  }
  if (fa.grid.w != 0u) {
    // Never blended with the last frame's: a blast's light goes when the blast does.
    textureStore(spark_out, id, vec4f(min(guests * fa.tint.rgb * fa.look.w, vec3f(30000.0)), 0.0));
  }
}
