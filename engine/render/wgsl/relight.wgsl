// THE LIVING LIGHT ON A SURFACE (render/relight.hpp; relight/field.hpp says what the field holds):
// include this after render/wgsl/frame.wgsl and light a world's face with `relight_surface`. The
// tables are group 3's, the last WebGPU has, so a world shader keeps 1 and 2 for its own.
//
// A vertex shader hands over a face's sheet as `relight_place` packs it: the place on the lattice
// (interpolated) and the sheet's tiles (flat). The fragment then reads one tile: the lamps it sees,
// the shadow edges of those that have one here, and the rest. Each lamp is shaded by itself, at the
// pixel: its bump, its highlight, its colour now, and the figures that stand before IT.
//
// Light here is the field's: irradiance, shown = albedo x irradiance (a lamp's colour is what it
// gives a face 1 m away), so the caller scales the sum to its frame's luminance once.
//
// ge:summary Living light in a world's shader: a tile's lamps, shadow edges, guests, figures,
// ge:summary bounce
// ge:keywords relight relight_surface relight_place living-light lamp-slots shadow-edge guest-lamp
// ge:keywords figure-shadow penumbra pcss bounce rest lean specular wgsl library
// ge:skill render

#include "render/wgsl/relight_types.wgsl"

@group(3) @binding(0) var<uniform> relight: RelightInfo;
@group(3) @binding(1) var<storage, read> relight_book: array<u32>;  // sheets' tables, then tiles
@group(3) @binding(2) var<storage, read> relight_lamps: array<RelightLamp>;
@group(3) @binding(3) var<storage, read> relight_live: array<u32>;  // guests a tile, bounce a node
@group(3) @binding(4) var relight_pages: texture_2d<f32>;
@group(3) @binding(5) var relight_rest: texture_2d<f32>;
@group(3) @binding(6) var relight_lean: texture_2d<f32>;
@group(3) @binding(7) var relight_guest_pages: texture_2d<f32>;
@group(3) @binding(8) var relight_shade_atlas: texture_depth_2d;
@group(3) @binding(9) var relight_sampler: sampler;
@group(3) @binding(10) var relight_compare: sampler_comparison;

// What a pixel's light came to: `diffuse` to be multiplied by the albedo, `specular` as it is.
struct RelightSum {
  diffuse: vec3f,
  specular: vec3f,
}

// A page's place in its atlas: `side` points a side, 1 << `row` pages a row; at `cell` 0..1 across it.
fn relight_page_uv(page: u32, side: f32, row: u32, cell: vec2f, inv_size: vec2f) -> vec2f {
  let corner = vec2f(f32(page & ((1u << row) - 1u)), f32(page >> row)) * side;
  return (corner + 0.5 + cell * (side - 1.0)) * inv_size;
}

fn relight_smooth(x: f32) -> f32 {
  return x * x * (3.0 - 2.0 * x);
}

// Places over a disc of 1: the i-th sqrt(i + 0.5) out over the root of how many, a golden angle on from
// the one before (this turn, its cosine and sine).
const kRelightGolden = mat2x2f(-0.737369, 0.675490, -0.675490, -0.737369);

// The cell of a lamp's square of ways that `way` out of it falls in: relight_ways.hpp's relight_way.
fn relight_way(way: vec3f) -> u32 {
  let on = way.xy / (abs(way.x) + abs(way.y) + abs(way.z));
  let folded = (1.0 - abs(on.yx)) * select(vec2f(-1.0), vec2f(1.0), on >= vec2f(0.0));
  let place = select(on, folded, way.z < 0.0);
  let cell = min(vec2u((place + 1.0) * 0.5 * f32(kRelightWaySide)), vec2u(kRelightWaySide - 1u));
  return cell.y * kRelightWaySide + cell.x;
}

