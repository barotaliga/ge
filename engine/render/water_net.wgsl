// THE NET OF LIGHT A SHEET THROWS ("water.net", render/water_sheet.hpp): the light that reaches the
// surface, thrown on a texel at a time the way the water really bends it, and gathered where it
// lands: through the surface onto eight depths under it (a bed, a wall, a swimmer, the lit water
// itself), and off the surface onto four heights over it (a ceiling, a wall). Where the crests
// focus it several texels' light lands in one, so the net has its bright folded threads, its
// knots and its dark cells; a splash throws a running ring, a wall doubles the net beside it.
//
// `cs_throw`: a sheet texel's light moves by the surface's slope there times the way it goes: a
// quarter of it into the water (1 - 1/1.333), twice it off the water. It lands between four
// texels of each slice, in 1/256ths, by atomic adds. EVERY SLICE IS IN FOCUS: a wave focuses at a
// depth its length and height set, and past it its light crosses over and evens out, so what
// draws the net deep down is the longer waves. Each slice takes the surface eased to the waves
// that focus about there (`SheetStep::lens`, render/water_sheet.cpp's `focus`), so its cells grow
// with the depth and its threads stay threads. Every slice is kept in the plan the light
// CROSSED THE SURFACE at, were the water still, so a slanting light's slices lie over each other
// and a place between two depths mixes the same threads. `cs_gather`: a slice's texels eased
// over their neighbours (the light's own width), four slices to a layer. Still water: 1 everywhere.
//
// ge:summary Caustics thrown a texel at a time: eight depths under the water, four heights over it
// ge:keywords water net caustics photon splat atomic refracted reflected ceiling dapple shafts slices
// ge:skill render water
// ge:test tests/render_water_sheet_test.cpp
#include "render/wgsl/water_sheet_types.wgsl"
#include "render/wgsl/water_net_slices.wgsl"

@group(0) @binding(0) var<uniform> step: SheetStep;
@group(0) @binding(1) var pictures: texture_2d_array<f32>;  // the throw's: this sheet's own, its mips
@group(0) @binding(2) var<storage, read_write> landed: array<atomic<u32>>;
@group(0) @binding(3) var out: texture_storage_2d_array<rgba16float, write>;  // the gather's

// A scale's whole slopes, `level` halvings down its mips, at a place `q` in texels of its first
// one: the cubic B-spline, whose slopes run on without a crease (a crease would show as a line of
// light).
fn slope_at(layer: u32, q: vec2f, level: u32) -> vec4f {
  let p = q / f32(1u << level) - 0.5;
  let i = vec2i(floor(p));
  let f = p - floor(p);
  let g = 1.0 - f;
  let w = array<vec2f, 4>(g * g * g / 6.0, (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0,
                          (4.0 - 6.0 * g * g + 3.0 * g * g * g) / 6.0, f * f * f / 6.0);
  let m = vec2i((256 >> level) - 1);
  var sum = vec4f(0.0);
  for (var y = 0; y < 4; y++) {
    var row = vec4f(0.0);
    for (var x = 0; x < 4; x++) {
      let t = textureLoad(pictures, (i + vec2i(x, y) - 1) & m, layer, level);
      row += w[x].x * select(t, vec4f(t.yz, 0.0, 0.0), layer == kLayerWide);
    }
    sum += w[y].y * row;
  }
  return sum;
}

fn land(slice: u32, q: vec2f) {
  let i = vec2i(floor(q));
  let f = q - floor(q);
  let x = u32(round(f.x * 16.0));
  let y = u32(round(f.y * 16.0));
  let base = slice * kSlab;
  let c = vec2u(i);
  atomicAdd(&landed[base + texel_of(c)], (16u - x) * (16u - y));
  atomicAdd(&landed[base + texel_of(c + vec2u(1u, 0u))], x * (16u - y));
  atomicAdd(&landed[base + texel_of(c + vec2u(0u, 1u))], (16u - x) * y);
  atomicAdd(&landed[base + texel_of(c + vec2u(1u, 1u))], x * y);
}

@compute @workgroup_size(8, 8)
fn cs_throw(@builtin(global_invocation_id) id: vec3u) {
  let c = id.xy;
  let p = torus_place(c, step.window.z, step.window.xy);
  // The wide scale eased out at the window's rim, where the torus comes round to another place.
  let e = abs(p - step.window.xy) / (0.5 * step.window.z * kNf);
  let rim = 1.0 - smoothstep(0.8, 0.98, max(e.x, e.y));
  let q = vec2f(c) + 0.5;
  let wide = p / step.window.w;
  let long = rim * slope_at(kLayerWide, wide, 0u);
  // The surface eased by steps: as it is, then without its waves under 30 cm, 60 cm, 1.2 m.
  let eased = array<vec4f, 4>(textureLoad(pictures, c, kLayerFine, 0) + long,
                              slope_at(kLayerFine, q, 1u) + long, slope_at(kLayerFine, q, 2u) + long,
                              slope_at(kLayerFine, q, 3u) + rim * slope_at(kLayerWide, wide, 1u));
  for (var i = 0u; i < kNetDepths + kNetHeights; i++) {
    let lens = step.lens[i];
    let k = min(u32(lens.y), 2u);
    let bent = mix(eased[k], eased[k + 1u], lens.y - f32(k));
    land(i, vec2f(c) + bent.xy * lens.x + bent.zw * lens.z);
  }
}

fn gathered(slice: u32, c: vec2u, side: f32) -> f32 {
  let base = slice * kSlab;
  var sum = 0.0;
  for (var y = 0u; y < 3u; y++) {
    for (var x = 0u; x < 3u; x++) {
      let w = select(side, 1.0, x == 1u) * select(side, 1.0, y == 1u);
      sum += w * f32(atomicLoad(&landed[base + texel_of(c + vec2u(x, y) - 1u)]));
    }
  }
  let all = 1.0 + 2.0 * side;
  return sum / (256.0 * all * all);
}

@compute @workgroup_size(8, 8)
fn cs_gather(@builtin(global_invocation_id) id: vec3u) {
  let c = id.xy;
  var v: array<f32, 12>;
  for (var i = 0u; i < 12u; i++) {
    let way = select(net_depth(f32(i)), 4.0 * net_height(f32(i) - 8.0), i >= kNetDepths);
    v[i] = gathered(i, c, clamp(0.4 + step.light.w * way / step.window.z, 0.5, 1.0));
  }
  textureStore(out, c, kLayerNet, vec4f(v[0], v[1], v[2], v[3]));
  textureStore(out, c, kLayerNet + 1u, vec4f(v[4], v[5], v[6], v[7]));
  textureStore(out, c, kLayerNet + 2u, vec4f(v[8], v[9], v[10], v[11]));
}
