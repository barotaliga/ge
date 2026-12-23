// A SHEET OF WATER STEPPED (render/water_sheet.hpp, "water.sheet"): a level's surface as one living
// field round the eye, two scales of it (the FINE window, 10 m of 4 cm texels, and the WIDE one,
// 46 m of 18 cm texels, up to 184 m on open water), each a torus that never scrolls. What is kept
// a texel is the height and the velocity potential of the DISTURBANCE: everything the sea that
// would run there with no walls and nobody in it does not already say. The sea itself is a sum of a
// whole spectrum (65,000 waves) known at any moment.
//
// ONE STEP is exact in time, whatever its length:
//  - `cs_walls`, a row a workgroup: past a wall every texel takes the water's own mirror image
//    across the wall, so the surface leaves the wall level: a wave meets its own reflection there
//    and turns back, round a pillar it bends, in a corner it stands. Then the row into waves (a
//    radix-4 transform, both scales in one vec4).
//  - `cs_waves`, two opposite columns a workgroup, so a wave and the one against it are both at
//    hand: the columns into waves; each wave turned by its own frequency over the step (gravity,
//    surface tension and the depth: w^2 = (g k + T k^3) tanh(k h)), damped, the rings set off since
//    the last step added at their own ages, and the sea laid at the step's end; and the columns
//    back, three slabs: each scale's disturbance with its sea, and the ripples. The waves
//    themselves never leave the workgroup.
//  - `cs_rows` back, a row of a slab a workgroup.
// So long waves outrun short ones, rings cross, turn back off the walls and die away as a pool's
// do, at a cost no swimmer or splash changes.
//
// THE SLABS of `work` (kN x kN vec4f each): 0 the transform's own; 1 the fine scale (the
// disturbance's height and potential, the sea's); 2 the wide one; 3 the ripples' slopes (two
// tiles); 4 the sea's waves at rest (fine, wide), 5 the ripples' (`cs_sea`, once a sea).
//
// ge:summary The water sheet's step: mirror walls, FFT, exact wave rotation, rings, rain, the sea
// ge:keywords water sheet simulation fft stockham spectral dispersion walls reflection potential
// ge:keywords torus rain rings crater lean sea spectrum compute cs_walls cs_waves cs_rows cs_sea
// ge:skill render water
// ge:test tests/render_water_sheet_test.cpp
#include "render/wgsl/water_sheet_types.wgsl"

@group(0) @binding(0) var<uniform> step: SheetStep;
@group(0) @binding(1) var<storage, read_write> work: array<vec4f>;
@group(0) @binding(2) var plan: texture_2d<f32>;  // render/water_plan.wgsl: the nearest wall

const kPi = 3.14159265;

// --- the walls ----------------------------------------------------------------------------------

// The whole surface (disturbance and sea) of a scale at a world place, bilinear.
fn whole_at(slab: u32, p: vec2f, dx: f32) -> vec2f {
  let q = p / dx - 0.5;
  let i = vec2i(floor(q));
  let f = q - floor(q);
  let c = vec2u(i);
  let a = work[slab * kSlab + texel_of(c)];
  let b = work[slab * kSlab + texel_of(c + vec2u(1u, 0u))];
  let d = work[slab * kSlab + texel_of(c + vec2u(0u, 1u))];
  let e = work[slab * kSlab + texel_of(c + vec2u(1u, 1u))];
  return mix(mix(a.xy + a.zw, b.xy + b.zw, f.x), mix(d.xy + d.zw, e.xy + e.zw, f.x), f.y);
}

