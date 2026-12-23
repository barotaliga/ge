// WHAT A STRIKE THROWS, AND THE NAIL IT LEAVES (render/strikes.hpp), placed from the hit's age by
// the vertex shader alone: nothing is born, stepped or sorted anywhere.
//
// - `vs_nail`: the nail standing out of the wall along the way it came, shaking for a moment as it
//   sticks, glowing where the wall gripped it, then plain steel under the room's light.
// - `vs_flying`: per hit a run of vertices cut into the powder (a thick heart and ragged jets), the
//   chips (a few tumbling lumps of eight knocked-about faces, the broken ones pale, and crumbs
//   round them, all in the wall's own colour, hopping on the floor) and the sparks (thin capsules
//   laid along their own flight, cooling as they go). Under water the powder is a slow bloom of
//   silt, the chips sink, and the sparks' run is a few bubbles.
//
// One blend for all: `colour.rgb + picture x (1 - colour.a)`; sparks carry no alpha.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/blackbody.wgsl"
#include "render/wgsl/strike_common.wgsl"

const kPuffs = 8u;
const kLumps = 6u;
const kCrumbs = 20u;
const kSparks = 14u;
const kStoneSparks = 2u;   // of them, hot ones off stone
const kPuffVerts = 48u;    // kPuffs quads
const kLumpVerts = 144u;   // kLumps lumps of eight faces
const kCrumbVerts = 120u;  // kCrumbs quads
const kGravity = 9.81;
const kGritStop = 0.16;    // s: the air stops grit within this
const kSawBeat = 0.1;        // s between a blade's strikes: its pieces leave over it
const kSawBranches = 14u;     // of a blade's sparks, those a bigger one bursts into
const kShutter = 0.014;    // s: how much of its flight a spark smears over

struct FlyOut {
  @builtin(position) position: vec4f,
  @location(0) colour: vec4f,
  @location(1) q: vec4f,  // the card's own coordinates; z what it is; w its own seat in the noise
  @location(2) @interpolate(flat) more: vec4f,
}

const kQuad = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                              vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));
const kLumpAt = array<vec3f, 6>(vec3f(1.0, 0.0, 0.0), vec3f(0.0, 1.0, 0.0), vec3f(0.0, 0.0, 1.0),
                               vec3f(-1.0, 0.0, 0.0), vec3f(0.0, -1.0, 0.0), vec3f(0.0, 0.0, -1.0));
const kLumpFaces = array<u32, 24>(0u, 1u, 2u, 1u, 3u, 2u, 3u, 4u, 2u, 4u, 0u, 2u,
                                  1u, 0u, 5u, 3u, 1u, 5u, 4u, 3u, 5u, 0u, 4u, 5u);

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
  if ((s.kind & kStrikeCut) != 0u) {
    // Off a blade: on along its teeth, low over the surface, hardly out of its plane.
    let e = strike_dealt(s.seed, 0x1000u + k);
    return normalize(axes[0] + s.normal * (0.06 + 0.6 * e * e * tight) +
                     axes[1] * (0.42 * tight * (strike_dealt(s.seed, 0x2000u + k) - 0.5)));
  }
  let a = 6.2831853 * strike_dealt(s.seed, 0x1000u + k);
  let c = sqrt(strike_dealt(s.seed, 0x2000u + k)) * tight;
  let skid = s.dir - s.normal * dot(s.dir, s.normal);
  return normalize(s.normal + (axes[0] * cos(a) + axes[1] * sin(a)) * c + skid * 1.1);
}