// How much of lamp `l`'s light the doors and the figures before it leave at `at` (render/relight.hpp's
// RelightShade: a figure seen from the lamp, in its own depth tile). The penumbra is as wide as the
// lamp's size and the distances make it: sharp at a foot, soft on a far wall. `plane` is any normal
// of a figure's flat face, of any length: across the disc the face itself rises toward the lamp or
// falls away, and where it rises it does not stand before its own pixel. The still world stands in
// no figure's tile, so its faces pass zero and need no such room.
fn relight_figures(l: RelightLamp, at: vec3f, plane: vec3f, turn: f32) -> f32 {
  if (l.shades == 0u) {
    return 1.0;
  }
  var lit = 1.0;
  let q = at - l.pos;
  // The doors that way (relight_door_ways.hpp), the nearest first, a byte each: mostly none. One
  // leaves nothing past a hand's breadth of it, some where the way only cuts its edge, so an edge
  // is as soft as the lamp is large.
  if (l.shades > 0xffffu) {
    let first = relight.info.w + (l.shades >> 16u) * 512u + relight_way(q) * 2u;
    for (var i = 0u; i < 8u; i++) {
      let door = (relight_live[first + i / 4u] >> (i % 4u * 8u)) & 255u;
      if (door == 0u) {
        break;
      }
      let way = select(-q, vec3f(1e-5), abs(q) < vec3f(1e-5));
      let box = relight.doors[door - 1u];
      let a = (box[0].xyz - at) / way;
      let b = (box[1].xyz - at) / way;
      let ins = min(a, b);
      let outs = max(a, b);
      let inside = min(min(outs.x, outs.y), min(outs.z, 1)) -
                   max(max(ins.x, ins.y), max(ins.z, 0));
      lit *= 1 - saturate(inside * length(q) / (0.02 + l.radius) - 0.1);
    }
  }
  let ways = (l.shades >> 8u) & 255u;
  var there = 0u;  // the figures that way, a bit each
  if (ways != 0u && lit > 0.0) {
    there = relight_live[relight.info.w + (ways - 1u) * kRelightWaySide * kRelightWaySide +
                         relight_way(q)];
  }
  while (there != 0u) {
    let s = relight.shades[(l.shades & 255u) + firstTrailingBit(there)];
    there &= there - 1u;
    let seen = q - vec3f(s.range.zw, s.across.w);  // from where its flame stands now
    let z = dot(seen, s.axis.xyz);
    if (z <= s.range.x) {
      continue;
    }
    let down = cross(s.axis.xyz, s.across.xyz);
    let p = vec2f(dot(seen, s.across.xyz), dot(seen, down)) / (z * s.axis.w);
    // The figure's round fills the tile's circle: past it by more than the search, nothing stands.
    let reach = clamp(l.radius * (z - s.range.x) / (z * s.range.x * s.axis.w), 0.02, 0.4);
    if (any(abs(p) >= vec2f(1.0)) || length(p) >= 1.0 + reach) {
      continue;
    }
    // The tile's own depth: 0 at the figure's near side, 1 at its far side and past it.
    let a = s.range.y / (s.range.y - s.range.x);
    let low = a * s.range.x;
    let depth = min(a - low / z, 1.0);
    let tile = s.place.xy;
    let size = s.place.z;
    let centre = tile + (vec2f(p.x, -p.y) * 0.5 + 0.5) * size;
    let texel = relight.sizes_b.zw;
    let lo = tile + 0.5 * texel;
    let hi = tile + size - 0.5 * texel;
    // The face's own depth a place beside this one: 1 / z is even over a plane, so it is a slope.
    // Behind the figure (depth 1) there is no face of its own to meet. A texel is flat: its slack.
    // A wall's zero is known when the shader is built, so all this falls away for it.
    var slope = vec2f();
    if (any(plane != vec3f())) {
      let off = dot(plane, seen);
      slope = vec2f(-dot(plane, s.across.xyz), dot(plane, down)) * sign(off) * f32(depth < 1.0) *
              2 * low * s.axis.w /
              (size * max(abs(off), 0.02 * length(plane) * length(seen) + 1e-20));
    }
    let own = depth - 0.002 - dot(abs(slope), texel);
    // The mean depth of what stands between, over the disc the lamp's size could reach it through.
    // The places over the disc are fixed, turned together by the pixel's noise.
    let angle = turn * 6.2831853;
    let first_way = vec2f(cos(angle), sin(angle));
    var stood = 0.0;
    var hits = 0.0;
    var way = first_way * (reach * size * 0.204124);  // half, over sqrt(6)
    for (var i = 0u; i < 6u; i++) {
      // The first is the place itself: what stands right there is never missed by the noise.
      let c = clamp(centre + way * sqrt(f32(i)), lo, hi);
      way = kRelightGolden * way;
      let d = textureLoad(relight_shade_atlas, vec2i(c * relight.sizes_b.y), 0);
      if (d < own + min(dot(slope, c - centre), 0)) {
        stood += low / (a - d);
        hits += 1;
      }
    }
    if (hits == 0) {
      continue;
    }
    let blocker = stood / hits;
    let wide = clamp(l.radius * (z - blocker) / (blocker * z * s.axis.w), 0.008, 0.5) * size * 0.5;
    var open = 0.0;
    way = first_way * (wide * 0.316228);  // over sqrt(10)
    for (var i = 0u; i < 10u; i++) {
      let c = clamp(centre + way * sqrt(f32(i) + 0.5), lo, hi);
      way = kRelightGolden * way;
      open += textureSampleCompareLevel(relight_shade_atlas, relight_compare, c,
                                        own - 0.002 + min(dot(slope, c - centre), 0));
    }
    // One or two places of six found something: the shadow's thin edge, or single pixels go dark.
    lit *= mix(1.0, open / 10.0, min(hits / 3.0, 1.0) * s.place.w);
  }
  return lit;
}

