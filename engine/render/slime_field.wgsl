// ONE STEP OF THE ACID'S FIELD (render/slime.hpp): a thick, shallow liquid that stirs
// itself, is pushed about by what is in it, and carries what the acid makes of it.
//
// - THE FLOW: the shallow-water equations for a syrup. The velocity is carried along itself,
//   driven down the surface's slope, dragged by the bed and smoothed by the viscosity; the height
//   falls where the flow parts and rises where it meets. A slow field of eddies whose places drift
//   keeps the pool turning over by itself.
// - WHAT IS IN IT drags the stuff along at its own speed, pushes it aside where it lands and boils
//   it where it is eaten; each adds its reaction round its rim, its froth and its stain.
// - WHAT IT CARRIES drifts with the flow. The reaction dies in about a second and leaves froth,
//   the stain is eaten (and fizzes as it is), the froth thins; the pigment is sampled sharply, so
//   it is drawn out into threads and not blurred away, and slowly renewed.
//
// The field repeats each window's width, so past the window the same marbling goes on; only
// what a body did there fades out at the window's edge.
//
// ge:summary WGSL: one step of the acid's surface field: flow, height, reaction, froth, stain
// ge:keywords render slime acid simulation shallow-water semi-lagrangian advection viscosity eddies
// ge:keywords reaction froth stain pigment marbling torus window contacts cs_step
// ge:skill render water
// ge:test tests/render_slime_field_test.cpp
#include "render/wgsl/slime_types.wgsl"

@group(0) @binding(0) var<uniform> field: SlimeStep;
@group(0) @binding(1) var flow_in: texture_2d<f32>;
@group(0) @binding(2) var stuff_in: texture_2d<f32>;
@group(0) @binding(3) var wrap: sampler;
@group(0) @binding(4) var flow_out: texture_storage_2d<rgba16float, write>;
@group(0) @binding(5) var stuff_out: texture_storage_2d<rgba16float, write>;

fn hash(p: vec2i) -> f32 {
  var h = vec2u(bitcast<u32>(p.x), bitcast<u32>(p.y)) * vec2u(1664525u, 1013904223u) +
          vec2u(1013904223u, 1664525u);
  h.x += h.y * 1664525u;
  h.y += h.x * 1664525u;
  h = h ^ (h >> vec2u(16u));
  h.x += h.y * 1664525u;
  return f32(h.x ^ (h.x >> 16u)) * (1.0 / 4294967296.0);
}

// Value noise over the torus: `q` in lattice cells, `n` of them round it.
fn ring_noise(q: vec2f, n: i32) -> f32 {
  let i = vec2i(floor(q));
  let f = fract(q);
  let u = f * f * (3.0 - 2.0 * f);
  let a = ((i % n) + n) % n;
  let b = (a + 1) % n;
  return mix(mix(hash(a + n), hash(vec2i(b.x, a.y) + n), u.x),
             mix(hash(vec2i(a.x, b.y) + n), hash(b + n), u.x), u.y);
}

// The pigment a place is renewed toward: a marbling bent by itself. `uv` 0..1 round the torus.
fn pigment_at(uv: vec2f, t: f32) -> f32 {
  let w = vec2f(ring_noise(uv * 5.0 + 0.02 * t, 5), ring_noise(uv * 5.0 + vec2f(2.3, 1.7), 5)) - 0.5;
  let q = uv + 0.16 * w;
  let n = 0.5 * ring_noise(q * 9.0, 9) + 0.3 * ring_noise(q * 22.0 + 0.4, 22) +
          0.2 * ring_noise(q * 51.0 + 0.7, 51);
  return smoothstep(0.22, 0.78, n);
}

// The eddies' push at `uv`: turning waves a whole number of times round the torus, each drifting
// at its own pace. A push along its own crests alone, so it stirs and piles nothing up.
fn eddies(uv: vec2f, t: f32) -> vec2f {
  let waves = array<vec4f, 9>(
      vec4f(3.0, 1.0, 0.11, 0.3), vec4f(-2.0, 3.0, -0.13, 1.9), vec4f(1.0, -4.0, 0.09, 4.1),
      vec4f(5.0, 2.0, -0.17, 2.7), vec4f(-4.0, 5.0, 0.21, 5.3), vec4f(6.0, -3.0, 0.19, 0.9),
      vec4f(-7.0, -4.0, -0.23, 3.3), vec4f(8.0, 5.0, 0.27, 1.1), vec4f(3.0, -9.0, -0.25, 4.7));
  var f = vec2f(0.0);
  for (var i = 0; i < 9; i++) {
    let w = waves[i];
    let c = cos(6.2831853 * dot(w.xy, uv) + w.z * t + w.w);
    f += vec2f(-w.y, w.x) * (c / length(w.xy));
  }
  return f / 2.1;
}

