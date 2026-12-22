// WHAT A STRIKE THROWS, AND THE NAIL IT LEAVES (render/strikes.hpp), placed from the hit's age by
// the vertex shader alone: nothing is born, stepped or sorted anywhere.
//
// - `vs_nail`: the nail standing out of the wall along the way it came, shaking for a moment as it
//   sticks, glowing where the wall gripped it, then plain steel under the room's light.
// - `vs_flying`: per hit a run of vertices cut into the powder's few soft puffs, the chips (each a
//   tumbling splinter in the wall's own colour, lit face by face, hopping on the floor) and the
//   sparks (thin capsules laid along their own flight, cooling as they go). Under water the
//   powder is a slow bloom of silt, the chips sink, and the sparks' run is a few bubbles.
//
// One blend for all: `colour.rgb + picture x (1 - colour.a)`; sparks carry no alpha.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/blackbody.wgsl"
#include "render/wgsl/strike_common.wgsl"

const kPuffs = 5u;
const kChips = 14u;
const kSparks = 10u;
const kPuffVerts = 30u;    // kPuffs quads
const kChipVerts = 168u;   // kChips pieces of four faces
const kGravity = 9.81;
const kGritStop = 0.16;    // s: the air stops grit within this
const kShutter = 0.014;    // s: how much of its flight a spark smears over

struct FlyOut {
  @builtin(position) position: vec4f,
  @location(0) colour: vec4f,
  @location(1) q: vec4f,  // the card's own coordinates; z what it is; w its own seat in the noise
  @location(2) @interpolate(flat) more: vec4f,
}

const kQuad = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                              vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));
const kTet = array<vec3f, 4>(vec3f(0.0, 0.9, 0.0), vec3f(0.95, -0.35, 0.1),
                             vec3f(-0.6, -0.4, 0.75), vec3f(-0.45, -0.3, -0.8));
const kTetFaces = array<u32, 12>(0u, 1u, 2u, 0u, 2u, 3u, 0u, 3u, 1u, 1u, 3u, 2u);

struct Flight {
  p: vec3f,
  v: vec3f,
  rest: f32,  // 1 lying still
}

// render/strike.cpp's strike_flight: falls, hops twice on the floor, lies.
fn strike_flight(p0: vec3f, v0: vec3f, age: f32, floor_y: f32, bounce: f32) -> Flight {
  var o: Flight;
  var p = p0;
  var v = v0;
  var left = age;
  for (var hop = 0; hop < 3; hop++) {
    let h = max(p.y - floor_y, 0.0);
    let land = (v.y + sqrt(v.y * v.y + 2.0 * kGravity * h)) / kGravity;
    if (left < land) {
      o.p = p + v * left - vec3f(0.0, 0.5 * kGravity * left * left, 0.0);
      o.v = v - vec3f(0.0, kGravity * left, 0.0);
      o.rest = 0.0;
      return o;
    }
    p = vec3f(p.x + v.x * land, floor_y, p.z + v.z * land);
    v = vec3f(v.x * 0.55, (kGravity * land - v.y) * bounce, v.z * 0.55);
    left -= land;
  }
  o.p = p;
  o.v = vec3f(0.0);
  o.rest = 1.0;
  return o;
}

fn nowhere() -> FlyOut {
  var o: FlyOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  return o;
}

// The way piece `k` leaves: a cone about the surface's normal leaning the way the round skids.
fn strike_way(s: Strike, axes: mat2x3f, k: u32, tight: f32) -> vec3f {
  let a = 6.2831853 * strike_dealt(s.seed, 0x1000u + k);
  let c = sqrt(strike_dealt(s.seed, 0x2000u + k)) * tight;
  let skid = s.dir - s.normal * dot(s.dir, s.normal);
  return normalize(s.normal + (axes[0] * cos(a) + axes[1] * sin(a)) * c + skid * 1.1);
}