// A scale's disturbance at a texel with its walls filled and the window's rim calmed.
fn walled(slab: u32, c: vec2u, dx: f32) -> vec2f {
  let here = work[slab * kSlab + texel_of(c)];
  let p = torus_place(c, dx, step.window.xy);
  // A place the window has just come to starts with the sea alone.
  if (any(abs(p - torus_place(c, dx, step.was.xy)) > vec2f(dx))) {
    return vec2f(0.0);
  }
  var d = here.xy;
  let w = plan_at(plan, p);
  if (w.z < 0.0) {
    // How deep behind a wall the image is laid: some twenty texels, then level water.
    let reach = 20.0 * dx;
    let near = (1.0 - smoothstep(0.6 * reach, reach, -w.z)) * w.w;
    d = step.loss.z * (near * whole_at(slab, p + 2.0 * w.xy, dx) - here.zw);
  }
  let e = abs(p - step.window.xy) / (0.5 * dx * kNf);
  let rim = smoothstep(0.84, 1.0, max(e.x, e.y));
  return d * exp(-12.0 * rim * step.clock.y);
}

// --- the transform ------------------------------------------------------------------------------

const kInto = -1.0;  // the way a transform's angles turn: into waves, and back
const kBack = 1.0;

var<workgroup> line: array<vec4f, 256>;

fn times(a: vec4f, w: vec2f) -> vec4f {
  return vec4f(a.x * w.x - a.y * w.y, a.x * w.y + a.y * w.x, a.z * w.x - a.w * w.y,
               a.z * w.y + a.w * w.x);
}

// One line transformed, 256 = 4^4: four rounds of radix-4 butterflies (Stockham's order, so no bit
// reversal) by 64 invocations. Invocation `j` holds the line's values j, j + 64, j + 128 and
// j + 192 in `v`, before and after.
fn transform(j: u32, turn: f32, own: ptr<function, array<vec4f, 4>>) {
  var v = *own;
  var span = 1u;
  for (var stage = 0u; stage < 4u; stage++) {
    if (stage > 0u) {
      for (var m = 0u; m < 4u; m++) {
        v[m] = line[j + m * 64u];
      }
      workgroupBarrier();
    }
    let k = j % span;
    let angle = turn * 2.0 * kPi * f32(k) / f32(span * 4u);
    if (stage > 0u) {  // the first round's angles are all none
      let w1 = vec2f(cos(angle), sin(angle));
      let w2 = mul(w1, w1);
      v[1] = times(v[1], w1);
      v[2] = times(v[2], w2);
      v[3] = times(v[3], mul(w2, w1));
    }
    let a = v[0] + v[2];
    let b = v[0] - v[2];
    let c = v[1] + v[3];
    let d = times(v[1] - v[3], vec2f(0.0, turn));
    if (stage == 3u) {
      *own = array<vec4f, 4>(a + c, b + d, a - c, b - d);
    } else {
      let to = (j / span) * span * 4u + k;
      line[to] = a + c;
      line[to + span] = b + d;
      line[to + 2u * span] = a - c;
      line[to + 3u * span] = b - d;
      workgroupBarrier();
    }
    span *= 4u;
  }
}

@compute @workgroup_size(64)
fn cs_walls(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_index) j: u32) {
  let row = group.x;
  var v: array<vec4f, 4>;
  for (var m = 0u; m < 4u; m++) {
    let c = vec2u(j + m * 64u, row);
    v[m] = vec4f(walled(1u, c, step.window.z), walled(2u, c, step.window.w));
  }
  transform(j, kInto, &v);
  for (var m = 0u; m < 4u; m++) {
    work[row * kN + j + m * 64u] = v[m];
  }
}

@compute @workgroup_size(64)
fn cs_rows(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_index) j: u32) {
  let first = (group.y + 1u) * kSlab + group.x * kN + j;
  var v: array<vec4f, 4>;
  for (var m = 0u; m < 4u; m++) {
    v[m] = work[first + m * 64u];
  }
  transform(j, kBack, &v);
  for (var m = 0u; m < 4u; m++) {
    work[first + m * 64u] = v[m];
  }
}

// --- the waves ----------------------------------------------------------------------------------

// A bin's wave vector on a torus of texels `dx` m across.
fn wave_of(c: vec2u, dx: f32) -> vec2f {
  let i = vec2f(c) - select(vec2f(0.0), vec2f(kNf), c >= vec2u(128u));
  return i * (2.0 * kPi / (kNf * dx));
}

