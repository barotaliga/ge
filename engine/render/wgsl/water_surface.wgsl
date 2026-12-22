// THE WATER'S SURFACE, ITS SHARED HALF (render/water.hpp; docs/water.md § Drawn): the bindings, the
// vertex stage and what both fragment stages read, included by render/water.wgsl (the surface from
// above) and render/water_below.wgsl (from below), each its own module under the embedding's cap.
// A grid of nested square levels round the eye at the body's level.
//
// THE GEOMETRY: level i is kGrid x kGrid quads of `spacing * 2^i`, centred on the eye snapped to
// twice its spacing, so no vertex slides over the waves as the eye moves; toward its edge a
// level's odd vertices morph onto the coarser level's grid, and a coarse vertex a finer level
// covers sinks under it (the terrain's scheme, render/terrain.hpp). The last level's rim runs
// out to the horizon. Every vertex is clamped into the body's box, and a fragment outside it is
// dropped; the shore is where the opaque ground stands over the water (the depth test).
//
// THE WAVES are the simulation's components (water/waves.hpp), summed in its formula: a linear
// wave with its second-order crest, eta = a sin(phi) - 1/2 k a^2 cos(2 phi), the height a
// function of the undisplaced point, so the drawn crest is the crest a float rides. A vertex
// keeps the components at least four of its level's spacings long (faded in up to eight). Every
// pixel sums their slopes and the DETAIL components' (the picture's own, shorter than the
// simulation keeps), each faded out as its wavelength falls under four pixels; the slope
// variance a pixel cannot resolve (the faded components' and the spectrum's tail past the
// detail band) becomes the sun's glitter's roughness, so far water glints as a broad path and
// never shimmers. The WAKES' rings (water/wake.hpp, render/wgsl/water_rings.wgsl) are summed
// once a frame into the body's wakes' map, three nested squares round the eye (render/water_wakes.wgsl);
// the vertex and the pixel read the level whose texel their footprint resolves (`wake_read`),
// so a swimmer's hundred rings cost a few taps a pixel. A body without a map sums them here.
//
// THE RAIN'S RINGS (`rain_rings`): every drop of 2 mm and more that lands sets off a ring that
// runs out at about the slowest a ripple runs (0.25 m/s) and dies in about a second, its
// crests lengthening as the longer waves run ahead (a smaller drop's ring is a few centimetres
// and gone in a blink, too small to draw). The drops are the frame's (frame.mist.z, a
// m^2 a second, under the body's open sky); they are dealt to cells in ten offset layers, each
// cell at most one ring at a time, so past what the cells can hold (about 30 a m^2 a second) the
// near water is all rings. A ring's crests too short for the pixel go to the glitter's
// roughness, as a wave's do, so a lake far off in the rain is dulled rather than ringed.
//
// THE GUSTS, THE STIR AND THE CAUSTICS: render/wgsl/water_body.wgsl. THE MIRROR (`mirror_along`):
// a body the game drew a planar mirror for (render/water.hpp's WaterViews) reads each pixel's
// reflected ray where its mirror image lands, the reflected leg's length off the mirror's depth.
//
// THE LIGHT is render/wgsl/water_light.wgsl's `shade_water`, the moving water's too.
#include "render/wgsl/frame.wgsl"

override kGrid: u32 = 64u;
// The surface drawn from below ("water.below"): a covered coarse vertex RISES out of the way
// instead of sinking (seen from under the water, a sunk one would hang between the eye and the
// bed), and the depth test keeps the nearest, the true surface.
override kBelow: bool = false;
// The body's underside drawn from the air under it ("water.underside", render/water_underside.wgsl):
// the same surface at the body's floor (`sun.z`) instead of its level, without the wakes' rings
// (they run on the top).
override kUnderside: bool = false;
// Built for a body with nothing white on it, no rain on it and no rings to sum a pixel at a time
// (render/water.cpp's `quiet`, a pool's most frames): their code is left out, which a pixel
// otherwise pays for in registers without running it.
override kQuiet: bool = false;
const kUnderReach = 6.0;  // m: how far past the top's box the underside is laid (kWaterUnderReach)