// One lamp on the surface: `seen` its share the still world lets through, `at` the world point,
// `flat_n` the normal the light falls by, `plane` the flat face's own (relight_figures).
fn relight_lamp(sum: ptr<function, RelightSum>, l: RelightLamp, seen: f32, s: Surface, at: vec3f,
                flat_n: vec3f, plane: vec3f, n: vec3f, v: vec3f, turn: f32) {
  var to = l.pos - at;
  var dist = length(to);
  var fall = 1.0;
  if (l.kind == kRelightSun) {
    to = -l.dir;
    dist = 1.0;
  } else {
    fall = 1.0 / (dist * dist + l.near2);
    let q = dist * l.inv_reach;
    let near = max(1.0 - q * q * q * q, 0.0);
    fall *= near * near;
  }
  let w = to / max(dist, 1e-4);
  // relight_cone, written out: this is the text every lit pixel's shader carries (its #budget).
  if (l.kind == kRelightSpot) {
    fall *= relight_smooth(saturate((-dot(w, l.dir) - l.cone1) / (l.cone0 - l.cone1)));
  }
  // The face itself must turn to the lamp, however a bump leans.
  let face = dot(flat_n, w);
  let nl1 = dot(n, w);
  let nl = relight_facing(l, nl1 * dist, dist);
  if (fall * seen <= 0.0 || face <= 0.0 || nl <= 0.0) {
    return;
  }
  let lit = seen * relight_figures(l, at, plane, turn);
  let e = l.colour * (fall * lit * saturate(max(face, face * dist) * 12.0));
  // What surface_brdf gives, its sums written once for both shares and pi divided out of the
  // highlight (docs/perf.md § One lamp's sums). A lamp with a size smears its highlight as
  // roughness does, its glow's size too.
  let size = max(l.radius, relight_glow(l));
  let a = ggx_alpha(s.rough + 0.35 * size / max(dist, 0.2));
  let a2 = a * a;
  let f0 = surface_f0(s);
  let shiny = f32(any(f0 > vec3f()));
  let turned = dot(n, v);
  let nv = max(turned, 1e-4);
  let nl2 = max(nl1, 1e-4);
  let along = max(nl1 + turned, 0.0);
  let vh2 = max(0.5 + 0.5 * dot(w, v), 1e-6);
  let f = shiny * surface_fresnel(f0, sqrt(vh2));
  let dd = along * along / (4.0 * vh2) * (a2 - 1.0) + 1.0;
  let roots = sqrt(vec2f(nv * nv, nl2 * nl2) * (1.0 - a2) + a2);
  let lobe = 0.5 * a2 * max(nl1, 0.0) / (dd * dd * (nl2 * roots.x + nv * roots.y));
  (*sum).diffuse += e * (nl * (1.0 - s.metal)) * (1.0 - f);
  (*sum).specular += e * f * lobe;
}