// THE SPARKS OF A BLADE on metal: quad `k`'s, a long streak in the blade's own plane, skipping off
// the floor. The last few are what a bigger spark bursts into on its way.
fn saw_spark(s: Strike, axes: mat2x3f, at: vec3f, k: u32, q: vec2f, age_in: f32, floor_y: f32) -> FlyOut {
  let branch = k + kSawBranches >= u32(s.sparks);
  let own = select(k, (k * 7u) % (u32(s.sparks) - kSawBranches), branch);
  let d = strike_dealt(s.seed, 0x6000u + own);
  var age = age_in - kSawBeat * strike_dealt(s.seed, 0x9000u + own);
  var life = 0.16 + 0.62 * d * d;
  let e = strike_dealt(s.seed, 0x1000u + own);
  let way = normalize(axes[0] + s.normal * (0.03 + 0.42 * e * e) +
                      axes[1] * (0.13 * (strike_dealt(s.seed, 0x2000u + own) - 0.5)));
  var p0 = at + s.normal * 0.006 + axes[0] * (0.03 * e);
  var v0 = way * (s.speed * (0.65 + 1.0 * strike_dealt(s.seed, 0x7000u + own)));
  if (branch) {
    let burst = life * (0.45 + 0.4 * strike_dealt(s.seed, 0xa000u + k));
    let from_ = strike_flight(p0, v0, burst, floor_y, 0.45);
    age -= burst;
    life = 0.05 + 0.1 * strike_dealt(s.seed, 0xb000u + k);
    p0 = from_.p;
    v0 = from_.v * 0.7 + 3.4 * (vec3f(strike_dealt(s.seed, 0xc000u + k), strike_dealt(s.seed, 0xd000u + k),
                                      strike_dealt(s.seed, 0xe000u + k)) - 0.5);
  }
  if (age < 0.0 || age > life) {
    return nowhere();
  }
  let f = strike_flight(p0, v0, age, floor_y, 0.45);
  let tail = strike_flight(p0, v0, max(age - select(0.026, 0.012, branch), 0.0), floor_y, 0.45).p;
  let along = f.p - tail;
  let len = max(length(along), 1e-4);
  let dirn = along / len;
  let side = normalize(cross(dirn, normalize(-(f.p + tail) * 0.5)) + vec3f(1e-6, 0.0, 0.0));
  let thin = 0.0013 * (0.6 + 0.8 * strike_dealt(s.seed, 0xf000u + k));
  let wide = max(thin, length(f.p) * clock.pixel * 0.6);
  var o: FlyOut;
  o.position = frame.view_proj * vec4f(mix(tail, f.p, 0.5 + 0.5 * q.x) + dirn * (wide * q.x) + side * (wide * q.y), 1.0);
  let gone = 1.0 - smoothstep(0.7, 1.0, age / life);
  o.q = vec4f(q, 2.0, 0.0);
  o.more = vec4f(len / wide, 0.0, 0.0, 0.0);
  // Where they all leave from they lie over one another: each fainter there, so they never add up
  // to white.
  let spread = smoothstep(0.0, 0.05, age + select(0.0, 1.0, branch));
  // Burning steel, yellower than its heat alone.
  let kelvin = mix(2300.0, 1250.0, age / life);
  o.colour = vec4f(strike_heat(kelvin) * vec3f(1.0, 1.18, 0.45) * (1.6 * gone * (0.25 + 0.75 * spread) * min(1.0, 0.25 + thin / wide)), 0.0);
  return o;
}