@group(1) @binding(0) var<uniform> body: WaterBody;
@group(1) @binding(1) var<storage, read> waves: array<Wave>;  // the simulation's, then the detail
@group(1) @binding(2) var scene_colour: texture_2d<f32>;
@group(1) @binding(3) var scene_depth: texture_2d<f32>;      // R32F: the opaque depth
@group(1) @binding(4) var<storage, read> rings: array<Ring>;  // the body's wake, newest first
@group(1) @binding(5) var shore: texture_2d<f32>;  // R8: where on its box it may be drawn
@group(1) @binding(6) var mirror: texture_2d<f32>;  // the planar mirror (a 0: sky), or a blank
@group(1) @binding(7) var mirror_depth: texture_depth_2d;
@group(1) @binding(8) var up_view: texture_2d<f32>;  // the view straight up (a 0: sky), or a blank
// The room round the eye (render/room_probe.hpp), or a 1-texel blank cube: where the reflected
// ray's image falls off the planar mirror's picture.
@group(1) @binding(9) var room_probe: texture_cube<f32>;
// The view up's depth (reversed: near / height over the level; 0 where it shows the sky).
@group(1) @binding(10) var up_depth: texture_depth_2d;
// The wakes baked this frame (render/water_wakes.wgsl, set_water_wakes): three levels stacked
// down the texture, a body's map beside another's, rgba the height, its slope (x, z) and the slope variance too fine for a level.
@group(1) @binding(11) var wake_map: texture_2d<f32>;

#include "render/wgsl/water_light.wgsl"
#include "render/wgsl/water_body.wgsl"
#include "render/wgsl/water_rings.wgsl"

// The refractive index of water for red, green and blue light (656, 546 and 450 nm).
const kWaterEta = vec3f(1.331, 1.334, 1.339);

// Light leaving water into air at `cos_i` to the normal, the water's index `eta`: the exact
// Fresnel reflectance of the two polarisations, averaged; 1 past the critical angle (total
// internal reflection).
fn fresnel_exit(cos_i: f32, eta: f32) -> f32 {
  let s2 = eta * eta * max(1.0 - cos_i * cos_i, 0.0);
  if (s2 >= 1.0) {
    return 1.0;
  }
  let ct = sqrt(1.0 - s2);
  let rs = (eta * cos_i - ct) / (eta * cos_i + ct);
  let rp = (eta * ct - cos_i) / (eta * ct + cos_i);
  return 0.5 * (rs * rs + rp * rp);
}

// The reflectance per colour at `cos_i`, averaged over normals tilted in the plane of incidence by
// `tilt` rad rms: three Gauss-Hermite nodes (0 and +-sqrt(3) tilt, weighed 2/3 and 1/6 each).
fn fresnel_exit_rough(cos_i: f32, tilt: f32) -> vec3f {
  let a = acos(clamp(cos_i, 0.0, 1.0));
  var r = vec3f(0.0);
  for (var k = -1; k <= 1; k++) {
    let c = cos(clamp(a + f32(k) * 1.7320508 * tilt, 0.0, 1.5707963));
    let w = select(1.0 / 6.0, 2.0 / 3.0, k == 0);
    r += w * vec3f(fresnel_exit(c, kWaterEta.r), fresnel_exit(c, kWaterEta.g),
                   fresnel_exit(c, kWaterEta.b));
  }
  return r;
}

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,  // camera-relative world position, m
  @location(1) xz: vec2f,   // the undisplaced world plan position, m
  @location(2) @interpolate(flat) level: u32,  // the clipmap level drawn (0 the finest)
}

const kMorphEnd = 0.95;

// The height of the components at least `shortest` m long (faded in to twice that) at `xz`.
fn height_at(xz: vec2f, t: f32, shortest: f32) -> f32 {
  var h = 0.0;
  let n = u32(body.info.z);
  for (var i = 0u; i < n; i++) {
    let w = waves[i];
    let k = w.more.y;
    let keep = smoothstep(shortest, 2.0 * shortest, 6.2831853 / k);
    if (keep <= 0.0) {
      continue;
    }
    let a = w.dir.z * body.info.y;
    let phi = dot(w.dir.xy, xz) - w.dir.w * t + w.more.x;
    h += keep * (a * sin(phi) - 0.5 * k * a * a * cos(2.0 * phi));
  }
  return h;
}

const kRainLayers = 10;
const kRainCell = 0.6;    // m: a layer's cells, at most one ring alive in each
const kRainLife = 0.9;    // s: a ring's life
const kRainSpeed = 0.25;  // m/s: its front's, about the slowest ripple's
const kRainSlope = 0.4;   // a 2 mm drop's ring's steepest slope, new