// A sharp read (Catmull-Rom, its corners left out) of the stuff at `uv`.
fn stuff_sharp(uv: vec2f, side: f32) -> vec4f {
  let p = uv * side;
  let c = floor(p - 0.5) + 0.5;
  let f = p - c;
  let w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
  let w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
  let w2 = f * (0.5 + f * (2.0 - 1.5 * f));
  let w3 = f * f * (-0.5 + 0.5 * f);
  let w12 = w1 + w2;
  let p0 = (c - 1.0) / side;
  let p12 = (c + w2 / w12) / side;
  let p3 = (c + 2.0) / side;
  var s = textureSampleLevel(stuff_in, wrap, vec2f(p12.x, p0.y), 0.0) * (w12.x * w0.y);
  s += textureSampleLevel(stuff_in, wrap, vec2f(p0.x, p12.y), 0.0) * (w0.x * w12.y);
  let mid = textureSampleLevel(stuff_in, wrap, p12, 0.0);
  s += mid * (w12.x * w12.y);
  s += textureSampleLevel(stuff_in, wrap, vec2f(p3.x, p12.y), 0.0) * (w3.x * w12.y);
  s += textureSampleLevel(stuff_in, wrap, vec2f(p12.x, p3.y), 0.0) * (w12.x * w3.y);
  let sum = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
  return max(s / sum, vec4f(0.0));
}

// The marbling a pool that has been turning for a while shows: the pigment wound back along the
// eddies `kWound` steps, so it is drawn out in threads from its first frame.
const kWound = 26;
fn marbling_at(uv: vec2f, t: f32, stir: f32, size: f32) -> f32 {
  var q = uv;
  for (var i = 0; i < kWound; i++) {
    q -= eddies(q, t - 0.7 * f32(i)) * (0.7 * stir / size);
  }
  return pigment_at(q, t);
}

