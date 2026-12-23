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
// THE SEA'S OWN LIGHT, FOR PAST THE WINDOW (`cs_throw_far`, `cs_gather_far`): the window is a torus,
// so past it the net comes round again, and a swimmer's ring with it: a sharp second ring on the
// bed ten metres off. So while anything runs on a water that goes past its window, the same net is
// thrown once more by the sea alone, on texels twice as wide, for every reader out there
// (wgsl/water_sheet_read.wgsl's `net_taps`).
// ONLY WHAT IS SEEN is thrown: nothing off the texels far behind a wall, no slice deeper than the
// water goes, none over it where no light runs on the room (`lens.w`): those read 1.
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
@group(0) @binding(4) var smooth_repeat: sampler;                                // the throw's
@group(0) @binding(5) var plan: texture_2d<f32>;  // render/water_plan.wgsl: the nearest wall

// A scale's whole slopes, `level` halvings down its mips, at a place `q` in texels of its first
// one: the cubic B-spline by four filtered taps, whose slopes run on without a crease (a crease
// would show as a line of light).
fn slope_at(layer: u32, q: vec2f, level: u32) -> vec4f {
  let side = f32(256u >> level);
  let p = q / f32(1u << level) - 0.5;
  let i = floor(p);
  let f = p - i;
  let g = 1.0 - f;
  let w0 = g * g * g / 6.0;
  let w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
  let w3 = f * f * f / 6.0;
  let a = w0 + w1;
  let b = 1.0 - a;
  let lo = (i - 0.5 + w1 / a) / side;
  let hi = (i + 1.5 + w3 / b) / side;
  let l = f32(level);
  let t = a.y * (a.x * textureSampleLevel(pictures, smooth_repeat, lo, layer, l) +
                 b.x * textureSampleLevel(pictures, smooth_repeat, vec2f(hi.x, lo.y), layer, l)) +
          b.y * (a.x * textureSampleLevel(pictures, smooth_repeat, vec2f(lo.x, hi.y), layer, l) +
                 b.x * textureSampleLevel(pictures, smooth_repeat, hi, layer, l));
  return select(t, vec4f(t.yz, 0.0, 0.0), layer == kLayerWide);
}

// How far past the water's walls a texel's light is still thrown, m (its light may land inside),
// and how far past them a slice is gathered.
const kThrowPast = 0.9;
const kGatherPast = 0.4;

const kFarSide = kN / 2u;  // the sea's own light's texels a side

// The world place of one of its texels: the middle of four of the fine scale's.
fn far_place(c: vec2u) -> vec2f {
  return torus_place(2u * c, step.window.z, step.window.xy) + 0.5 * step.window.z;
}

fn cell_of(c: vec2u, side: u32) -> u32 {
  return (c.y & (side - 1u)) * side + (c.x & (side - 1u));
}

// The wide scale's share at `p`: eased out at the window's rim, where the torus comes round to
// another place.
fn rim_at(p: vec2f) -> f32 {
  let e = abs(p - step.window.xy) / (0.5 * step.window.z * kNf);
  return 1.0 - smoothstep(0.8, 0.98, max(e.x, e.y));
}

// How far inside the walls a fine texel's place `p` is, m.
fn inside_at(p: vec2f) -> f32 {
  return plan_at(plan, p).z;
}

// Light landing at `q`, in texels of a slice `side` of them wide.
fn land(slice: u32, q: vec2f, side: u32) {
  let i = vec2i(floor(q));
  let f = q - floor(q);
  let x = u32(round(f.x * 16.0));
  let y = u32(round(f.y * 16.0));
  let base = slice * kSlab;
  let c = vec2u(i);
  atomicAdd(&landed[base + cell_of(c, side)], (16u - x) * (16u - y));
  atomicAdd(&landed[base + cell_of(c + vec2u(1u, 0u), side)], x * (16u - y));
  atomicAdd(&landed[base + cell_of(c + vec2u(0u, 1u), side)], (16u - x) * y);
  atomicAdd(&landed[base + cell_of(c + vec2u(1u, 1u), side)], x * y);
}

