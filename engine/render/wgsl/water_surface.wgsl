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
// pixel sums their slopes, faded out as their wavelength falls under four pixels, and reads every
// shorter wave (the detail band, the chop, the ripples, the wakes, the walls' reflections, the
// rain's rings) off the LIVING SHEET, one filtered tap a scale (`sheet_slope`,
// render/wgsl/water_sheet_read.wgsl). The slope variance a pixel cannot resolve becomes the sun's
// glitter's roughness, so far water glints as a broad path and never shimmers.
//
// THE GUSTS: render/wgsl/water_body.wgsl. THE MIRROR (`mirror_along`):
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
// The body's underside drawn from the air under it ("water.underside",
// render/water_underside.wgsl): the same surface at the body's floor (`sun.z`) instead of its
// level, without the wakes' rings (they run on the top).
override kUnderside: bool = false;
// Built for a body with nothing white on it (render/water.cpp's `quiet`, a pool's most frames): the
// foam's code is left out, which a pixel otherwise pays for in registers without running it.
override kQuiet: bool = false;
const kUnderReach = 6.0;  // m: how far past the top's box the underside is laid (kWaterUnderReach)




@group(1) @binding(0) var<uniform> body: WaterBody;
@group(1) @binding(1) var<storage, read> waves: array<Wave>;  // the simulation's, then the detail
@group(1) @binding(2) var scene_colour: texture_2d<f32>;
@group(1) @binding(3) var scene_depth: texture_2d<f32>;      // R32F: the opaque depth
@group(1) @binding(4) var shore: texture_2d<f32>;  // R8: where on its box it may be drawn
@group(1) @binding(5) var mirror: texture_2d<f32>;  // the planar mirror (a 0: sky), or a blank
@group(1) @binding(6) var mirror_depth: texture_depth_2d;
@group(1) @binding(7) var up_view: texture_2d<f32>;  // the view straight up (a 0: sky), or a blank
// The room round the eye (render/room_probe.hpp), or a 1-texel blank cube: where the reflected
// ray's image falls off the planar mirror's picture.
@group(1) @binding(8) var room_probe: texture_cube<f32>;
// The view up's depth (reversed: near / height over the level; 0 where it shows the sky).
@group(1) @binding(9) var up_depth: texture_depth_2d;
// The living sheets' pictures (render/water_sheet.hpp), each one's layers after the last's.
@group(1) @binding(10) var sheets: texture_2d_array<f32>;
@group(1) @binding(11) var sheet_sampler: sampler;

#include "render/wgsl/water_light.wgsl"
#include "render/wgsl/water_body.wgsl"
#include "render/wgsl/water_sheet_read.wgsl"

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

// The slope variance of the rain's rings (render/water_sheet_out.wgsl's `rain_rings`) a pixel
// `foot` m across cannot resolve: their expected one, so far water dulls evenly.
fn rain_lost(foot: f32) -> f32 {
  let drops = frame.mist.z * body.rough.w;
  if (drops <= 0.0) {
    return 0.0;
  }
  let s0 = 0.4 * clamp(frame.mist.w / 2.0, 0.4, 1.6);
  let hold = 30.0;  // drops a m^2 a second the rings can hold
  let share = 1.0 - exp(-drops / hold);
  let unresolved = smoothstep(0.02, 0.05, foot);
  return min(0.05, 0.0105 * s0 * s0 * (10.0 * share * unresolved + max(drops / hold - share, 0.0)));
}

// The detail band's waves the foam folds on, summed as `fold_at` (render/water.wgsl) sums them, so
// a crest breaks white where it is drawn; the sheet carries the shorter ones.
const kFoldShortest = 1.5;

// THE SURFACE'S SLOPE at a pixel's point, its sides `px`, `py` m on the water: x, y the slope
// (d/dx, d/dz), z the slope variance the pixel cannot resolve.
fn surface_slope(xz: vec2f, t: f32, px: vec2f, py: vec2f) -> vec3f {
  let foot = max(length(px), length(py));
  let gust = gust_at(xz, t);
  var out = sheet_slope(xz, px, py, gust);
  out.z += body.rough.x * gust * gust + body.rough.y + rain_lost(foot);
  let laid = u32(body.info.z);
  let total = laid + select(u32(body.info.w), 0u, kQuiet || body.foam.y <= 0.0);
  for (var i = 0u; i < total; i++) {
    let w = waves[i];
    let k = w.more.y;
    let length_ = 6.2831853 / k;
    var a = w.dir.z * body.info.y;
    if (i >= laid) {
      a *= gust * smoothstep(kFoldShortest, 2.0 * kFoldShortest, length_);
    }
    let keep = smoothstep(2.0 * foot, 4.0 * foot, length_);
    out.z += (1.0 - keep) * 0.5 * (k * a) * (k * a);
    if (keep * a <= 0.0) {
      continue;
    }
    let phi = dot(w.dir.xy, xz) - w.dir.w * t + w.more.x;
    let s = keep * (a * cos(phi) + k * a * a * sin(2.0 * phi));
    out.x += s * w.dir.x;
    out.y += s * w.dir.y;
  }
  return out;
}

