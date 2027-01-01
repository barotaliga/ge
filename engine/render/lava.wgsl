// LAVA'S SURFACE (render/lava.hpp; docs/liquids.md § The living crust): the rafts of the lake that
// every pool shares (water/lava_rafts.hpp) drawn over the melt between them.
//
// A PIXEL asks which raft lies over it (wgsl/lava_rafts.wgsl). On a raft it is rock: the raft's own
// piece of the crust's skin, turning with it, black when old, red through its cracks when young or
// struck. Between rafts it looks DOWN: the ray goes on under the rafts' tops, so it meets either a
// raft's glowing side or the melt, and a seam has depth. The melt's temperature is the lake's heat
// map: bright where a raft has just moved off, skinning over in folds after. Everything glows as a
// black body at its temperature (the table in wgsl/liquid_body.wgsl); nothing is coloured by hand.
//
// `vs_blob`, `fs_blob`: the bubbles swelling out of the melt until their skin tears, and the drops
// they throw, as solid shapes over the surface.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/liquid_body.wgsl"
#include "render/wgsl/liquid_light.wgsl"
#include "render/wgsl/liquid_heat.wgsl"
#include "render/wgsl/lava_rafts.wgsl"

@group(2) @binding(0) var<uniform> lake: LavaLakeRow;
@group(2) @binding(1) var<storage, read> rafts: array<RaftRow>;
@group(2) @binding(2) var raft_map: texture_2d<f32>;
@group(2) @binding(3) var heat_map: texture_2d<f32>;
@group(2) @binding(4) var crust_skin: texture_2d<f32>;
@group(2) @binding(5) var melt_skin: texture_2d<f32>;
@group(2) @binding(6) var melt_motion: texture_2d<f32>;
@group(2) @binding(7) var tile_repeat: sampler;

const kGrid = 48u;         // quads a side: render/lava.hpp's kLavaGrid

const kSkinTile = 2.4;     // m: render/lava.hpp's kLavaSkinTile
const kHeatTexel = 0.1;    // m: the heat map's
const kRaftStands = 0.07;  // m: a raft's top over the melt
const kSwellShore = 0.4;   // m: from a pool's edge to where the melt swells in full
const kPuddle = 0.5;       // m: a pool this narrow lies flat

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) xz: vec2f,
  @location(2) @interpolate(flat) light: vec4f,  // what the whole lake shares (lake_light)
  @location(3) @interpolate(flat) gain: f32,     // and its film_gain
}

// What is the same all over the lake, worked out once a vertex: the melt's glow as film takes it
// (rgb, what lights a fold's flank) and the white the eye is adapted to.
fn lake_light() -> vec4f {
  film_white = white_luminance();
  // An eye keyed to daylight would see the melt go out: its hottest never falls under this share
  // of the frame's white.
  film_gain = max(body.lava2.x, 1.2 * film_white / max(glow_at(body.lava0.x).r, 1e-6));
  return vec4f(lava_glow(body.lava0.x - 120.0), film_white);
}

var<private> film_gain: f32;   // the glow's own scale in this frame
var<private> film_white: f32;  // the frame's white_luminance(), set before anything glows

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VertexOut {
  let n = kGrid + 1u;
  let g = vec2f(f32(vid % n), f32(vid / n)) / f32(kGrid);
  let xz = mix(body.box.xy, body.box.zw, g);
  // The swell lifts the surface where the grid is fine enough to carry it, never at the shore. It
  // comes up over kSwellShore of melt, in metres and not in quads, and a puddle too small to swell
  // lies flat: lifted, its narrow outermost quads would stand as a dark step round it.
  let size = body.box.zw - body.box.xy;
  let fine = 1.0 - smoothstep(0.25, 0.6, max(size.x, size.y) / f32(kGrid));
  let shore = min(xz - body.box.xy, body.box.zw - xz);
  let room = smoothstep(kPuddle, 3.0 * kPuddle, min(size.x, size.y)) *
             smoothstep(0.0, kSwellShore, min(shore.x, shore.y));
  var y = body.info.x;
  if (fine * room > 0.0) {
    let at = (xz + body.lava_tile.xy) / kLavaTile;
    y += fine * room * clamp(textureSampleLevel(heat_map, tile_repeat, at, 0.0).y, -0.2, 0.2);
  }
  var out: VertexOut;
  out.rel = vec3f(xz.x, y, xz.y) - frame.eye.xyz;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.xz = xz;
  out.light = lake_light();
  out.gain = film_gain;
  return out;
}

