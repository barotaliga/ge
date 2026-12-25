// A SHEET'S PICTURES ("water.sheet"): what the pixels read of it, written once a frame off the
// slabs (render/water_sheet.wgsl): the fine scale's slopes with its walls and wakes and, beside
// them, the sea's alone (read past the window, where the torus comes round); the wide scale's
// height and slopes and its sea alone; the ripples' two tiles. render/water_sheet_mip.wgsl halves
// each down its chain, so a far pixel reads the mean slope it covers and the spread it cannot
// resolve goes to the glitter.
//
// ge:summary The water sheet's slope and height pictures and their mips
// ge:keywords water sheet slope height mip chain stir noise tile compute
// ge:skill render water
// ge:test tests/render_water_sheet_test.cpp
#include "render/wgsl/water_sheet_types.wgsl"

@group(0) @binding(0) var<uniform> step: SheetStep;
@group(0) @binding(1) var<storage, read> work: array<vec4f>;
@group(0) @binding(2) var out: texture_storage_2d_array<rgba16float, write>;
@group(0) @binding(3) var plan: texture_2d<f32>;  // render/water_plan.wgsl: the nearest wall
@group(0) @binding(4) var roofs: texture_2d<f32>;  // render/water_plan.hpp's `plan_roofs`

// How deep the water is open from the surface at `p`, and how deep it begins again under a roof, m.
fn roofs_at(p: vec2f) -> vec2f {
  let q = (p - step.plan.xy) / step.plan.z - 0.5;
  if (step.loss.w < 0.5 || any(q < vec2f(0.0)) || any(q >= vec2f(textureDimensions(roofs)) - 1.0)) {
    return vec2f(1e3);
  }
  let i = vec2i(floor(q));
  let f = q - floor(q);
  let near = mix(textureLoad(roofs, i, 0).xy, textureLoad(roofs, i + vec2i(1, 0), 0).xy, f.x);
  let far = mix(textureLoad(roofs, i + vec2i(0, 1), 0).xy,
                textureLoad(roofs, i + vec2i(1, 1), 0).xy, f.x);
  return mix(near, far, f.y);
}

// The slope (d/dx, d/dz) of the whole surface and of the sea alone, by fourth-order differences.
fn slopes(slab: u32, c: vec2u, dx: f32) -> vec4f {
  let base = slab * kSlab;
  let l1 = work[base + texel_of(c - vec2u(1u, 0u))];
  let r1 = work[base + texel_of(c + vec2u(1u, 0u))];
  let l2 = work[base + texel_of(c - vec2u(2u, 0u))];
  let r2 = work[base + texel_of(c + vec2u(2u, 0u))];
  let u1 = work[base + texel_of(c - vec2u(0u, 1u))];
  let d1 = work[base + texel_of(c + vec2u(0u, 1u))];
  let u2 = work[base + texel_of(c - vec2u(0u, 2u))];
  let d2 = work[base + texel_of(c + vec2u(0u, 2u))];
  let sx = (8.0 * (r1 - l1) - (r2 - l2)) / (12.0 * dx);
  let sz = (8.0 * (d1 - u1) - (d2 - u2)) / (12.0 * dx);
  return vec4f(sx.x + sx.z, sz.x + sz.z, sx.z, sz.z);
}

// A slope no steeper than water stands (a splash's rim), eased.
fn eased(s: vec2f) -> vec2f {
  return s / sqrt(1.0 + dot(s, s) / 0.36);
}

// THE STIR: a still surface's own slope, value noise in cells that go `cells` to the torus's side,
// wandering in time: its gradient in the plan.
fn cell(c: vec3i, cells: i32, salt: u32) -> f32 {
  let w = ((c.xy % cells) + cells) % cells;
  return sheet_hash(u32(w.x), u32(w.y) + 4096u * salt, bitcast<u32>(c.z)).x;
}
fn stir(uv: vec2f, cells: i32, clock: f32, salt: u32) -> vec2f {
  let p = vec3f(uv * f32(cells), clock);
  let i = vec3i(floor(p));
  let f = fract(p);
  let u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  let d = 30.0 * f.xy * f.xy * (f.xy * (f.xy - 2.0) + 1.0);
  let a = mix(cell(i, cells, salt), cell(i + vec3i(0, 0, 1), cells, salt), u.z);
  let b = mix(cell(i + vec3i(1, 0, 0), cells, salt), cell(i + vec3i(1, 0, 1), cells, salt), u.z);
  let c = mix(cell(i + vec3i(0, 1, 0), cells, salt), cell(i + vec3i(0, 1, 1), cells, salt), u.z);
  let e = mix(cell(i + vec3i(1, 1, 0), cells, salt), cell(i + vec3i(1, 1, 1), cells, salt), u.z);
  return d * vec2f(mix(b - a, e - c, u.y), mix(c - a, e - b, u.x));
}