// A fine texel's light through the surface onto each slice; `alone`: through the sea by itself, no
// ring in it, onto the wide texels past the window's readers take.
fn throw_light(c: vec2u, alone: bool) {
  let p = torus_place(c, step.window.z, step.window.xy);
  if (inside_at(p) < -kThrowPast) {
    return;
  }
  let rim = rim_at(p);
  let q = vec2f(c) + 0.5;
  let wide = p / step.window.w;
  // The surface eased by steps: as it is, then without its waves under 30 cm, 60 cm, 1.2 m.
  var eased = array<vec4f, 4>(textureLoad(pictures, c, kLayerFine, 0), slope_at(kLayerFine, q, 1u),
                              slope_at(kLayerFine, q, 2u), slope_at(kLayerFine, q, 3u));
  let layer = select(kLayerWide, kLayerSea, alone);
  let long = rim * slope_at(layer, wide, 0u).xy;
  let longest = rim * slope_at(layer, wide, 1u).xy;
  for (var k = 0u; k < 4u; k++) {
    eased[k] = vec4f(select(eased[k].xy, eased[k].zw, alone) + select(long, longest, k == 3u),
                     eased[k].zw);
  }
  for (var i = 0u; i < kNetDepths + kNetHeights; i++) {
    let lens = step.lens[i];
    if (lens.w <= 0.0) {
      continue;
    }
    let k = min(u32(lens.y), 2u);
    let bent = mix(eased[k], eased[k + 1u], lens.y - f32(k));
    let to = vec2f(c) + bent.xy * lens.x + bent.zw * lens.z;
    if (alone) {
      land(i, 0.5 * to - 0.25, kFarSide);
    } else {
      land(i, to, kN);
    }
  }
}

@compute @workgroup_size(8, 8)
fn cs_throw(@builtin(global_invocation_id) id: vec3u) {
  throw_light(id.xy, false);
}

@compute @workgroup_size(8, 8)
fn cs_throw_far(@builtin(global_invocation_id) id: vec3u) {
  throw_light(id.xy, true);
}

// Every slice about to be thrown, emptied.
@compute @workgroup_size(8, 8)
fn cs_clear(@builtin(global_invocation_id) id: vec3u) {
  let at = texel_of(id.xy);
  for (var i = 0u; i < kNetDepths + kNetHeights; i++) {
    if (step.lens[i].w > 0.0) {
      atomicStore(&landed[i * kSlab + at], 0u);
    }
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
  let wet = inside_at(torus_place(c, step.window.z, step.window.xy)) > -kGatherPast;
  for (var i = 0u; i < 12u; i++) {
    v[i] = 1.0;
    if (!wet || step.lens[i].w <= 0.0) {
      continue;
    }
    let way = select(net_depth(f32(i)), 4.0 * net_height(f32(i) - 8.0), i >= kNetDepths);
    v[i] = gathered(i, c, clamp(0.4 + step.light.w * way / step.window.z, 0.5, 1.0));
  }
  textureStore(out, c, kLayerNet, vec4f(v[0], v[1], v[2], v[3]));
  textureStore(out, c, kLayerNet + 1u, vec4f(v[4], v[5], v[6], v[7]));
  textureStore(out, c, kLayerNet + 2u, vec4f(v[8], v[9], v[10], v[11]));
}

// The sea's own: four of the fine texels' lights fell on each of its texels, which is all the
// smoothing it needs to be as soft as the near net.
@compute @workgroup_size(8, 8)
fn cs_gather_far(@builtin(global_invocation_id) id: vec3u) {
  let c = id.xy;
  let wet = inside_at(far_place(c)) > -kGatherPast;
  var v: array<f32, 12>;
  for (var i = 0u; i < 12u; i++) {
    v[i] = 1.0;
    if (wet && step.lens[i].w > 0.0) {
      v[i] = f32(atomicLoad(&landed[i * kSlab + cell_of(c, kFarSide)])) / 1024.0;
    }
  }
  textureStore(out, c, kLayerFar, vec4f(v[0], v[1], v[2], v[3]));
  textureStore(out, c, kLayerFar + 1u, vec4f(v[4], v[5], v[6], v[7]));
  textureStore(out, c, kLayerFar + 2u, vec4f(v[8], v[9], v[10], v[11]));
}