struct Seen {
  kelvin: f32,
  slope: vec2f,
  rock: f32,   // the share that is rock (takes the room's light)
  rough: f32,
  lit: f32,    // the melt's own light falling on it from beside it, a share of the melt's glow
  open: f32,   // how open it lies to the light: 1 on a fold, less in a hollow
}

// The light of lava at `kelvin`, as film takes it: the red past the display's white spills into the
// green, the more the hotter, so the hottest melt burns yellow-orange and never pink.
fn lava_glow(kelvin: f32) -> vec3f {
  let g = glow_at(kelvin) * film_gain;
  let white = film_white;
  let hot = smoothstep(body.lava0.x - 220.0, body.lava0.x + 20.0, kelvin);
  // Film's shoulder: red far past white would bleach to pink, so it is held near it.
  let top = (1.1 + 1.9 * hot) * white;
  let r = top * (1.0 - exp(-g.r / top));
  let held = g * (r / max(g.r, 1e-9));
  return vec3f(r, held.g + (0.02 + 0.32 * hot) * max(r - 0.6 * white, 0.0), held.b);
}

fn cracks_open(lines: f32, th: f32) -> f32 {
  return smoothstep(th, th + 0.14, lines);
}

// THE MELT at the tile's point `p`.
fn melt_seen(p: vec2f, dx: vec2f, dy: vec2f, edge: f32) -> Seen {
  let core = body.lava0.x;
  let uv = p / kLavaTile;
  let m = textureSampleLevel(melt_motion, tile_repeat, uv, 0.0);
  let at = (p - m.xy * lake.now.y) / kLavaTile;
  let f = textureSampleLevel(heat_map, tile_repeat, at, 0.0);
  let e = kHeatTexel / kLavaTile;
  let hx = textureSampleLevel(heat_map, tile_repeat, at + vec2f(e, 0.0), 0.0).y;
  let hz = textureSampleLevel(heat_map, tile_repeat, at + vec2f(0.0, e), 0.0).y;
  // Its film, carried by the melt: two copies a half period apart, each unseen as it starts again.
  let period = 9.0;
  let t0 = lake.now.x / period;
  let ph = vec2f(fract(t0), fract(t0 + 0.5));
  let k0 = floor(t0);
  let k1 = floor(t0 + 0.5);
  let a = textureSampleGrad(melt_skin, tile_repeat,
                            (p - m.xy * ph.x * period) / kSkinTile + k0 * vec2f(0.37, 0.71),
                            dx / kSkinTile, dy / kSkinTile);
  let b = textureSampleGrad(melt_skin, tile_repeat,
                            (p - m.xy * ph.y * period) / kSkinTile + k1 * vec2f(0.59, 0.23) + 0.5,
                            dx / kSkinTile, dy / kSkinTile);
  let film4 = mix(b, a, 1.0 - abs(1.0 - 2.0 * ph.x));
  let heat = clamp(f.x + 0.35 * exp(min(edge, 0.0) / 0.045), 0.0, 1.0);
  let cool = 1.0 - heat;
  let film = clamp(film4.z * (0.35 + 1.3 * cool), 0.0, 1.0);
  var s: Seen;
  // Between the folds of its film the melt shows through, a thin bright line down each.
  let split = smoothstep(0.55, 0.95, film4.w) * cool;
  s.kelvin = core + 40.0 * (heat - 0.5) - 165.0 * cool * sqrt(cool) -
             film * (45.0 + 185.0 * cool) * (1.0 - split);
  s.slope = film4.xy * (0.5 + 1.2 * cool) + vec2f(hx - f.y, hz - f.y) / kHeatTexel;
  s.rock = 0.7 * smoothstep(0.7, 1.0, cool) * film;
  s.rough = mix(body.lava2.z, body.lava2.y, film);
  s.lit = 0.0;
  s.open = 1.0;
  return s;
}