// THE RAIN'S RINGS on the second ripple tile: every drop of 2 mm and more that lands sets off a
// ring that runs out at about the slowest a ripple runs (0.25 m/s) and dies in about a second, its
// crests lengthening as the longer waves run ahead (a smaller drop's is a few centimetres and gone
// in a blink). The drops are dealt to cells in ten offset layers, each cell at most one ring at a
// time, eight cells to the tile's side, so it repeats without a seam; past what they can hold
// (about 30 a m^2 a second) the near water is all rings and the rest is roughness
// (water_surface.wgsl's `rain_lost`).
const kRainLayers = 10;
const kRainCells = 8;     // to the tile's side
const kRainLife = 0.9;    // s: a ring's life
const kRainSpeed = 0.25;  // m/s: its front's, about the slowest ripple's
const kRainSlope = 0.4;   // a 2 mm drop's ring's steepest slope, new

fn rain_rings(uv: vec2f, side: f32) -> vec2f {
  let cell = side / f32(kRainCells);
  let s0 = kRainSlope * clamp(step.rain.y / 2.0, 0.4, 1.6);
  // The share of cells that hold a ring each life: the drops over what the layers can hold.
  let share = 1.0 - exp(-step.rain.x * cell * cell * kRainLife / f32(kRainLayers));
  var out = vec2f(0.0);
  for (var l = 0; l < kRainLayers; l++) {
    let shift = fract(vec2f(0.7548777, 0.5698403) * f32(l));
    let g = uv * f32(kRainCells) + shift;
    let base = vec2i(floor(g - 0.5));
    for (var j = 0; j < 4; j++) {
      let c = base + vec2i(j & 1, j >> 1);
      let w = vec2u((c + kRainCells) % kRainCells);
      let clock = step.rain.z / kRainLife + sheet_hash(w.x, w.y, u32(l)).x;
      let epoch = u32(floor(clock));
      let age = fract(clock);
      let h = sheet_hash(w.x + 64u * w.y, epoch, u32(l) + 17u);
      if (h.z >= share) {
        continue;
      }
      // Within the middle fifth of its cell, so the four nearest cells hold every ring in reach.
      let e = (g - vec2f(c) - 0.4 - 0.2 * h.xy) * cell;
      let r = length(e);
      let front = kRainSpeed * kRainLife * age;
      let lambda = 0.03 + 0.1 * age;  // 0.13 at its end
      let x = (r - front) / (0.6 * lambda);
      if (abs(x) > 2.0) {
        continue;
      }
      let a = s0 * (1.0 - age) * (1.0 - age) * (0.6 + 0.8 * h.w);
      out += e * (a * exp(-x * x) * sin(6.2831853 / lambda * (r - front)) / max(r, 1e-4));
    }
  }
  return out;
}

@compute @workgroup_size(8, 8)
fn cs_out(@builtin(global_invocation_id) id: vec3u) {
  let c = id.xy;
  var f = slopes(1u, c, step.window.z);
  var w = slopes(2u, c, step.window.w);
  if (step.ripple.z > 0.0) {
    let uv = (vec2f(c) + 0.5) / kNf;
    let amount = 1.6 * step.ripple.z;
    let far = stir(uv, 34, step.ripple.w * 0.21, 1u) * amount;
    let near = stir(uv, 33, step.ripple.w * 0.37, 2u) * (0.5 * amount);
    w += far.xyxy;
    f += near.xyxy;
  }
  f = vec4f(eased(f.xy), eased(f.zw));
  let here = work[2u * kSlab + texel_of(c)];
  textureStore(out, c, kLayerFine, f);
  let place = torus_place(c, step.window.w, step.window.xy);
  let inside = plan_at(plan, place).z;
  textureStore(out, c, kLayerWide, vec4f(here.x + here.z, eased(w.xy), clamp(inside, -5.0, 5.0)));
  var ripple = work[3u * kSlab + texel_of(c)];
  if (step.rain.x > 0.0) {
    ripple += vec4f(0.0, 0.0, rain_rings((vec2f(c) + 0.5) / kNf, step.ripple.y * kNf));
  }
  textureStore(out, c, kLayerRipple, ripple);
  textureStore(out, c, kLayerSea, vec4f(w.zw, roofs_at(place)));
}