const kRelightDusk: f32 = 0.06;  // the light, of white, shown half of `dark` stronger

// The eye opens in the dark: light worth nothing is shown up to 1 + `dark` times as strong, light
// near white as it is. The whole of a pixel's light at once, so shadows keep their edges and tint.
// A highlight nears `most` of white and never passes it: brighter, a flame's shine loses its hue.
fn relight_eye_to(sum: RelightSum, most: f32) -> RelightSum {
  let y = vec3f(0.2126, 0.7152, 0.0722) * relight.sizes_c.z;
  let e = dot(sum.diffuse, y);
  let more = 1.0 + relight.sizes_c.w * kRelightDusk / (kRelightDusk + e);
  return RelightSum(sum.diffuse * more, sum.specular * (more / (1.0 + dot(sum.specular, y) / most)));
}

// A wall or a floor: its shine stays under this share of white, or a lamp lies on it as a white
// spot. Metal has no other light and may near white.
const kRelightShine: f32 = 0.2;

fn relight_eye(sum: RelightSum) -> RelightSum {
  return relight_eye_to(sum, kRelightShine);
}

struct RelightPlace {
  @location(12) cell: vec2f,                    // on the lattice, cells from the world's origin
  @location(13) @interpolate(flat) box: vec4i,  // the sheet: its first tile's x, y; tiles across
}  // (low half) and down (high half); its first entry in the table (-1: takes no light)

// What four lamps leave through at `cell` of a page.
fn relight_shares(page: u32, cell: vec2f) -> vec4f {
  let uv = relight_page_uv(page, 9.0, kRelightPageShift, cell, relight.sizes_a.xy);
  return textureSampleLevel(relight_pages, relight_sampler, uv, 0.0);
}

fn relight_size(box: vec4i) -> vec2i {  // tiles across and down
  return vec2i(vec2u(u32(box.z) & 0xffffu, u32(box.z) >> 16u));
}

// The tile at `on` in a sheet's table; from kRelightLent up where no face covers it.
fn relight_tile(box: vec4i, on: vec2i) -> u32 {
  let size = relight_size(box);
  if (any(vec2u(on) >= vec2u(size))) {  // below zero wraps to far past it
    return 0xffffffffu;
  }
  return relight_book[u32(box.w + on.y * size.x + on.x)];
}