// A RAFT'S TOP, `s` m inside its edge.
fn rock_seen(hit: RaftHit, s: f32, skin: vec4f, cs: vec2f) -> Seen {
  let core = body.lava0.x;
  let hot = body.lava0.y;
  let cold = body.lava0.z;
  let row = rafts[u32(hit.id)];
  let age = row.at.w;
  let struck = clamp(row.sink.z, 0.0, 1.0);
  let sunk = clamp(row.turn.w, 0.0, 1.0);
  let young = exp(-3.5 * age);
  // Its hollows are thinner and hotter than its folds.
  let warm = clamp(young + 0.5 * sunk, 0.0, 1.0);
  var kelvin = mix(cold, hot, sqrt(warm)) + 260.0 * (0.45 - skin.w) * (0.35 + 0.65 * warm) +
               190.0 * struck * (1.0 - skin.w);
  // The cracks close as it ages; a blow, a squeeze or its sinking opens them.
  let th = mix(0.12, 0.93, smoothstep(0.0, 0.8, age)) - 0.6 * struck - 0.5 * sunk -
           0.25 * clamp(row.go.z, 0.0, 1.0);
  let crack = cracks_open(skin.z, th);
  kelvin = mix(kelvin, core - 15.0 - 130.0 * (1.0 - skin.z), crack);
  // Its thin edge is hot through.
  let rim = exp(-max(s, 0.0) / (0.035 * (1.0 + young)));
  kelvin = mix(kelvin, core - 190.0, rim * (0.55 + 0.45 * young));
  var o: Seen;
  o.kelvin = kelvin;
  o.slope = turned_back(skin.xy, cs) * (1.3 + 0.7 * body.lava1.z) -
            hit.out * (1.1 * exp(-max(s, 0.0) / 0.035)) +
            turned_back(row.sink.xy, cs) * (-0.5 * sunk);
  o.rock = 1.0 - crack;
  o.rough = body.lava2.y + 0.25 * age;
  o.lit = 0.5 * exp(-max(s, 0.0) / 0.12) + 0.05;
  o.open = 0.12 + 1.1 * smoothstep(0.1, 0.8, skin.w);
  return o;
}

fn blend(a: Seen, b: Seen, k: f32) -> Seen {
  return Seen(mix(a.kelvin, b.kelvin, k), mix(a.slope, b.slope, k), mix(a.rock, b.rock, k),
              mix(a.rough, b.rough, k), mix(a.lit, b.lit, k), mix(a.open, b.open, k));
}

fn ids_at(p: vec2f) -> vec4f {
  let side = vec2i(textureDimensions(raft_map));
  return textureLoad(raft_map, vec2i(fract(p / kLavaTile) * vec2f(side)) % side, 0);
}

struct Edge {
  hit: RaftHit,
  skin: vec4f,
  cs: vec2f,
  s: f32,  // m inside its torn edge
}

// The raft over `p` with its edge torn by its own skin.
fn edge_at(p: vec2f, dx: vec2f, dy: vec2f) -> Edge {
  var e: Edge;
  e.hit = raft_over(p, ids_at(p), lake.now.y);
  e.skin = vec4f(0.0, 0.0, 0.0, 0.5);
  e.cs = vec2f(1.0, 0.0);
  if (e.hit.id >= 0) {
    let row = rafts[u32(e.hit.id)];
    e.cs = row.turn.xy;
    let shift = vec2f(row.sink.w * 7.13, row.sink.w * 3.71);
    e.skin = textureSampleGrad(crust_skin, tile_repeat, e.hit.q / kSkinTile + shift,
                               turned(dx, e.cs) / kSkinTile, turned(dy, e.cs) / kSkinTile);
  }
  e.s = e.hit.s + 0.13 * (e.skin.w - 0.5) - 0.035 * e.skin.z;
  return e;
}