// Four numbers from 0 up to 1 off a cell, an epoch and a layer: an integer hash, the same on
// every GPU.
fn rain_hash(c: vec2i, epoch: i32, layer: i32) -> vec4f {
  var h = vec4u(bitcast<u32>(c.x), bitcast<u32>(c.y), bitcast<u32>(epoch), u32(layer) + 1u);
  h = h * 1664525u + 1013904223u;
  h.x += h.y * h.w;
  h.y += h.z * h.x;
  h.z += h.x * h.y;
  h.w += h.y * h.z;
  h = h ^ (h >> vec4u(16u));
  h.x += h.y * h.w;
  h.y += h.z * h.x;
  h.z += h.x * h.y;
  h.w += h.y * h.z;
  return vec4f(h >> vec4u(8u)) * (1.0 / 16777216.0);
}

// The rings' slope at `xz` (x, z) and the slope variance too fine for a pixel `foot` m across.
fn rain_rings(xz: vec2f, t: f32, foot: f32) -> vec3f {
  let drops = frame.mist.z * body.rough.w;
  if (drops <= 0.0) {
    return vec3f(0.0);
  }
  let size = clamp(frame.mist.w / 2.0, 0.4, 1.6);
  let s0 = kRainSlope * size;
  // The share of cells that hold a ring each life: the drops over what the layers can hold.
  let hold = f32(kRainLayers) / (kRainCell * kRainCell * kRainLife);
  let p = 1.0 - exp(-drops / hold);
  // A ring's crests cover about a tenth of its cell over its life; what the cells cannot hold
  // roughens the water whatever the pixel.
  // The variance the pixel cannot resolve is the rings' expected one (a fifth of the new slope's
  // square over a life), not the rings under this pixel, so far water dulls evenly.
  let cover = 0.1;
  let unresolved = 1.0 - smoothstep(2.0 * foot, 4.0 * foot, 0.08);
  let mean = 0.5 * 0.21 * s0 * s0 * cover;
  var out = vec3f(0.0, 0.0,
                  min(0.05, mean * (f32(kRainLayers) * p * unresolved + max(0.0, drops / hold - p))));
  // Past twice a pixel the longest crest a ring has, every ring is the roughness alone.
  if (2.0 * foot >= 0.13) {
    return out;
  }
  for (var l = 0; l < kRainLayers; l++) {
    let shift = fract(vec2f(0.7548777, 0.5698403) * f32(l)) * kRainCell;
    let g = (xz + shift) / kRainCell;
    let base = vec2i(floor(g - 0.5));
    for (var j = 0; j < 4; j++) {
      let c = base + vec2i(j & 1, j >> 1);
      let lead = rain_hash(c, 0, l).x;
      let clock = t / kRainLife + lead;
      let epoch = i32(floor(clock));
      let age = clock - f32(epoch);
      let h = rain_hash(c, epoch, l);
      if (h.z >= p) {
        continue;
      }
      // Within the middle fifth of its cell, so the four nearest cells hold every ring in reach.
      let at = (vec2f(c) + 0.4 + 0.2 * h.xy) * kRainCell - shift;
      let e = xz - at;
      let r = length(e);
      let front = kRainSpeed * kRainLife * age;
      let lambda = 0.03 + 0.1 * age;  // 0.13 at its end
      let k = 6.2831853 / lambda;
      let x = (r - front) / (0.6 * lambda);
      let fade = (1.0 - age) * (1.0 - age);
      let a = s0 * fade * (0.6 + 0.8 * h.w);
      let keep = smoothstep(2.0 * foot, 4.0 * foot, lambda);
      if (keep <= 0.0 || abs(x) > 2.0) {
        continue;
      }
      let w = keep * a * exp(-x * x) * sin(k * (r - front));
      out.x += w * e.x / max(r, 1e-4);
      out.y += w * e.y / max(r, 1e-4);
    }
  }
  return out;
}