// How the lengths are dealt between the scales: 0 all wide, 1 all fine, crossing where
// the wide scale's texels hold three to four to a wave (55 to 75 cm in a pool).
fn fine_share(lambda: f32) -> f32 {
  return 1.0 - smoothstep(3.05 * step.window.w, 4.15 * step.window.w, lambda);
}
// What a scale can hold: nothing under about three texels.
fn held(lambda: f32, dx: f32) -> f32 {
  return smoothstep(2.6 * dx, 3.6 * dx, lambda);
}

struct Wave {
  stiff: f32,  // the restoring term, g + T k^2
  lift: f32,   // k tanh(k h)
  w: f32,      // the angular frequency at the water's pace
}
fn wave(k: f32) -> Wave {
  var o: Wave;
  o.stiff = kGravity + kTension * k * k;
  o.lift = k * tanh(min(k * step.clock.w, 20.0));
  o.w = sqrt(o.stiff * o.lift) * step.clock.z;
  return o;
}
// The sea's frequencies: whole turns in kSeaRound s, so its clock goes round without a jump.
fn round_w(w: f32) -> f32 {
  let one = 2.0 * kPi / kSeaRound;
  return round(w / one) * one;
}

fn mul(a: vec2f, b: vec2f) -> vec2f {
  return vec2f(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}
fn conj(a: vec2f) -> vec2f {
  return vec2f(a.x, -a.y);
}

// The sea at a bin now: its height and its potential, off its wave at rest and the opposite's.
fn sea_at(rest: vec2f, other: vec2f, v: Wave) -> vec4f {
  let w = round_w(v.w);
  let phase = w * step.clock.x;
  let e = vec2f(cos(phase), -sin(phase));
  let a = mul(rest, e);
  let b = conj(mul(other, e));
  let h = (a + b) * 0.70710678;
  // d height / dt = pace * lift * potential.
  let rate = vec2f(a.y - b.y, b.x - a.x) * (w * 0.70710678);
  return vec4f(h, rate / max(v.lift * step.clock.z, 1e-6));
}

// The rings set off since the last step, at their own ages, on a scale's bin: height, potential.
fn rings_at(k2: vec2f, k: f32, lambda: f32, dx: f32, v: Wave, share: f32) -> vec4f {
  var out = vec4f(0.0);
  let n = u32(step.info.x);
  for (var i = 0u; i < n; i++) {
    let r = step.rings[i];
    let ks = k * r.more.x;
    // The source's spectrum (water/wake.hpp): a soft one's or a sharp-edged one's.
    let soft = select(exp(-0.25 * ks * ks), pow(1.0 + 0.5 * ks * ks, -0.75), r.lean.w > 0.5);
    let s = r.at.w * soft * smoothstep(r.more.y, 2.0 * r.more.y + 1e-4, lambda);
    let c = cos(v.w * r.at.z);
    let q = sin(v.w * r.at.z);
    let swing = v.w / max(v.lift * step.clock.z, 1e-6);  // a potential's worth of height
    var h = vec2f(s * c, 0.0);
    var p = vec2f(-s * q * swing, 0.0);
    // The water pushed forward: the waves running along the lean are higher, those against lower.
    let lean = dot(r.lean.xy, k2) / max(k, 1e-6);
    h += vec2f(0.0, -s * lean * q);
    p += vec2f(0.0, -s * lean * c * swing);
    if (r.more.z > 0.0) {
      // A body's crater: driven down at once, opened as deep as it goes and thrown back up as its
      // jet by the water's own weight.
      let kr2 = 0.25 * k * k * r.more.z * r.more.z;
      let f = r.more.w * kPi * r.more.z * r.more.z * kr2 * exp(-kr2);
      h.x -= f * q;
      p.x -= f * c * swing;
    }
    // From the middle of the crater drawn out along the lean.
    var at = r.at.xy;
    let push = length(r.lean.xy);
    if (push > 0.0) {
      at += 0.5 * r.lean.z * r.lean.xy / push;
    }
    let side = dx * kNf;
    at -= side * floor(at / side);
    let phase = dot(k2, at - 0.5 * dx);
    let e = vec2f(cos(phase), -sin(phase));
    let lose = exp(-(step.loss.x + 2.0 * step.loss.y * k * k) * r.at.z);
    out += vec4f(mul(h, e), mul(p, e)) * lose;
  }
  return out * (share / (dx * dx));
}

// One scale's bin a step on: xy the disturbance (height + i potential), zw the sea's.
fn turned(z: vec2f, other: vec2f, rest: vec2f, rest_other: vec2f, c: vec2u, dx: f32,
          fine: bool) -> vec4f {
  let k2 = wave_of(c, dx);
  let k = length(k2);
  if (k <= 0.0) {
    return vec4f(0.0);  // no wave: the level itself
  }
  let lambda = 2.0 * kPi / k;
  let v = wave(k);
  // The two real fields packed in the one complex transform taken apart.
  let o = conj(other);
  let h = 0.5 * (z + o);
  let d = 0.5 * (z - o);
  let p = vec2f(d.y, -d.x);
  let cs = cos(v.w * step.clock.y);
  let sn = sin(v.w * step.clock.y);
  let lift = v.lift * step.clock.z / max(v.w, 1e-6);
  let fall = v.stiff * step.clock.z / max(v.w, 1e-6);
  // Too short for the texels (a wall's edge makes them): gone in a blink.
  let blunt = 30.0 * (1.0 - held(lambda, dx));
  let lose = exp(-(step.loss.x + 2.0 * step.loss.y * k * k + blunt) * step.clock.y);
  let share = held(lambda, dx) * select(1.0 - fine_share(lambda), fine_share(lambda), fine);
  let set_off = rings_at(k2, k, lambda, dx, v, share);
  let h1 = (h * cs + p * (lift * sn)) * lose + set_off.xy;
  let p1 = (p * cs - h * (fall * sn)) * lose + set_off.zw;
  let sea = sea_at(rest, rest_other, v);
  return vec4f(h1.x - p1.y, h1.y + p1.x, sea.x - sea.w, sea.y + sea.z) / (kNf * kNf);
}

// A ripple tile's slope transform (d/dx + i d/dz) at a bin.
fn ripple_slope(rest: vec2f, other: vec2f, c: vec2u, dx: f32) -> vec2f {
  let k2 = wave_of(c, dx);
  let k = length(k2);
  if (k <= 0.0) {
    return vec2f(0.0);
  }
  let h = sea_at(rest, other, wave(k)).xy;
  return mul(vec2f(-k2.y, k2.x), h) / (kNf * kNf);
}

// The waves of a column and of the one against it.
var<workgroup> waves: array<array<vec4f, 256>, 2>;

// What a slab (1 fine, 2 wide, 3 the ripples) holds of the wave `c` at the step's end, `z` its
// waves before and `o` the opposite one's.
fn wave_after(slab: u32, c: vec2u, z: vec4f, o: vec4f) -> vec4f {
  let rest = select(4u, 5u, slab == 3u) * kSlab;
  let r = work[rest + texel_of(c)];
  let ro = work[rest + texel_of(vec2u(256u) - c)];
  if (slab == 1u) {
    return turned(z.xy, o.xy, r.xy, ro.xy, c, step.window.z, true);
  }
  if (slab == 2u) {
    return turned(z.zw, o.zw, r.zw, ro.zw, c, step.window.w, false);
  }
  return vec4f(ripple_slope(r.xy, ro.xy, c, step.ripple.x),
               ripple_slope(r.zw, ro.zw, c, step.ripple.y));
}

// Columns `group.x` (0 to 128) and the one against it, which for the first and the last is itself.
@compute @workgroup_size(64)
fn cs_waves(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_index) j: u32) {
  let columns = array<u32, 2>(group.x, (256u - group.x) & 255u);
  let sides = select(2u, 1u, (group.x & 127u) == 0u);
  var v: array<vec4f, 4>;
  for (var side = 0u; side < sides; side++) {
    for (var m = 0u; m < 4u; m++) {
      v[m] = work[(j + m * 64u) * kN + columns[side]];
    }
    transform(j, kInto, &v);
    for (var m = 0u; m < 4u; m++) {
      waves[side][j + m * 64u] = v[m];
    }
  }
  workgroupBarrier();
  let slabs = u32(step.info.z);
  for (var slab = 1u; slab <= slabs; slab++) {
    for (var side = 0u; side < sides; side++) {
      for (var m = 0u; m < 4u; m++) {
        let c = vec2u(columns[side], j + m * 64u);
        v[m] = wave_after(slab, c, waves[side][c.y], waves[sides - 1u - side][(256u - c.y) & 255u]);
      }
      transform(j, kBack, &v);
      for (var m = 0u; m < 4u; m++) {
        work[slab * kSlab + (j + m * 64u) * kN + columns[side]] = v[m];
      }
    }
  }
}