// THE LAVA at the tile's point `p`, seen along `dir`.
fn lava_seen(p: vec2f, dx: vec2f, dy: vec2f, dir: vec3f, foot: f32) -> Seen {
  let soft = max(0.6 * foot, 0.004);
  let top = edge_at(p, dx, dy);
  let over = smoothstep(-soft, soft, top.s);
  var rock: Seen;
  if (over > 0.0) {
    rock = rock_seen(top.hit, top.s, top.skin, top.cs);
    if (over >= 1.0) {
      return rock;
    }
  }
  // Down between them: on under the rafts' tops to the melt, or against a raft's side.
  let run = dir.xz * (kRaftStands / max(-dir.y, 0.28));
  let near = smoothstep(0.09, 0.03, foot);
  let q = p + run * near;
  // Farther from every raft than the ray runs, or too far off to tell: nothing stands in its way.
  var low = top;
  if (near > 0.0 && top.s > -(1.3 * length(run) + 0.12)) {
    low = edge_at(q, dx, dy);
  }
  var below = melt_seen(q, dx, dy, low.s);
  let side = smoothstep(-soft, soft, low.s) * near;
  if (side > 0.0) {
    // The nearer the top the ray met it, the more of the side it has under its edge.
    let deep = clamp(1.0 - low.s / max(length(run), 1e-3), 0.0, 1.0);
    var wall: Seen;
    wall.kelvin = mix(body.lava0.y - 60.0, body.lava0.x - 70.0, deep * deep) - 120.0 * low.skin.w;
    wall.slope = -low.hit.out * 2.5;
    wall.rock = 0.4;
    wall.rough = 0.5;
    wall.lit = 0.5;
    wall.open = 1.0;
    below = blend(below, wall, side);
  }
  if (over > 0.0) {
    return blend(below, rock, over);
  }
  return below;
}

// What is left of the sky and the sun once they have come down through the smoke a lake stands
// under and glows into: a pale sky mirrored whole turns orange melt pink and black rock blue.
const kLakeSmoke = vec3f(0.62, 0.30, 0.15);

// The light a surface as `s` sends toward `v`; `melt` the glow round it. Under a roof no sky and no
// sun is read.
fn lava_light(s: Seen, n: vec3f, v: vec3f, sun: vec3f, melt: vec3f, open_sky: f32,
              xz: vec2f) -> vec3f {
  let cos_v = max(dot(n, v), 0.08);
  let room = film_white * room_at(xz, body.flow.w);
  let r = reflect(-v, n);
  var around = room * PI;
  var above = room;
  if (open_sky > 0.0) {
    around += sky_irradiance(n) * kLakeSmoke * open_sky;
    let up = sky_luminance(normalize(vec3f(r.x, max(r.y, 0.01), r.z)));
    above = mix(room, up * kLakeSmoke, open_sky);
  }
  var lit = vec3f(0.0);
  var spec = vec3f(0.0);
  if (sun.r > 0.0) {
    lit = sun * max(dot(n, frame.sun.xyz), 0.0);
    spec = sun * ggx(n, v, frame.sun.xyz, s.rough, 0.05);
  }
  let flank = 1.0 - n.y * n.y;
  lit = body.crust.rgb * ((lit + around * s.open) / PI + melt * s.lit * (0.15 + 2.5 * flank));
  // Its glassy rind mirrors the room over it and, low over the lake, the glow of the melt.
  let round = mix(0.3 * melt, above * s.open, smoothstep(0.02, 0.45, r.y));
  let gloss = 1.0 - s.rough;
  let mirror = round * fresnel(cos_v, 0.05) * gloss * mix(gloss, 1.0, s.rock);
  return lit * s.rock + mirror + spec + lava_glow(s.kelvin);
}

// The sun on the lake at the world's height `y` over `xz`: none under a roof.
fn lake_sun(y: f32, xz: vec2f) -> vec3f {
  if (body.flow.z <= 0.0 || frame.sun.y < 0.0) {
    return vec3f(0.0);
  }
  return sun_light(y, xz) * kLakeSmoke * body.flow.z;
}