// ALL THE LIGHT ON A FACE at the world point `at`: `flat_n` the face's own normal, `n` the bumped
// one, `v` toward the eye, `turn` a pixel's noise 0..1.
fn relight_surface(place: RelightPlace, s: Surface, at: vec3f, flat_n: vec3f, n: vec3f, v: vec3f,
                   turn: f32) -> RelightSum {
  var sum: RelightSum;  // none
  if (place.box.w < 0) {
    return sum;
  }
  let spot = place.cell / 8.0 - vec2f(place.box.xy);
  var on = vec2i(floor(spot));
  var t = relight_tile(place.box, on);
  var lent = false;
  if (t >= kRelightLent) {
    // A pixel on a face's rim is asked at its middle, a hair outside: the tile beside is the face's.
    let off = fract(spot) - 0.5;
    let to = select(vec2i(-1), vec2i(1), off > vec2f());
    let first = select(vec2i(0, to.y), vec2i(to.x, 0), abs(off.x) > abs(off.y));
    let rim = on;
    // Picked by select: an array picked from by a counter lives in memory, and every wall pays it.
    for (var i = 0; i < 3 && t >= kRelightLent; i++) {
      on = rim + select(to - first * (2 - i), first, i == 0);
      t = relight_tile(place.box, on);
    }
    if (t >= kRelightLent) {
      // Nothing was worked out here: the middle of the nearest tile that was, rather than black.
      t = relight_tile(place.box, clamp(rim, vec2i(), relight_size(place.box) - 1));
      if (t == 0xffffffffu) {
        return sum;
      }
      t &= ~kRelightLent;
      lent = true;
    }
  }
  let cell = select(saturate(spot - vec2f(on)), vec2f(0.5), lent);
  let rec = relight.counts.z + t * kRelightTileWords;
  let head = relight_book[rec + 4u];
  let edged = head & 255u;
  let named = (head >> 8u) & 255u;
  var share_a = vec4f(1.0);
  var share_b = vec4f(1.0);
  if (edged > 0u) {
    share_a = relight_shares(relight_book[rec + 5u], cell);
  }
  if (edged > 4u) {
    share_b = relight_shares(relight_book[rec + 6u], cell);
  }
  for (var k = 0u; k < named; k++) {
    let pair = relight_book[rec + (k >> 1u)];
    let lamp = (pair >> ((k & 1u) * 16u)) & 0xffffu;
    var seen = 1.0;
    if (k < edged) {
      seen = select(share_b[k & 3u], share_a[k & 3u], k < 4u);
    }
    if (seen > 0.004) {
      relight_lamp(&sum, relight_lamps[lamp], relight_smooth(seen), s, at, flat_n, vec3f(), n, v,
                   turn);
    }
  }
  let g0 = unpack2x16float(relight_book[rec + 7u]);
  let g1 = unpack2x16float(relight_book[rec + 8u]);
  let side = mix(g0, g1, cell.y);
  let gain = mix(side.x, side.y, cell.x);
  sum.diffuse *= gain;
  sum.specular *= gain;
  // The guests: lamps that move, their view of this tile worked out as they go.
  if (relight.rows.w > 0u && relight_live[2u * t] != 0u) {
    let g = relight_live[2u * t + 1u];
    let uv = relight_page_uv(g >> 16u, 9.0, kRelightPageShift, cell, relight.sizes_b.xx * vec2f(1.0, relight.sizes_c.x));
    let share = textureSampleLevel(relight_guest_pages, relight_sampler, uv, 0.0);
    for (var k = 0u; k < 4u; k++) {
      let who = (g >> (k * 4u)) & 15u;
      if (who != 15u && share[k] > 0.004) {
        relight_lamp(&sum, relight.guests[who], relight_smooth(share[k]), s, at, flat_n, vec3f(), n,
                     v, turn);
      }
    }
  }
  // The rest: the light that bounced, the sky and what glows, coming mostly from `lean`.
  let ruv = relight_page_uv(t, 5.0, kRelightRestShift, cell, relight.sizes_a.zw);
  var rest = textureSampleLevel(relight_rest, relight_sampler, ruv, 0.0).rgb;
  let lean = textureSampleLevel(relight_lean, relight_sampler, ruv, 0.0);
  if (relight.rows.z != 0u) {  // and what the lamps' changes and the guests add to it now
    var more: vec3f;
    for (var c = 0u; c < 4u; c++) {
      let at_node = relight.info.x + 2u * relight_book[rec + 9u + c];
      let w = mix(1.0 - cell, cell, vec2f(f32(c & 1u), f32(c >> 1u)));
      let rg = unpack2x16float(relight_live[at_node]);
      more += vec3f(rg, unpack2x16float(relight_live[at_node + 1u]).x) * w.x * w.y;
    }
    let past = select(gain, 1.0, relight.rows.x != 0u);  // the tiles' gain is on it already
    rest = max(rest + more * (lean.w * kRelightOpenMost * past), vec3f());
  }
  let from_way = lean.xyz;
  let facing = max(dot(from_way, flat_n), 0.35);
  let tilt = clamp(1.0 + dot(n - flat_n, from_way) / facing, 0.15, 2.0);
  let env = env_brdf(surface_f0(s), s.rough, max(dot(n, v), 1e-4));
  sum.diffuse += rest * tilt * (1.0 - s.metal) * (1.0 - env);
  // What a smooth face mirrors of the room: as much more as its mirrored ray leans to the light.
  let toward = clamp(0.6 + 0.9 * dot(reflect(-v, n), from_way), 0.1, 1.6);
  sum.specular += rest * env * toward;
  return relight_eye_to(sum, mix(kRelightShine, 1.0, s.metal));
}