@compute @workgroup_size(8, 8)
fn cs_step(@builtin(global_invocation_id) id: vec3u) {
  let n = i32(field.window.w);
  let side = field.window.w;
  let cell = field.window.z;
  let i = vec2i(id.xy);
  let uv = (vec2f(i) + 0.5) / side;
  let dt = field.was.z;
  let t = field.was.w;
  // The place this cell stands for, now and a step before: another place, and what a body did
  // there is not this place's.
  let corner = vec2i(round(field.window.xy / cell));
  let before = vec2i(round(field.was.xy / cell));
  let here = corner + (((i - corner) % n) + n) % n;
  let there = before + (((i - before) % n) + n) % n;
  let p = (vec2f(here) + 0.5) * cell;
  let stay = select(0.0, 1.0, all(here == there));
  let push = eddies(uv, t);
  if (field.info.y > 0.5) {
    let marble = marbling_at(uv, t, 0.7 * field.flow.w / max(field.flow.y, 0.1), cell * side);
    textureStore(flow_out, i, vec4f(0.0, push * field.flow.w / max(field.flow.y, 0.1) * 0.7, marble));
    textureStore(stuff_out, i, vec4f(0.0, 0.0, marble, 0.0));
    return;
  }
  // The flow carried along itself.
  let c = textureLoad(flow_in, i, 0);
  let l = textureLoad(flow_in, (i + vec2i(n - 1, 0)) % n, 0);
  let r = textureLoad(flow_in, (i + vec2i(1, 0)) % n, 0);
  let d = textureLoad(flow_in, (i + vec2i(0, n - 1)) % n, 0);
  let u = textureLoad(flow_in, (i + vec2i(0, 1)) % n, 0);
  let back = uv - c.yz * dt / (cell * side);
  let a = textureSampleLevel(flow_in, wrap, back, 0.0);
  let lap = l + r + d + u - 4.0 * c;
  let grad = vec2f(r.x - l.x, u.x - d.x) / (2.0 * cell);
  let div = (r.y - l.y + u.z - d.z) / (2.0 * cell);
  let smooth_by = min(field.flow.z * dt / (cell * cell), 0.22);
  // The velocity's own equation; the depth is folded into the waves' speed (h in metres, the flow
  // scaled so a unit of slope pushes by the speed squared).
  var v = a.yz + dt * (push * field.flow.w - grad * field.flow.x * 4.0) + smooth_by * lap.yz;
  v /= 1.0 + dt * field.flow.y;
  var h = a.x - dt * div * 0.25 + 0.5 * smooth_by * lap.x;
  h *= exp(-dt * field.info.w);
  var s = stuff_sharp(back, side);
  // What a body did does not cross the window's edge.
  let rim = min(p - field.window.xy, field.window.xy + cell * side - p);
  let edge = smoothstep(0.0, 0.9, min(rim.x, rim.y)) * stay;
  h *= edge;
  s = vec4f(s.xy * edge, s.z, s.w * edge);

  let count = i32(field.info.x);
  for (var k = 0; k < count; k++) {
    let at = field.at[k];
    let o = p - at.xy;
    let far = length(o);
    if (far > 3.5 * at.z + 0.3) {
      continue;
    }
    // It runs out along the bright threads and hangs back in the dark ones, so what a body sets
    // off has fingers, never a circle.
    let dist = far * (1.45 - 0.75 * s.z) * (0.88 + 0.24 * ring_noise(uv * 64.0 + t * 0.7, 64));
    let mv = field.moved[k];
    let give = field.give[k];
    let q = dist / at.z;
    let core = exp(-q * q);
    let out = o / max(far, 1e-4);
    // The rim, where the liquid meets it: a torn ring, never even.
    let torn = 0.55 + 0.9 * hash(here / 2 + i32(t * 9.0));
    let w = (dist - at.z) / (0.3 * at.z + 0.05);
    let ring = exp(-w * w) * torn;
    h -= at.w * (1.0 - q * q) * core;
    v += out * (at.w * 2.2 * q * core);
    v += (mv.xy - v) * (1.0 - exp(-mv.z * dt)) * core;
    // It boils: gas pushing the stuff off it, in jerks.
    v += out * (mv.w * dt * ring * (2.0 * hash(here / 3 + i32(t * 14.0)) - 0.6) * 3.0);
    h += mv.w * dt * ring * (hash(here / 2 + i32(t * 21.0) + 91) - 0.5) * 0.35;
    let once = select(dt, 1.0, give.w > 0.5);
    s.x += give.x * once * max(ring, 0.6 * core);
    s.y += give.y * once * max(ring, 0.5 * core);
    s.w += give.z * once * core;
  }
  // The acid at work: the stain eaten away fizzes, the reaction leaves froth.
  s.x += s.w * 0.22 * dt;
  s.y += s.x * field.info.z * dt;
  s.x *= exp(-dt * field.fade.x);
  // The dark lanes swallow froth first, so a raft breaks up along the threads as it drifts off.
  s.y *= exp(-dt * field.fade.y * (3.2 - 2.4 * s.z));
  s.w *= exp(-dt * field.fade.z);
  // The marbling keeps its edges (light and dark part from each other as a paint's do) and takes a
  // little new pigment, so it never blurs to one green nor settles.
  s.z += dt * 0.9 * (s.z - 0.5) * s.z * (1.0 - s.z);
  // One cell in eight a step takes the eight steps' share: it is slow, and it is the dearest noise.
  if ((id.x + 3u * id.y + u32(t / dt + 0.5)) % 8u == 0u) {
    s.z = mix(s.z, pigment_at(uv, t), 1.0 - exp(-8.0 * dt * field.fade.w));
  }
  // The marbling with its edges gone, a cell and a half across, carried and spread with the flow:
  // the gas is shaped by it, since a sharp thread would stand as a line on any wall in the gas.
  let soft = mix(a.w + 0.2 * lap.w, s.z, 0.15);
  let limit = 3.0;
  textureStore(flow_out, i, vec4f(clamp(h, -0.6, 0.6), clamp(v, vec2f(-limit), vec2f(limit)), clamp(soft, 0.0, 1.0)));
  textureStore(stuff_out, i, vec4f(min(s.x, 3.0), min(s.y, 2.0), clamp(s.z, 0.0, 1.0), min(s.w, 1.5)));
}