// The lake's light `c` through the air to the eye. The haze a game lays over a pool glows with it
// and lies thickest on it, so all of it would grey the black of the rock it stands on: the lake
// keeps part of its own contrast.
const kThroughHaze = 0.65;
fn lava_haze(c: vec3f, uv: vec2f, dist: f32) -> vec3f {
  return mix(haze(c, uv, dist), c, kThroughHaze * (1.0 - smoothstep(15.0, 60.0, dist)));
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  film_white = in.light.w;
  film_gain = in.gain;
  let gx = dpdx(in.xz);
  let gy = dpdy(in.xz);
  let foot = sqrt(max(length(gx) * length(gy), 1e-8));
  let t = frame.time.x;
  let dist = length(in.rel);
  let dir = in.rel / dist;
  let world_y = in.rel.y + frame.eye.y;
  let pixel = vec2i(in.position.xy);
  let uv = in.position.xy * frame.size.zw;
  let feather = smoothstep(0.0, 0.04, max(behind_distance(pixel, uv) - dist, 0.0));
  // Looked up where the ray, bent by the hot air it crossed, lands.
  var at = in.xz;
  if (body.fx.y > 0.0) {
    let top = body.info.x + kShimmerHeight;
    let enter = select(0.0, (top - frame.eye.y) / min(dir.y, -1e-4), frame.eye.y > top);
    let th = bend(dir, max(enter, 0.0), dist, t);
    let across = normalize(vec2f(-dir.z, dir.x) + vec2f(1e-6, 0.0));
    let along = vec2f(dir.x, dir.z) / max(length(dir.xz), 1e-4);
    let shift = across * th.x * dist + along * th.y * dist / max(abs(dir.y), 0.1);
    at += shift * min(1.0, 0.15 / max(length(shift), 1e-6));
  }
  let s = lava_seen(at + body.lava_tile.xy, gx, gy, dir, foot);
  let slope = s.slope * min(1.0, 3.0 / max(length(s.slope), 1e-6));
  let n = normalize(vec3f(-slope.x, 1.0, -slope.y));
  var c = lava_light(s, n, -dir, lake_sun(world_y, in.xz), in.light.rgb, body.flow.z,
                     in.xz);
  c = mix(textureLoad(scene_colour, pixel, 0).rgb, c, feather);
  var out: FragmentOut;
  out.colour = vec4f(lava_haze(c, uv, dist), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.rel, 1.0), in.position.xy), 0.0, 0.0);
  return out;
}

// THE BUBBLES AND THE DROPS: rows of the body's own, in the world.
struct Blob {
  at: vec4f,    // x, y, z (m), its radius now (m)
  go: vec4f,    // a drop's velocity (m/s); 0 a bubble, 1 a drop
  more: vec4f,  // how far through its life (0..1), its mark, its age (s), 0
}
@group(2) @binding(8) var<storage, read> blobs: array<Blob>;

const kBlobRings = 8u;
const kBlobSides = 14u;

struct BlobOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) normal: vec3f,
  @location(2) skin: vec2f,
  @location(3) @interpolate(flat) row: u32,
  @location(4) @interpolate(flat) light: vec4f,
  @location(5) @interpolate(flat) gain: f32,
}

@vertex
fn vs_blob(@builtin(vertex_index) vid: u32, @builtin(instance_index) i: u32) -> BlobOut {
  let b = blobs[i];
  let quad = vid / 6u;
  let k = vid % 6u;
  let ring = quad / kBlobSides + select(0u, 1u, k == 2u || k == 3u || k == 5u);
  let side = quad % kBlobSides + select(0u, 1u, k == 1u || k == 4u || k == 5u);
  let phi = 6.2831853 * f32(side) / f32(kBlobSides);
  let drop = b.go.w > 0.5;
  let theta = select(1.72, 3.14159265, drop) * f32(ring) / f32(kBlobRings);
  var d = vec3f(sin(theta) * cos(phi), cos(theta), sin(theta) * sin(phi));
  let mark = b.more.y * 40.0;
  // No blob is a ball: its own lumps, a drop's rolling as it flies.
  let roll = select(0.0, 5.0 * b.more.z, drop);
  let lump = 1.0 + select(0.05, 0.22, drop) * sin(3.1 * d.x + mark + roll) * sin(2.7 * d.z + 1.7 * mark) +
             select(0.05, 0.14, drop) * sin(5.3 * d.y + 2.3 * mark - roll);
  var p = d * lump * b.at.w;
  var n = d;
  if (drop) {
    // Drawn out along its flight.
    let speed = length(b.go.xyz);
    let way = b.go.xyz / max(speed, 1e-3);
    let along = dot(p, way);
    p += way * along * min(0.2 * speed, 1.0);
    n = normalize(n - way * dot(n, way) * 0.6);
  } else {
    p.y *= 0.55 + 0.4 * b.more.x;
    n = normalize(vec3f(d.x, d.y * 1.2 + 0.05, d.z));
  }
  var out: BlobOut;
  out.rel = b.at.xyz + p - frame.eye.xyz;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.normal = n;
  out.skin = (d.xz * (1.0 + 0.6 * (1.0 - d.y)) * max(b.at.w, 0.09) * 1.6) / kSkinTile + b.more.y * 5.0;
  out.row = i;
  out.light = lake_light();
  out.gain = film_gain;
  return out;
}