@vertex
fn vs_flying(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> FlyOut {
  let s = strikes[iid];
  let age = clock.now - s.born;
  if (age < 0.0 || age > s.over) {
    return nowhere();
  }
  let at = s.at - frame.eye.xyz;
  let axes = strike_axes(s);
  let wet = (s.kind & kStrikeWet) != 0u;
  let floor_y = s.floor_y - frame.eye.y;
  var o: FlyOut;

  if (vid < kPuffVerts) {
    // THE POWDER: thrown out fast, stopped by the air within a hand's breadth, gone.
    let k = vid / 6u;
    let life = select(0.3, 1.6, wet);
    let x = age / (life * (0.7 + 0.6 * strike_dealt(s.seed, 0x40u + k)));
    if (s.powder < 0.02 || x >= 1.0) {
      return nowhere();
    }
    let way = strike_way(s, axes, 0x80u + k, 0.55);
    let far = s.radius * (2.2 + 4.5 * strike_dealt(s.seed, 0x50u + k)) * select(1.0, 0.6, wet);
    let stop = select(0.045, 0.35, wet);
    let c = at + s.normal * (s.radius * 0.35) + way * far * (1.0 - exp(-age / stop)) +
            vec3f(0.0, -0.12 * age, 0.0);
    let size = s.radius * (0.75 + 2.3 * sqrt(x));
    let l = strike_light(s);
    let pale = strike_pale(s.wall);
    let thick = min(s.powder, 1.2) * select(0.62, 0.3, wet) * (1.0 - x) * (1.0 - x);
    let to_eye = normalize(-c);
    let right = normalize(cross(vec3f(0.0, 1.0, 0.001), to_eye));
    let up = cross(to_eye, right);
    let q = kQuad[vid % 6u];
    o.position = frame.view_proj * vec4f(c + (right * q.x + up * q.y) * size, 1.0);
    o.colour = vec4f(pale * l * 0.92, thick);
    o.q = vec4f(q, 0.0, strike_dealt(s.seed, 0x60u + k));
    o.more = vec4f(x, size, 0.0, 0.0);
    return o;
  }

  if (vid < kPuffVerts + kChipVerts) {
    // THE CHIPS.
    let j = vid - kPuffVerts;
    let k = j / 12u;
    if (f32(k) >= s.chips) {
      return nowhere();
    }
    let d = strike_dealt(s.seed, 0x3000u + k);
    // A few real lumps a hit, seen across a room, and crumbs round them.
    let big = s.chip_m * select(0.38 + 0.5 * d, 1.0 + 0.6 * d, k < 4u);
    let way = strike_way(s, axes, k, 1.15);
    let v = way * s.speed * (0.25 + 0.75 * strike_dealt(s.seed, 0x4000u + k)) * (1.1 - 0.5 * d);
    let from_p = at + s.normal * 0.01 + axes[0] * (s.radius * (d - 0.5));
    var f: Flight;
    if (wet) {
      // Stopped by the water, then sinking, rocking as it goes.
      f.p = from_p + v * 0.05 * (1.0 - exp(-age / 0.05)) +
            vec3f(0.02 * sin(age * 6.0 + d * 30.0), -0.35 * age * (0.6 + d), 0.0);
      f.p.y = max(f.p.y, floor_y);
      f.v = vec3f(0.0);
      f.rest = select(0.0, 1.0, f.p.y <= floor_y);
    } else {
      f = strike_flight(from_p, v, age, floor_y, 0.35);
    }
    let dist = length(f.p);
    // Never under two thirds of a pixel: thinner in what it covers instead.
    let seen = dist * clock.pixel * 0.7;
    let size = max(big, seen) * (1.0 - smoothstep(s.over - 0.5, s.over, age));
    let axis = normalize(vec3f(strike_dealt(s.seed, 0x5000u + k), strike_dealt(s.seed, 0x5100u + k),
                               strike_dealt(s.seed, 0x5200u + k)) - 0.5);
    let spin = 14.0 + 40.0 * strike_dealt(s.seed, 0x5300u + k);
    let turn = select(age * spin * select(1.0, 0.12, wet), 3.0 * d, f.rest > 0.5) + 6.0 * d;
    let cs = cos(turn);
    let sn = sin(turn);
    // A flat flake (stone, tile) or a long sliver (wood).
    let how = s.kind & 15u;
    let shape = select(vec3f(1.0, 0.42, 0.8), vec3f(1.9, 0.22, 0.34), how == 2u);
    let tri = j % 12u / 3u;
    var c: array<vec3f, 3>;
    for (var m = 0u; m < 3u; m++) {
      let w = kTet[kTetFaces[tri * 3u + m]] * shape;
      c[m] = w * cs + cross(axis, w) * sn + axis * dot(axis, w) * (1.0 - cs);
    }
    let n = normalize(cross(c[1] - c[0], c[2] - c[0]));
    let l = strike_light(s);
    // Fresh inside on some faces, the wall's own paint on the rest.
    let raw = select(1.0, min(s.fresh, 1.5), (tri + k) % 3u != 0u);
    let lit = mix(0.85 + 0.35 * n.y, 1.5 * max(dot(n, s.to), 0.0) + 0.4, s.share);
    let cover = min(big / max(seen, 1e-6), 1.0);
    let alpha = cover * cover;
    o.position = frame.view_proj * vec4f(f.p + c[j % 3u] * size, 1.0);
    o.colour = vec4f(min(s.wall * raw, vec3f(0.9)) * l * lit * alpha, alpha);
    o.q = vec4f(0.0, 0.0, 1.0, 0.0);
    return o;
  }

  let j = vid - kPuffVerts - kChipVerts;
  let k = j / 6u;
  let q = kQuad[j % 6u];
  let d = strike_dealt(s.seed, 0x6000u + k);
  if (wet) {
    // A FEW BUBBLES let go of the hole, one ball each, wobbling up.
    if (k >= 3u) {
      return nowhere();
    }
    let r = 0.003 + 0.007 * d;
    let late = age - 0.12 * f32(k);
    if (late < 0.0) {
      return nowhere();
    }
    let rise = (0.22 + 12.0 * r) * late;
    let w = 9.0 + 5.0 * d;
    let c = at + s.normal * (0.02 + 0.05 * (1.0 - exp(-late * 6.0))) +
            vec3f(sin(late * w + d * 9.0) * r * 1.6, rise, cos(late * w * 0.9 + d * 5.0) * r * 1.6);
    let to_eye = normalize(-c);
    let right = normalize(cross(vec3f(0.0, 1.0, 0.001), to_eye));
    let l = strike_light(s);
    o.position = frame.view_proj * vec4f(c + (right * q.x + cross(to_eye, right) * q.y) * r, 1.0);
    o.colour = vec4f(l, (1.0 - smoothstep(s.over - 0.6, s.over, age)));
    o.q = vec4f(q, 3.0, 0.0);
    return o;
  }
  // THE SPARKS of metal; every other surface throws GRIT the same way, short streaks of its own
  // colour that fly fast, are stopped by the air and fall. No light of their own.
  let grit = (s.kind & 15u) != 1u && (s.kind & kStrikeMolten) == 0u;
  if (!grit && f32(k) >= s.sparks) {
    return nowhere();
  }
  let life = select(0.12 + 0.42 * d * d, 0.12 + 0.26 * d, grit);
  if (age > life) {
    return nowhere();
  }
  let way = strike_way(s, axes, 0x200u + k, 0.95);
  let v0 = way * s.speed * (1.0 + 1.6 * strike_dealt(s.seed, 0x7000u + k));
  let head_t = select(age, kGritStop * (1.0 - exp(-age / kGritStop)), grit);
  let old = max(age - kShutter, 0.0);
  let tail_t = select(old, kGritStop * (1.0 - exp(-old / kGritStop)), grit);
  let f = strike_flight(at + s.normal * 0.008, v0, head_t, floor_y, 0.45);
  let tail = strike_flight(at + s.normal * 0.008, v0, tail_t, floor_y, 0.45).p;
  let mid_e = normalize(-(f.p + tail) * 0.5);
  let along = f.p - tail;
  let len = max(length(along), 1e-4);
  let dirn = along / len;
  let side = normalize(cross(dirn, mid_e) + vec3f(1e-6, 0.0, 0.0));
  let dist = length(f.p);
  let thin = select(0.0011, s.chip_m * (0.05 + 0.09 * d), grit);
  let wide = max(thin, dist * clock.pixel * 0.6);
  let base = mix(tail, f.p, 0.5 + 0.5 * q.x) + dirn * (wide * q.x) + side * (wide * q.y);
  o.position = frame.view_proj * vec4f(base, 1.0);
  let gone = 1.0 - smoothstep(select(0.75, 0.3, grit), 1.0, age / life);
  o.q = vec4f(q, 2.0, 0.0);
  o.more = vec4f(len / wide, 0.0, 0.0, 0.0);
  if (grit) {
    o.q.z = 4.0;
    o.colour = vec4f(min(strike_pale(s.wall) * 0.92, vec3f(0.9)) * strike_light(s),
                     0.85 * gone * min(1.0, thin / wide));
    return o;
  }
  let kelvin = mix(2500.0, 1150.0, age / life);
  o.colour = vec4f(strike_heat(kelvin) * (2.4 * gone * min(1.0, 0.25 + thin / wide)), 0.0);
  return o;
}

struct FlyPixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_flying(in: FlyOut) -> FlyPixel {
  var o: FlyPixel;
  let what = in.q.z;
  o.motion = vec4f(0.0, 0.0, 0.8, 0.0);
  if (what < 0.5) {
    let r2 = dot(in.q.xy, in.q.xy);
    if (r2 >= 1.0) {
      discard;
    }
    // Grains, not a ball of smoke: the noise bites deeper as the puff opens.
    let n = textureSampleLevel(cloud_noise, linear_repeat,
                               vec3f(in.q.xy * 0.13 * (1.0 - 0.35 * in.more.x), in.q.w), 0.0).rg;
    let soft = (1.0 - r2) * (1.0 - r2);
    let grain = smoothstep(0.32 + 0.3 * in.more.x, 0.85, 0.65 * n.r + 0.35 * n.g + 0.4 * soft);
    let a = clamp(in.colour.a * soft * grain * 1.8, 0.0, 1.0);
    o.colour = vec4f(in.colour.rgb * a, a);
    o.motion.z = 0.5 * a;
    return o;
  }
  if (what < 1.5) {
    o.colour = in.colour;
    return o;
  }
  if (what < 2.5) {
    // A capsule: bright along its middle, its head hotter than its tail.
    let edge = 1.0 - in.q.y * in.q.y;
    let end = 1.0 - smoothstep(0.7, 1.0, abs(in.q.x));
    o.colour = vec4f(in.colour.rgb * (edge * end * (0.35 + 0.65 * smoothstep(-1.0, 0.8, in.q.x))), 0.0);
    return o;
  }
  if (what > 3.5) {
    // Grit: a smear of dust, thin at both ends.
    let edge = 1.0 - in.q.y * in.q.y;
    let end = 1.0 - smoothstep(0.35, 1.0, abs(in.q.x));
    let a = in.colour.a * edge * end;
    o.colour = vec4f(in.colour.rgb * a, a);
    o.motion.z = a;
    return o;
  }
  let r2 = dot(in.q.xy, in.q.xy);
  if (r2 >= 1.0) {
    discard;
  }
  // A ball of air: clear in the middle, its rim bright, one glint and the light through it.
  let rim = pow(r2, 3.0);
  let glint = exp(-dot(in.q.xy - vec2f(-0.35, 0.45), in.q.xy - vec2f(-0.35, 0.45)) * 40.0);
  let through = exp(-dot(in.q.xy - vec2f(0.3, -0.5), in.q.xy - vec2f(0.3, -0.5)) * 9.0);
  let a = in.colour.a;
  o.colour = vec4f(in.colour.rgb * a * (0.4 * rim + 1.6 * glint + 0.2 * through), 0.3 * rim * a);
  return o;
}

// ── The nail ──

struct NailOut {
  @builtin(position) position: vec4f,
  @location(0) normal: vec3f,
  @location(1) p: vec3f,
  @location(2) @interpolate(flat) light: vec3f,
  @location(3) @interpolate(flat) to: vec4f,
  @location(4) heat: f32,
}

const kNailSides = 6u;

@vertex
fn vs_nail(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> NailOut {
  var o: NailOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  let s = strikes[iid];
  let at = s.at - frame.eye.xyz;
  let age = clock.now - s.born;
  let dist = length(at);
  if (s.nail_m <= 0.0 || age < 0.0 || s.nail_m < dist * clock.pixel) {
    return o;
  }
  // Out of the wall the way it came in, never flat along it, shaking as it sticks.
  let axes = strike_axes(s);
  var w = normalize(s.normal * max(-dot(s.dir, s.normal), 0.35) -
                    (s.dir - s.normal * dot(s.dir, s.normal)));
  let shake = 0.13 * exp(-age / 0.07) * sin(age * 260.0);
  let a0 = 6.2831853 * strike_dealt(s.seed, 0x77u);
  let bend = axes[0] * cos(a0) + axes[1] * sin(a0);
  let u = normalize(cross(w, vec3f(0.31, 0.77, 0.55)));
  let v = cross(w, u);
  // Rings: in the wall, below the head, the head's under and upper edge; then its cap.
  let quad = vid / 6u;
  let c = array<vec2u, 6>(vec2u(0u, 0u), vec2u(1u, 0u), vec2u(1u, 1u), vec2u(0u, 0u),
                          vec2u(1u, 1u), vec2u(0u, 1u))[vid % 6u];
  let ring = quad / kNailSides;  // 0 shaft, 1 under the head, 2 the head's side, 3 the cap
  let k = f32((quad % kNailSides + c.x) % kNailSides) / f32(kNailSides) * 6.2831853;
  let round_r = max(0.0042 * (s.nail_m / 0.08), dist * clock.pixel * 0.55);
  let hs = array<f32, 5>(-0.15, 0.93, 0.93, 1.0, 1.0);
  let rs = array<f32, 5>(0.8, 1.0, 1.9, 1.75, 0.0);
  let i = ring + c.y;
  let radial = u * cos(k) + v * sin(k);
  let up = hs[i] * s.nail_m;
  let lean = bend * (shake * s.nail_m * hs[i] * hs[i]);
  let p = at + w * up + lean + radial * (rs[i] * round_r);
  o.position = frame.view_proj * vec4f(p, 1.0);
  o.normal = radial;
  if (ring == 1u) {
    o.normal = -w;
  } else if (ring == 3u) {
    o.normal = w;
  }
  o.p = p;
  let l = strike_light(s);
  o.light = l;
  o.to = vec4f(s.to, s.share);
  // Hot where the wall gripped it, the heat creeping out as it goes.
  o.heat = s.heat_k * exp(-age / s.heat_s) * (1.0 - 0.4 * clamp(hs[i], 0.0, 1.0));
  return o;
}

@fragment
fn fs_nail(in: NailOut) -> FlyPixel {
  var o: FlyPixel;
  let n = normalize(in.normal);
  let v = normalize(-in.p);
  let h = normalize(v + in.to.xyz);
  let spec = pow(max(dot(n, h), 0.0), 34.0);
  let edge = pow(1.0 - max(dot(n, v), 0.0), 3.0);
  let diffuse = mix(0.6 + 0.3 * n.y, 1.5 * max(dot(n, in.to.xyz), 0.0), in.to.w);
  let steel = vec3f(0.23, 0.225, 0.22);
  let c = in.light * (steel * diffuse + vec3f(0.95, 0.93, 0.9) * (1.1 * spec + 0.18 * edge));
  o.colour = vec4f(c + strike_heat(in.heat), 1.0);
  o.motion = vec4f(0.0);
  return o;
}
