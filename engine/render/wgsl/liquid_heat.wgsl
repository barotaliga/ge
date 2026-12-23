// THE HOT AIR OVER A LAVA (render/liquid.hpp § The air over it): how much heat a ray crosses, the
// layer's and the plumes', and how the rising cells bend it. Read by the air's own draw
// (liquid.wgsl) and by the surface seen through it (lava.wgsl). After liquid_light.wgsl.

// The heat's weight along the ray: the layer (e-folding over kHeatScale) and the plumes' heat, a
// burning body's plume as hot as kStirHeat m of the layer at the melt (a body on fire is hotter
// than the lake's air: its plume keeps its bend where the layer's is gentle).
const kStirHeat = 8.0;
const kStirSmoke = 1.2;  // 1/m: a plume's gas at its axis, at full smoke
fn air_heat(dir: vec3f, t0: f32, t1: f32) -> f32 {
  var w = covered_layer(dir, t0, t1, kHeatScale);
  let n = u32(body.fume.w);
  for (var k = 0u; k < n; k++) {
    w += kStirHeat * body.stirs[k].w * air_plume(dir, t0, t1, k);
  }
  return w;
}

// THE HEAT SHIMMER: the hot air's rising cells at world point `w`, two components in -1..1: two
// octaves of a two-channel value noise (each lattice hash gives both components at once).
fn shimmer_cell(w: vec3f, t: f32) -> vec2f {
  let a = vec2f(w.x * 2.1 + w.z * 1.3, w.y * 2.6 - t * 3.0);
  let c = value_noise2(a) + 0.5 * value_noise2(a * 2.3 + 7.7);
  return c / 1.5 * 2.0 - 1.0;
}

// The bend (rad, across and up the view) of the ray over [t0, t1] through the hot layer: the hot
// air's weight times the cells' push at the ray's lowest stretch (where the most of it is), once.
fn bend(dir: vec3f, t0: f32, t1: f32, t: f32) -> vec2f {
  let low = mix(t0, t1, select(0.3, 0.7, dir.y < 0.0));
  let w = frame.eye.xyz + dir * low;
  return shimmer_cell(w, t) * air_heat(dir, t0, t1) * body.fx.y;
}

// `dir` turned by the bend `th` (rad) across and up the view.
fn bent(dir: vec3f, th: vec2f) -> vec3f {
  let side = cross(dir, vec3f(0.0, 1.0, 0.0));
  let right = select(vec3f(1.0, 0.0, 0.0), normalize(side), length(side) > 1e-4);
  let up = cross(right, dir);
  return normalize(dir + th.x * right + th.y * up);
}