@fragment
fn fs_blob(in: BlobOut) -> FragmentOut {
  film_white = in.light.w;
  film_gain = in.gain;
  let b = blobs[in.row];
  let dist = length(in.rel);
  let v = -in.rel / dist;
  let core = body.lava0.x;
  let skin = textureSample(crust_skin, tile_repeat, in.skin);
  let film = textureSample(melt_skin, tile_repeat, in.skin * 1.3 + 0.3);
  let n0 = normalize(in.normal);
  var s: Seen;
  s.lit = 0.0;
  s.open = 1.0;
  if (b.go.w > 0.5) {
    // A drop: molten, skinning over as it flies, the small ones first.
    let cooled = clamp(b.more.z * (0.22 + 0.004 / max(b.at.w, 0.004)), 0.0, 1.0);
    s.kelvin = core + 10.0 - 260.0 * cooled - film.z * (70.0 + 220.0 * cooled) -
               150.0 * pow(1.0 - abs(dot(n0, v)), 2.0);
    s.rough = 0.25;
    s.rock = 0.5 * cooled;
  } else {
    // A bubble: its skin stretches, thins and tears into glowing nets before it goes.
    let u = b.more.x;
    let thin = u * u;
    let torn = smoothstep(0.98 - 0.85 * thin, 1.12 - 0.7 * thin, skin.z * 1.1 + 0.35 * thin * n0.y);
    // It rises as melt, skins over as it grows, and stays hot where it stands in the lake.
    let skinned = smoothstep(0.05, 0.6, u);
    let foot = smoothstep(0.55, 0.0, n0.y);
    let dark = core - 50.0 - skinned * (210.0 + 170.0 * film.z) * (1.0 - 0.75 * foot) - 60.0 * film.z;
    s.kelvin = mix(dark + 110.0 * thin * max(n0.y, 0.0), core + 25.0, torn);
    s.rough = 0.2;
    s.rock = (1.0 - torn) * 0.7;
  }
  let n = normalize(n0 + vec3f(-skin.x, 0.0, -skin.y) * 0.5);
  let sun = lake_sun(in.rel.y + frame.eye.y, in.rel.xz + frame.eye.xz);
  let c = lava_light(s, n, v, sun, in.light.rgb, body.flow.z, in.rel.xz + frame.eye.xz);
  let uv = in.position.xy * frame.size.zw;
  var out: FragmentOut;
  out.colour = vec4f(lava_haze(c, uv, dist), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.rel, 1.0), in.position.xy), 0.0, 0.0);
  return out;
}

// THE VIEW FROM INSIDE IT: one triangle over the screen when the eye is under the level.
struct UnderOut {
  @builtin(position) position: vec4f,
}

@vertex
fn vs_under(@builtin(vertex_index) vid: u32) -> UnderOut {
  let p = vec2f(f32((vid << 1u) & 2u), f32(vid & 2u));
  var out: UnderOut;
  out.position = vec4f(p * 2.0 - 1.0, 0.0, 1.0);
  return out;
}

// The camera-relative direction through the screen's point `uv`.
fn ray_at(uv: vec2f) -> vec3f {
  let ndc = vec2f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
  let p = frame.inv_view_proj * vec4f(ndc, 0.5, 1.0);
  return normalize(p.xyz / p.w);
}

fn luma(c: vec3f) -> f32 {
  return dot(c, vec3f(0.2126, 0.7152, 0.0722));
}

// The melt's film round the world's point `q`, seen along `dir`: its thickness and its folds.
fn melt_round(q: vec3f, dir: vec3f, lod: f32) -> vec2f {
  var w = pow(abs(dir), vec3f(4.0));
  w /= w.x + w.y + w.z;
  let x = textureSampleLevel(melt_skin, tile_repeat, q.zy, lod).zw;
  let y = textureSampleLevel(melt_skin, tile_repeat, q.xz + 0.37, lod).zw;
  let z = textureSampleLevel(melt_skin, tile_repeat, q.xy + 0.71, lod).zw;
  return x * w.x + y * w.y + z * w.z;
}

// The melt's luminance against a white face's, all round the eye.
const kUnderKey = 0.62;
// The goo a game's reach lets the eye into: its colour at a luminance of 1 (a light red), each
// band's attenuation times the reach (red carries farthest), and how far it lights what is in it.
const kGooTint = vec3f(1.0, 0.20, 0.035) / 0.3582;
const kGooBands = vec3f(0.6, 1.1, 1.6);
const kGooLift = 1.4;
const kGooGlow = 0.42;  // a wall's own glow in it, a share of the goo's: what stands in lava is as hot