// THE WAKES BAKED (render/water_wakes.wgsl): level L's square, kWakeTexels a side of texels
// body.wakes.z * 4^L m across, centred on (body.wakes.x, y), lies in rows L * kWakeTexels on down
// the map, its waves shorter than two of its texels already gone to the variance in a. Read at
// `xz` for waves at least `shortest` m long: the finest level whose texels keep no shorter waves,
// eased into the next one up across each factor of four, and out to the next coarser one at its
// square's edge; nothing past the coarsest's.
const kWakeTexels = 256.0;
const kWakeMaps = 4.0;  // side by side in the texture, this body's the body.wakes.w'th (from 1)
struct WakeTap {
  v: vec4f,  // the level's height, slope (x, z) and variance
  w: f32,    // its weight there: 1 inside its square, falling to 0 at its edge
}
fn wake_level(xz: vec2f, level: f32) -> WakeTap {
  let s = body.wakes.z * exp2(2.0 * level);
  let uv = (xz - body.wakes.xy) / (s * kWakeTexels) + 0.5;
  let edge = max(abs(uv.x - 0.5), abs(uv.y - 0.5)) * 2.0;
  let w = 1.0 - smoothstep(0.85, 1.0, edge);
  if (w <= 0.0) {
    return WakeTap(vec4f(0.0), 0.0);
  }
  // Kept half a texel inside its own rows, so the filter never reads the level beside it.
  let half = 0.5 / kWakeTexels;
  let row = clamp(uv, vec2f(half), vec2f(1.0 - half));
  let c = textureSampleLevel(wake_map, linear_clamp, vec2f((row.x + body.wakes.w - 1.0) / kWakeMaps,
                                                          (row.y + level) / 3.0), 0.0);
  return WakeTap(c, w);
}
fn wake_read(xz: vec2f, shortest: f32) -> vec4f {
  let f = clamp(0.5 * log2(max(shortest, 1e-6) / (2.0 * body.wakes.z)), 0.0, 2.0);
  let level = floor(f);
  var out = vec4f(0.0);
  var left = 1.0;
  for (var l = level; l < 3.0; l += 1.0) {
    let tap = wake_level(xz, l);
    var take = left * tap.w;
    if (l == level) {
      take *= 1.0 - (f - level);
    }
    out += tap.v * take;
    left -= take;
    if (left <= 0.0) {
      break;
    }
  }
  return out;
}

// THE SURFACE'S SLOPE at a pixel's point: the waves its footprint `foot` m resolves (the detail
// band's raised and laid by the gusts, the chop's), the wakes, the rain's rings and the stir; x, y the slope
// (d/dx, d/dz), z the slope variance the pixel cannot resolve.
fn surface_slope(xz: vec2f, t: f32, foot: f32) -> vec3f {
  var slope = vec2f(0.0);
  let gust = gust_at(xz, t);
  var lost = body.rough.x * gust * gust + body.rough.y;
  let total = waves_drawn();
  for (var i = 0u; i < total; i++) {
    let w = waves[i];
    let k = w.more.y;
    let a = wave_amplitude(i, w, gust);
    let keep = smoothstep(2.0 * foot, 4.0 * foot, 6.2831853 / k);
    lost += (1.0 - keep) * 0.5 * (k * a) * (k * a);
    if (keep <= 0.0) {
      continue;
    }
    let phi = dot(w.dir.xy, xz) - w.dir.w * t + w.more.x;
    slope += keep * (a * cos(phi) + k * a * a * sin(2.0 * phi)) * w.dir.xy;
  }
  // The body's map, or its rings summed here (more bodies with rings on screen than maps).
  var wake = vec4f(0.0);
  if (body.wakes.w > 0.5) {
    wake = wake_read(xz, 2.0 * foot);
  } else if (!kQuiet && body.wake.x > 0.0) {
    wake = wake_at(xz, t, 2.0 * foot);
  }
  slope += wake.yz;
  lost += wake.w;
  if (!kQuiet) {
    let rain = rain_rings(xz, t, foot);
    slope += rain.xy;
    lost += rain.z;
  }
  // The stir's ripples are a few tens of centimetres long: a far pixel takes them as roughness.
  let keep = smoothstep(2.0 * foot, 4.0 * foot, 0.3);
  if (keep > 0.0) {
    slope += keep * stir_at(xz, t);
  }
  lost += (1.0 - keep) * body.air.y * body.air.y;
  return vec3f(slope, lost);
}

// Where a camera-relative point lands on the screen (uv), and whether it is in front (z: 1).
fn screen_at(p: vec3f) -> vec3f {
  let c = frame.view_proj * vec4f(p, 1.0);
  if (c.w <= 1e-4) {
    return vec3f(0.0);
  }
  return vec3f(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5, 1.0);
}