// THE SURFACE WITH NO WINDOW IN IT (render/water.hpp's WaterQuality::window off): the light of a
// sheet nobody can see through, at `xz` along the eye's ray `d` (up). The average of the room and
// the open sky in the water's own hue, never what stands there: brightest straight up and on the
// waves that lean toward the eye, by one smooth curve. The waves are the surface's own with what
// is shorter than kShutSmooth left out, shown kShutWaves times steeper: a hall's pool lies nearly
// still, and its finest ripples shaded would read as a net painted on it.
const kShutLight = vec2f(0.04, 0.38);  // the share that comes through at a glance, and straight up
const kShutHue = 0.75;                 // how far it takes the water's own hue
const kShutContrast = 0.7;             // the power of a spot's light over the body's mean, over 1
const kShutLean = vec3f(0.35, 0.0, 0.25);  // off the eye's ray, so waves straight overhead show too
const kShutWaves = 8.0;
const kShutSmooth = 0.03;              // m
fn shut_light(xz: vec2f, d: vec3f, px: vec2f, py: vec2f, room: vec3f) -> vec3f {
  // Where the body holds a grid of the room's light, each spot takes what falls on it from over
  // the water, its contrast opened up: bright under a window or a lamp, dim under a bridge.
  var fall = 1.0;
  if (body.pool.z > 0.5) {
    let share = dot(room, vec3f(0.2126, 0.7152, 0.0722)) /
                max(body.pool.w * white_luminance(), 1e-6);
    fall = clamp(pow(share, kShutContrast), 0.2, 3.0);
  }
  let over = fall * mix(room * kRoomAlbedo, sky_irradiance(vec3f(0.0, 1.0, 0.0)) / PI, body.rough.w);
  let wide = max(kShutSmooth / max(max(length(px), length(py)), 1e-6), 1.0);
  let sl = surface_slope(xz, frame.time.x, px * wide, py * wide).xy * kShutWaves;
  let c = max(dot(normalize(d + kShutLean), normalize(vec3f(-sl.x, 1.0, -sl.y))), 0.0);
  let deep = body.deep.rgb;
  let hue = mix(vec3f(1.0), deep / max(max(deep.r, max(deep.g, deep.b)), 1e-5), kShutHue);
  return over * hue * mix(kShutLight.x, kShutLight.y, c * c);
}
// How thick the water on the mirrored way is against the true one: a mirror lost in its own fog is
// one flat colour.
const kShutFog = 0.6;

// Where a camera-relative point lands on the screen (uv), and whether it is in front (z: 1).
fn screen_at(p: vec3f) -> vec3f {
  let c = frame.view_proj * vec4f(p, 1.0);
  if (c.w <= 1e-4) {
    return vec3f(0.0);
  }
  return vec3f(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5, 1.0);
}

// A GAME'S PICTURE IN A LIVING FOG: the mirror and the view up are drawn through the one colour of
// the flat fog (they have no volume of the living one's light), which in a dark hall shone out of
// the pool in a violet no wall round it had. The law that laid it is known, so what it laid over a
// thing `far` m from the picture's eye is taken out and the living fog's own light laid in its
// place, read on this pixel's ray at `near` m, the surface's distance.
fn relit_fog(c: vec4f, far: f32, uv: vec2f, near: f32) -> vec4f {
  if (frame.fog.w <= 0.0 || frame.flat_fog[0].w <= 0.0) {
    return c;
  }
  let laid = flat_fog_share(far, 1.0) * c.a;
  let clear = max(c.rgb - frame.flat_fog[0].rgb * white_luminance() * laid, vec3f(0.0));
  return vec4f(clear + flat_fog_seen(uv, near).rgb * laid, c.a);
}

// How far from its eye the mirror's picture was drawn at `uv`, by its depth `z` there (over 0).
fn mirror_far(uv: vec2f, z: f32) -> f32 {
  let p = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
  return length(p.xyz / p.w);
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
    far = mirror_far(uv, z);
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
  let drawn = textureLoad(mirror_depth, there, 0);
  if (drawn <= 0.0) {
    return vec4f(0.0, 0.0, 0.0, -2.0);
  }
  let c = relit_fog(textureSampleLevel(mirror, linear_clamp, s, 0.0), mirror_far(s, drawn), uv,
                    dist);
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
    y += sheet_height(xz, s);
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