@fragment
fn fs_under(in: UnderOut) -> FragmentOut {
  let t = frame.time.x;
  let uv0 = in.position.xy * frame.size.zw;
  let core = body.lava0.x;
  let key = white_luminance() * kUnderKey / max(luma(glow_at(core)), 1e-6);
  let reach = body.fx.w;
  // It is thick: the view sways slowly with it.
  let sway = select(0.0, 0.006, reach > 0.0);
  let uv = uv0 + sway * vec2f(sin(t * 0.6 + uv0.y * 7.0), cos(t * 0.5 + uv0.x * 5.0));
  let pixel = vec2i(clamp(uv, vec2f(0.0), vec2f(0.9999)) * frame.size.xy);
  let dir = ray_at(uv);
  let depth = max(body.info.x - frame.eye.y, 0.0);
  let ts = select(1e9, depth / max(dir.y, 1e-5), dir.y > 1e-5);
  let behind = behind_distance(pixel, uv);
  // Two veils of melt a stride and an arm's length off, heaving upward past the eye at their own
  // speeds, so it stands in something and moves through it.
  let eye = frame.eye.xyz;
  let far = melt_round((eye + dir * 1.5 - vec3f(0.0, 0.16 * t, 0.0)) / 3.1, dir, 2.0);
  let push = (far - 0.5) * 0.22;
  let close = melt_round((eye + dir * 0.55 - vec3f(0.03 * t, 0.27 * t, 0.0)) / 1.3 + push.xyx, dir, 2.5);
  let cool = clamp(0.62 * far.x + 0.35 * close.x, 0.0, 1.0);
  let vein = smoothstep(0.35, 0.9, far.y) * (1.0 - 0.5 * close.x);
  var out: FragmentOut;
  out.motion = vec4f(0.0);
  if (reach <= 0.0) {
    // Opaque: the melt itself, and what touches the eye through its first few centimetres.
    let melt = glow_at(core - 40.0 - 230.0 * cool + 90.0 * vein) * key;
    out.colour = vec4f(mix(melt, textureLoad(scene_colour, vec2i(in.position.xy), 0).rgb,
                           exp(-behind * 120.0)), 1.0);
    return out;
  }
  let path = min(behind, ts);
  let through = exp(-path * kGooBands / reach);
  // Dimmer is redder, as with anything that glows: where it has cooled, and where little of it
  // lies before what the eye sees.
  let heat = (1.3 - 0.9 * cool + 0.35 * vein) * (0.55 + 0.45 * (1.0 - through.r));
  let goo = white_luminance() * kUnderKey * kGooTint * heat * vec3f(1.0, heat, heat * heat);
  let seen = textureLoad(scene_colour, pixel, 0).rgb;
  let glow = white_luminance() * kUnderKey * kGooTint * vec3f(1.0, 0.7, 0.4);
  var beyond = (seen.r + luma(seen)) * kGooLift * kGooTint * vec3f(1.0, 0.8, 0.5) + kGooGlow * glow;
  if (ts < behind) {
    // THE CRUST FROM BELOW: the rafts pass overhead as dark slabs, red through where they are thin,
    // the open melt between them bright. Nothing of the room shows through it.
    let p = dir.xz * ts + eye.xz + body.lava_tile.xy;
    let foot = ts * 0.003 / max(dir.y, 0.05);
    let lid = edge_at(p, vec2f(foot, 0.0), vec2f(0.0, foot));
    let soft = max(foot, 0.03);
    let over = smoothstep(-soft, 2.0 * soft, lid.s);
    let hot = exp(-max(lid.s, 0.0) / 0.09);
    let under = core - 270.0 - 120.0 * lid.skin.w + 170.0 * hot + 150.0 * lid.skin.z * lid.skin.z;
    let open = core + 20.0 - 110.0 * far.x;
    let wide = smoothstep(0.35, 0.05, dir.y);
    beyond = glow_at(mix(mix(open, under, over), core - 150.0, wide)) * key;
  }
  out.colour = vec4f(beyond * through + goo * (1.0 - through), 1.0);
  return out;
}
