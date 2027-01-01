// A BODY OF WATER AS THE SHADERS READ IT (render/water.hpp's `WaterGpuBody` and its waves), shared
// by the surface (render/water.wgsl) and the view under water (render/underwater.wgsl). The
// including shader declares `body: WaterBody` (a uniform) and `waves: array<Wave>` (read-only
// storage) before including this.
//
// - THE GUSTS (`gust_at`): the short waves' strength in drifting patches (render/water.hpp § The
//   gusts).
//   The sheet (render/wgsl/water_sheet_read.wgsl) carries the waves themselves.

struct WaterBody {
  info: vec4f,       // level (world m), the waves' amplitude scale, components, detail components
  box: vec4f,        // x0, z0, x1, z1 (world m)
  grid: vec4f,       // levels, sink (spacings), morph start, the rim's reach (times)
  rough: vec4f,      // the tail's slope variance, the calm surface's, refraction's strength, 0
  c: vec4f,          // beam attenuation, rgb (1/m); 1: no window seen from under it
  kd: vec4f,         // the daylight's diffuse attenuation, rgb (1/m)
  deep: vec4f,       // deep water's colour, pi Rrs, rgb; 1: it mirrors nothing off the screen
  emission: vec4f,   // a body's own glow, rgb (white = a white face in daylight)
  wake: vec4f,       // rings, their life (s), the shortest wave kept (m), 0
  air: vec4f,        // the day's share on the water, the stir's slope, the gusts, their drift (m/s)
  sun: vec4f,        // the share of the surface the sun reaches (the caustics, the shafts), the
                     // water's pace (its waves' own frequencies are already scaled by it), the
                     // floor (world m: the underside's level), the mirror's share
  view: vec4f,       // the mirror (0 none, 1 over, 2 under, -1 no reflection), the view up's share,
                     // the wind's heading (sin, cos)
  foam: vec4f,       // the fold's threshold on the Jacobian, the whitecap cover, its drift (x, z)
  surf: vec4f,       // the laid band's Hs (m), the run-up over the level (m), the folds' wavelength (m),
                     // the Jacobian's spread
  sheet: vec4f,      // the sheet's window: its centre x, z (world m), its first layer, 1 its own,
                     // 2 its own and some of it under a roof (light_reaches)
  cells: vec4f,      // its texels: the fine scale's, the wide one's, the ripple tiles' two (m)
  chop: vec4f,       // the chop's slope variance a unit of ln k, its range of ln k (lo, hi); 1: past the
                     // window the light is the net of the sea alone
  wind: vec4f,       // the wind waves' the same; the net's light: 1 the sun's, < 0 a lamp's share
  key: vec4f,        // the key light's way down through the water (unit, y < 0), its softness
  room: vec4f,       // the plan (x0, z0, x1, z1) of every body its dapples are drawn for
  up_view_proj: mat4x4f,  // the view up: world relative to the surface over the eye -> its clip
  levels: array<vec4f, 12>,  // origin x, z, spacing, 0
  pool: vec4f,                   // the living light's grid (wgsl/pool_light.wgsl): points along x, along
                                 // z, 1 when there is one, its mean luma
  pool_light: array<vec4u, 64>,  // its points, rgb9e5
}

#include "render/wgsl/pool_light.wgsl"

// A wave: kx, kz, amplitude, angular frequency; phase, k, 0, 0. The simulation's laid band
// (info.z of them), then the detail band's (info.w), which only the foam's folds read.
struct Wave {
  dir: vec4f,
  more: vec4f,
}

// A lattice point's value, 0..1: an integer hash, the same on every GPU.
fn lattice(c: vec3i) -> f32 {
  var h = bitcast<vec3u>(c) * vec3u(1664525u, 22695477u, 1103515245u) + 1013904223u;
  h.x += h.y * h.z;
  h.y += h.z * h.x;
  h.z += h.x * h.y;
  h ^= h >> vec3u(16u);
  h.x += h.y * h.z;
  return f32(h.x >> 8u) * (1.0 / 16777216.0);
}

// Value noise in 3D with its gradient (x: the value 0..1; y, z, w: d/dx, d/dy, d/dz), smoothed by
// the quintic so the gradient is continuous.
fn value_noise(p: vec3f) -> vec4f {
  let i = vec3i(floor(p));
  let f = fract(p);
  let u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  let du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
  let a = lattice(i);
  let b = lattice(i + vec3i(1, 0, 0));
  let c = lattice(i + vec3i(0, 1, 0));
  let d = lattice(i + vec3i(1, 1, 0));
  let e = lattice(i + vec3i(0, 0, 1));
  let g = lattice(i + vec3i(1, 0, 1));
  let h = lattice(i + vec3i(0, 1, 1));
  let k = lattice(i + vec3i(1, 1, 1));
  let k1 = b - a;
  let k2 = c - a;
  let k3 = e - a;
  let k4 = a - b - c + d;
  let k5 = a - c - e + h;
  let k6 = a - b - e + g;
  let k7 = -a + b + c - d + e - g - h + k;
  let v = a + k1 * u.x + k2 * u.y + k3 * u.z + k4 * u.x * u.y + k5 * u.y * u.z +
          k6 * u.z * u.x + k7 * u.x * u.y * u.z;
  let grad = du * vec3f(k1 + k4 * u.y + k6 * u.z + k7 * u.y * u.z,
                        k2 + k5 * u.z + k4 * u.x + k7 * u.z * u.x,
                        k3 + k6 * u.x + k5 * u.y + k7 * u.x * u.y);
  return vec4f(v, grad);
}

// THE GUSTS at a point of the plan: the short waves' strength there now, about 1 on the mean,
// from near calm in a lull to nearly twice it under a puff; drifting downwind and changing as it
// goes, a puff some metres across in lulls a few times wider.
fn gust_at(xz: vec2f, t: f32) -> f32 {
  if (body.air.z <= 0.0) {
    return 1.0;
  }
  let toward = body.view.zw;
  let q = xz - toward * body.air.w * t;  // air.w is already at the water's pace
  let tp = t * body.sun.y;
  let n = 0.65 * value_noise(vec3f(q / 9.0, tp * 0.05)).x +
          0.35 * value_noise(vec3f(q / 3.5 + 17.0, tp * 0.12)).x;
  let g = 0.15 + 1.85 * smoothstep(0.3, 0.72, n);
  return mix(1.0, g, body.air.z);
}

// The sun's way down through a level surface (unit, y < 0): its direction bent by Snell's law.
fn sun_down() -> vec3f {
  let l = normalize(vec3f(frame.sun.x, max(frame.sun.y, 0.05), frame.sun.z));
  return refract(-l, vec3f(0.0, 1.0, 0.0), 1.0 / 1.333);
}

// The share of a level face's light under the open sky that is the sun's own (the rest the sky's):
// the share the caustics move about.
fn sun_share(world_y: f32, xz: vec2f) -> f32 {
  let sun = dot(sun_light(world_y, xz) * max(frame.sun.y, 0.0), kLuma);
  let sky = dot(sky_irradiance(vec3f(0.0, 1.0, 0.0)), kLuma);
  return sun / max(sun + sky, 1e-6);
}