// The planar mirror along the ray `r` from the surface at `rel` (`dist` m from the eye): where its
// mirror image lands (the reflected leg's length read off the mirror's depth at the pixel's own
// uv), its colour, and in a: 1 where the mirror shows the map, 0 where it shows a sky face, under 0
// where the image falls off the mirror's picture's top or bottom or on nothing drawn (the caller's
// room, never the sky; off a side, the edge's column): -1 with the edge row's map in rgb, -2 with
// nothing; `leg` the reflected leg's length, m.
fn mirror_along(rel: vec3f, r: vec3f, uv: vec2f, dist: f32, leg: ptr<function, f32>) -> vec4f {
  let size = vec2f(textureDimensions(mirror_depth));
  let at = vec2i(clamp(uv * size, vec2f(0.0), size - 1.0));
  let z = textureLoad(mirror_depth, at, 0);
  var far = 60.0;
  if (z > 0.0) {
    let ndc = vec2f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    let p = frame.inv_view_proj * vec4f(ndc, z, 1.0);
    far = length(p.xyz / p.w);
  }
  *leg = clamp(far - dist, 0.05, 200.0);
  // The ray's mirror image: its height turned over about the level.
  // Off a side the image is read on along the edge's column (what lies just past the edge is
  // most like the edge): a wave near the screen's left or right edge bends many images just off
  // it, and the room's flat grey there drew a bright, wavy band down each edge of the water.
  let s0 = screen_at(rel + vec3f(r.x, -r.y, r.z) * *leg);
  if (s0.z < 0.5) {
    return vec4f(0.0, 0.0, 0.0, -2.0);
  }
  // Off the top or the bottom the edge's row is read the same way, handed back in rgb with an a of
  // -1 (-2: nothing drawn there either) for a caller with nothing better: a view tilted down at
  // the water sends the far pixels' rays out over the top, and a flat grey there drew bright
  // patches wherever a wave tipped one out among its neighbours that stayed in.
  let s = clamp(s0.xy, vec2f(0.0), vec2f(1.0));
  let there = vec2i(clamp(s * size, vec2f(0.0), size - 1.0));
  if (textureLoad(mirror_depth, there, 0) <= 0.0) {
    return vec4f(0.0, 0.0, 0.0, -2.0);
  }
  let c = textureSampleLevel(mirror, linear_clamp, s, 0.0);
  if (s0.y < 0.0 || s0.y > 1.0) {
    return vec4f(c.rgb, select(-2.0, -1.0, c.a > 0.0));
  }
  return c;
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) level: u32) -> VertexOut {
  let n = kGrid + 1u;
  let g = vec2f(f32(vid % n), f32(vid / n));
  let lv = body.levels[level];
  let s = lv.z;
  let at = lv.xy + g * s;
  let half = f32(kGrid) * 0.5 * s;
  let d = max(abs(at.x - frame.eye.x), abs(at.y - frame.eye.z)) / half;
  let last = level + 1u >= u32(body.grid.x);
  var m = clamp((d - body.grid.z) / (kMorphEnd - body.grid.z), 0.0, 1.0);
  if (last) {
    m = 0.0;
  }
  var xz = lv.xy + (g - fract(g * 0.5) * 2.0 * m) * s;
  let edge = g.x == 0.0 || g.y == 0.0 || g.x == f32(kGrid) || g.y == f32(kGrid);
  if (last && edge) {
    xz = frame.eye.xz + (xz - frame.eye.xz) * body.grid.w;
  }
  // The underside reaches past the top's box: a pool's bottom may be wider than its top.
  let reach = select(0.0, kUnderReach, kUnderside);
  xz = clamp(xz, body.box.xy - reach, body.box.zw + reach);
  var y = select(body.info.x, body.sun.z, kUnderside) + height_at(xz, frame.time.x, 4.0 * s);
  if (!kUnderside) {
    // The wakes' map's height where this body has one (a level whose texels keep no wave
    // shorter than the vertex's), else the rings summed.
    if (body.wakes.w > 0.5) {
      y += wake_read(xz, 4.0 * s).x;
    } else if (body.wake.x > 0.0) {
      y += wake_at(xz, frame.time.x, 4.0 * s).x;
    }
  }
  if (level > 0u) {
    let f = body.levels[level - 1u];
    let lo = f.xy + vec2f(0.25 * s);
    let hi = f.xy + vec2f(f32(kGrid) * f.z) - vec2f(0.25 * s);
    if (all(xz > lo) && all(xz < hi)) {
      y -= body.grid.y * s * select(1.0, -1.0, kBelow);
    }
  }
  var out: VertexOut;
  out.rel = vec3f(xz.x, y, xz.y) - frame.eye.xyz;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.xz = xz;
  out.level = level;
  return out;
}