@vertex
fn vs_flying(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> FlyOut {
  let s = strikes[iid];
  var age = clock.now - s.born;
  if (age < 0.0 || age > s.over) {
    return nowhere();
  }
  let at = s.at - frame.eye.xyz;
  let axes = strike_axes(s);
  let wet = (s.kind & kStrikeWet) != 0u;
  let floor_y = s.floor_y - frame.eye.y;
  let saw = (s.kind & kStrikeCut) != 0u;
  if (saw) {
    if ((s.kind & 15u) == 1u && !wet) {
      if (vid < kPuffVerts || (vid - kPuffVerts) / 6u >= u32(s.sparks)) {
        return nowhere();
      }
      return saw_spark(s, axes, at, (vid - kPuffVerts) / 6u, kQuad[vid % 6u], age, floor_y);
    }
    // Each piece in its own moment of the tenth of a second to the next strike.
    let lump = vid >= kPuffVerts && vid < kPuffVerts + kLumpVerts;
    age -= kSawBeat * strike_dealt(s.seed, 0x9000u + select(vid / 6u, 200u + (vid - kPuffVerts) / 24u, lump));
    if (age < 0.0) {
      return nowhere();
    }
  }
  var o: FlyOut;

  if (vid < kPuffVerts) {
    // THE POWDER: thrown out fast, stopped by the air within a hand's breadth, gone.
    // The first card is its heart, small and thick; the rest are jets drawn out along their way.
    let k = vid / 6u;
    let heart = k == 0u && !saw;
    let life = select(select(select(0.19, 0.12, heart), 0.55, saw), 1.6, wet);
    let x = age / (life * (0.7 + 0.6 * strike_dealt(s.seed, 0x40u + k)));
    if (s.powder < 0.02 || x >= 1.0) {
      return nowhere();
    }
    let way = select(strike_way(s, axes, 0x80u + k, 0.75), s.normal, heart);
    let body = select(s.radius, 0.05, saw);
    let far = body * select(3.0 + 6.0 * strike_dealt(s.seed, 0x50u + k), 0.8, heart) *
              select(1.0, 0.6, wet);
    let stop = select(select(0.045, 0.12, saw), 0.35, wet);
    let gone = 1.0 - exp(-age / stop);
    let c = at + s.normal * (s.radius * 0.35) + way * far * gone + vec3f(0.0, -0.12 * age, 0.0);
    let size = body * select(select(0.3 + 1.0 * sqrt(x), 0.35 + 2.1 * sqrt(x), saw), 0.7 + 1.0 * sqrt(x), heart || wet);
    let l = strike_light(s);
    let thick = min(s.powder, 1.2) * select(select(select(0.48, 0.9, heart), 0.27, saw), 0.3, wet) * (1.0 - x) *
                (1.0 - x);
    let to_eye = normalize(-c);
    let flat_way = way - to_eye * dot(way, to_eye);
    let right = normalize(flat_way + cross(vec3f(0.0, 1.0, 0.001), to_eye) * 1e-3);
    let up = cross(to_eye, right);
    let long = select(1.0 + 2.0 * length(flat_way) * (1.0 - 0.5 * x), 1.0, heart || wet);
    let q = kQuad[vid % 6u];
    o.position = frame.view_proj * vec4f(c + (right * (q.x * long) + up * q.y) * size, 1.0);
    o.colour = vec4f(strike_dust(s.wall) * l, thick);
    o.q = vec4f(q, 0.0, strike_dealt(s.seed, 0x60u + k));
    o.more = vec4f(x, size, long, 0.0);
    return o;
  }

  if (vid < kPuffVerts + kLumpVerts + kCrumbVerts) {
    // THE CHIPS: a few lumps, and a scatter of crumbs a tenth of their weight.
    let lump = vid < kPuffVerts + kLumpVerts;
    let j = vid - select(kPuffVerts + kLumpVerts, kPuffVerts, lump);
    let nth = select(j / 6u, j / 24u, lump);
    let k = nth + select(kLumps, 0u, lump);
    if (f32(nth) >= s.chips * select(1.5, 0.45, lump)) {
      return nowhere();
    }
    let d = strike_dealt(s.seed, 0x3000u + k);
    // Few large, many small, as stone breaks.
    let big = s.chip_m * select(0.09 + 0.2 * d * d, 0.34 + 0.8 * d * d, lump);
    let way = strike_way(s, axes, k, 1.15);
    let v = way * s.speed * (0.25 + 0.75 * strike_dealt(s.seed, 0x4000u + k)) *
            select(1.25, 1.1 - 0.5 * d, lump);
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
    f.p.y += big * 0.4 * f.rest;
    let dist = length(f.p);
    // Never under two thirds of a pixel: thinner in what it covers instead.
    let seen = dist * clock.pixel * 0.7;
    // A piece that flies past the eye stays a chip: never more than a fortieth of its distance.
    let size = max(min(big, dist * 0.025), seen) * (1.0 - smoothstep(s.over - 0.5, s.over, age));
    let cover = min(big / max(seen, 1e-6), 1.0);
    let alpha = cover * cover;
    let l = strike_light(s);
    // Broken faces are the wall's own inside, paler than the face it was painted or worn on.
    let broken = mix(s.wall, strike_dust(s.wall), 0.85);
    let how = s.kind & 15u;
    let inside = select(broken, s.wall * 1.05, how == 3u);
    if (!lump) {
      let to_eye = normalize(-f.p);
      let right = normalize(cross(vec3f(0.0, 1.0, 0.001), to_eye));
      let turn = d * 50.0 + select(age * 20.0, 0.0, f.rest > 0.5);
      let c = kQuad[j % 6u];
      let w = select(vec2f(1.0, 0.72), vec2f(1.7, 0.3), how == 2u) * c;
      let p = vec2f(w.x * cos(turn) - w.y * sin(turn), w.x * sin(turn) + w.y * cos(turn));
      // Lit from above: its top pale, its underside in its own shade.
      let shade = 0.95 + 0.45 * p.y;
      o.position = frame.view_proj *
                   vec4f(f.p + (right * p.x + cross(to_eye, right) * p.y) * size, 1.0);
      o.colour = vec4f(min(mix(s.wall, inside, 0.45 + 0.55 * d), vec3f(0.9)) * l * shade, alpha);
      o.q = vec4f(c, 5.0, 0.0);
      return o;
    }
    let axis = normalize(vec3f(strike_dealt(s.seed, 0x5000u + k), strike_dealt(s.seed, 0x5100u + k),
                               strike_dealt(s.seed, 0x5200u + k)) - 0.5);
    let spin = 14.0 + 40.0 * strike_dealt(s.seed, 0x5300u + k);
    let turn = select(age * spin * select(1.0, 0.12, wet), 3.0 * d, f.rest > 0.5) + 6.0 * d;
    let cs = cos(turn);
    let sn = sin(turn);
    // A lump (stone, tile, dirt) or a long sliver (wood), no two alike.
    let shape = select(vec3f(1.0, 0.62, 0.8), vec3f(2.2, 0.26, 0.4), how == 2u);
    let tri = j % 24u / 3u;
    var c: array<vec3f, 3>;
    for (var m = 0u; m < 3u; m++) {
      let i = kLumpFaces[tri * 3u + m];
      let salt = 0x8000u + k * 32u + i * 4u;
      let knock = vec3f(strike_dealt(s.seed, salt), strike_dealt(s.seed, salt + 1u),
                        strike_dealt(s.seed, salt + 2u)) - 0.5;
      let w = (kLumpAt[i] * (0.8 + 0.4 * strike_dealt(s.seed, salt + 3u)) + knock * 0.75) * shape;
      c[m] = w * cs + cross(axis, w) * sn + axis * dot(axis, w) * (1.0 - cs);
    }
    var n = normalize(cross(c[1] - c[0], c[2] - c[0]));
    n = select(n, -n, dot(n, c[0] + c[1] + c[2]) < 0.0);
    // One side in eight is the old face, the rest is fresh.
    let body = select(inside, s.wall, (tri * 5u + k) % 8u < 1u);
    let wide = 0.95 + 0.4 * n.y;
    let lit = mix(wide, 1.2 * max(dot(n, s.to), 0.0) + 0.55, 0.5 * s.share);
    // The floor under it keeps the light off its foot.
    let foot = 0.72 + 0.28 * smoothstep(-0.6, 0.5, c[j % 3u].y);
    o.position = frame.view_proj * vec4f(f.p + c[j % 3u] * size, 1.0);
    o.colour = vec4f(min(body, vec3f(0.9)) * l * (lit * foot * alpha), alpha);
    o.q = vec4f(0.0, 0.0, 1.0, 0.0);
    return o;
  }

  let j = vid - kPuffVerts - kLumpVerts - kCrumbVerts;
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
  // A hard wall strikes a few sparks among it.
  let how = s.kind & 15u;
  let molten = (s.kind & kStrikeMolten) != 0u;
  let few = how == 0u && k < kStoneSparks && !molten;
  let grit = how != 1u && !few && !molten;
  if (!grit && !few && f32(k) >= s.sparks) {
    return nowhere();
  }
  let life = select(0.12 + 0.42 * d * d, 0.16 + 0.34 * d, grit);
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
  let thin = select(0.0011, s.chip_m * (0.06 + 0.12 * d), grit);
  let wide = max(thin, dist * clock.pixel * 0.6);
  let base = mix(tail, f.p, 0.5 + 0.5 * q.x) + dirn * (wide * q.x) + side * (wide * q.y);
  o.position = frame.view_proj * vec4f(base, 1.0);
  let gone = 1.0 - smoothstep(select(0.75, 0.3, grit), 1.0, age / life);
  o.q = vec4f(q, 2.0, 0.0);
  o.more = vec4f(len / wide, 0.0, 0.0, 0.0);
  if (grit) {
    o.q.z = 4.0;
    o.colour = vec4f(min(strike_dust(s.wall), vec3f(0.9)) * strike_light(s),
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
                               vec3f(in.q.xy * vec2f(in.more.z, 1.0) * 0.2 * (1.0 - 0.35 * in.more.x),
                                     in.q.w), 0.0).rg;
    let soft = (1.0 - r2) * (1.0 - r2);
    let grain = smoothstep(0.42 + 0.3 * in.more.x, 0.86, 0.5 * n.r + 0.5 * n.g + 0.36 * soft);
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
  if (what > 3.5 && what < 4.5) {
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
  if (what > 4.5) {
    // A crumb: a round bit of the wall, its edge a pixel soft.
    let a = in.colour.a * (1.0 - smoothstep(0.55, 1.0, r2));
    o.colour = vec4f(in.colour.rgb * a, a);
    o.motion.z = a;
    return o;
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