// The sea's slope variance a unit of ln k and of angle at a wave vector: the chop's, every way; the
// wind's, spread to a right angle either side of its heading.
fn sea_density(k2: vec2f, k: f32) -> f32 {
  let l = log(k);
  var d = step.sea.x * smoothstep(step.sea.y - 0.1, step.sea.y + 0.1, l) *
          (1.0 - smoothstep(step.sea.z - 0.1, step.sea.z + 0.1, l)) / (2.0 * kPi);
  let along = dot(k2, vec2f(sin(step.wind.w), cos(step.wind.w))) / k;
  if (along > 0.0) {
    d += step.wind.x * smoothstep(step.wind.y - 0.1, step.wind.y + 0.1, l) *
         (1.0 - smoothstep(step.wind.z - 0.1, step.wind.z + 0.1, l)) * along * along * 2.0 / kPi;
  }
  return d;
}

// A bin's wave at rest: its height's random amplitude (a Gaussian pair), `share` of the sea's
// power.
fn rest_at(c: vec2u, dx: f32, share: f32, salt: u32) -> vec2f {
  let k2 = wave_of(c, dx);
  let k = length(k2);
  if (k <= 0.0 || share <= 0.0) {
    return vec2f(0.0);
  }
  let dk = 2.0 * kPi / (kNf * dx);
  let variance = share * sea_density(k2, k) / (k * k) * dk * dk / (k * k);
  let u = sheet_hash(c.x + 977u * salt, c.y + 131u * u32(step.sea.w), salt);
  let r = sqrt(-log(max(1.0 - u.x, 1e-7)) * variance) * kNf * kNf;
  return r * vec2f(cos(2.0 * kPi * u.y), sin(2.0 * kPi * u.y));
}

// The sea's waves at rest (once a sea, slabs 4 and 5) and a still disturbance.
@compute @workgroup_size(8, 8)
fn cs_sea(@builtin(global_invocation_id) id: vec3u) {
  let c = id.xy;
  let here = texel_of(c);
  let fine = 2.0 * kPi / max(length(wave_of(c, step.window.z)), 1e-6);
  let wide = 2.0 * kPi / max(length(wave_of(c, step.window.w)), 1e-6);
  let a = held(fine, step.window.z) * fine_share(fine);
  let b = 1.0 - fine_share(wide);
  work[4u * kSlab + here] = vec4f(rest_at(c, step.window.z, a, 1u), rest_at(c, step.window.w, b, 2u));
  // What the fine scale cannot hold, on the two ripple tiles, half the power each.
  let ra = 2.0 * kPi / max(length(wave_of(c, step.ripple.x)), 1e-6);
  let rb = 2.0 * kPi / max(length(wave_of(c, step.ripple.y)), 1e-6);
  let pa = 0.5 * (1.0 - held(ra, step.window.z)) * held(ra, step.ripple.x);
  let pb = 0.5 * (1.0 - held(rb, step.window.z)) * held(rb, step.ripple.x);
  work[5u * kSlab + here] = vec4f(rest_at(c, step.ripple.x, pa, 3u), rest_at(c, step.ripple.y, pb, 4u));
  work[kSlab + here] = vec4f(0.0);
  work[2u * kSlab + here] = vec4f(0.0);
}
