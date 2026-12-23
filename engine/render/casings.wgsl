// THE SPENT CASES DRAWN (render/casings.hpp): each a turned piece of brass, or a hull with a brass
// base, made by the vertex shader from its record and the clock; the soft dark it throws on the
// floor under it comes first. Opaque, round and lit per pixel: brass is a mirror of the room, so
// it is the room's light by which way it looks (bright above, dark along the horizon, the floor's
// below) and one hard glint of the lamp that slides along it as it tumbles.
#include "render/wgsl/frame.wgsl"

struct Arc {
  p : vec3f,
      from_s : f32,
               v : vec3f,
                   rate : f32,
                          way : vec3f,
                                floor_x : f32,
                                          axis : vec3f,
                                                 floor_z : f32,
}

struct Casing {
  arcs : array<Arc, 6>,
         light : vec3f,
                 born : f32,
                        to : vec3f,
                             share : f32,
                                     metal : vec3f,
                                             length_m : f32,
                                                        hull : vec3f,
                                                               radius_m : f32,
                                                                          rim : f32,
                                                                                neck : f32,
                                                                                       neck_at
      : f32,
        base : f32,
               pad : f32,
                     tau_s : f32,
                             over : f32,
                                    arc_count : u32,
}

struct CasingClock {
  now : f32, pixel : f32, pad : vec2f,
}

@group(1) @binding(0) var<uniform> clock : CasingClock;
@group(1) @binding(1) var<storage, read> casings : array<Casing>;

const kSides = 12u;
const kStrips = 9u;
const kFalls = 256u;
const kGravity = 9.81;

struct CaseOut {
  @builtin(position) position : vec4f,
                                @location(0) p : vec3f,
                                                 @location(1) normal : vec3f,
                                                                       @location(2) at
      : vec4f,  // along it 0..1; its radius against the body's; 1 inside; the shadow's
        @location(3) @interpolate(flat) id : u32,
                                             @location(4) @interpolate(flat) seen : vec2f
      ,  // what is left of it; 1 while it moves
}

const kCorners = array<vec2u, 6>(vec2u(0u, 0u), vec2u(1u, 0u), vec2u(1u, 1u), vec2u(0u, 0u),
                                 vec2u(1u, 1u), vec2u(0u, 1u));

struct Pose {
  p : vec3f, way : vec3f, arc : u32, moving : f32,
}

fn case_turned(a: vec3f, axis: vec3f, by: f32) -> vec3f {
  let c = cos(by);
  return a * c + cross(axis, a) * sin(by) + axis * (dot(axis, a) * (1.0 - c));
}

// render/casing.cpp's casing_at, and the rocking as it settles.
fn case_pose(id : u32, age : f32) -> Pose {
  let n = casings[id].arc_count & 255u;
  var k = 0u;
  while (k + 1u < n && age >= casings[id].arcs[k + 1u].from_s) {
    k++;
  }
  let a = casings[id].arcs[k];
  let s = max(age - a.from_s, 0.0);
  var o : Pose;
  o.arc = k;
  if (k + 1u == n && (casings[id].arc_count & kFalls) == 0u) {
    let u = min(s, a.rate);
    o.p = a.p + a.v * select(0.0, u - u * u / (2.0 * max(a.rate, 1e-6)), a.rate > 0.0);
    let x = clamp(s / 0.09, 0.0, 1.0);
    let rock = 0.16 * exp(-s / 0.11) * sin(s * 62.0) * x;
    o.way = normalize(mix(a.way, a.axis, x) + vec3f(a.floor_x, 1.0, a.floor_z) * rock);
    o.moving = select(0.0, 1.0, s < a.rate + 0.5);
    return o;
  }
  let tau = casings[id].tau_s;
  let steady = vec3f(0.0, -kGravity * tau, 0.0);
  o.p = a.p + (a.v - steady) * (tau * (1.0 - exp(-s / tau))) + steady * s;
  o.way = case_turned(a.way, a.axis, a.rate * s);
  o.moving = 1.0;
  return o;
}

@vertex fn vs_case(@builtin(vertex_index) vid : u32, @builtin(instance_index) id : u32) -> CaseOut {
  var o : CaseOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  let age = clock.now - casings[id].born;
  let over = casings[id].over;
  if (age < 0.0 || age >= over) {
    return o;
  }
  let pose = case_pose(id, age);
  let centre = pose.p - frame.eye.xyz;
  let dist = length(centre);
  let r = casings[id].radius_m;
  let long = casings[id].length_m;
  if (long < dist * clock.pixel) {
    return o;
  }
  o.id = id;
  o.seen = vec2f(1.0 - smoothstep(over - 0.8, over, age), pose.moving);
  let c = kCorners[vid % 6u];
  let quad = vid / 6u;

  if (quad == 0u) {
    // ITS SHADE on the floor it is over: tight and dark lying there, wide and faint above it.
    let n = casings[id].arc_count & 255u;
    let next = min(pose.arc + 1u, n - 1u);
    if (pose.arc + 1u == n && (casings[id].arc_count & kFalls) != 0u) {
      return o;
    }
    let under = casings[id].arcs[next];
    let last = casings[id].arcs[pose.arc];
    let nx = last.floor_x;
    let nz = last.floor_z;
    let up = vec3f(nx, sqrt(max(1.0 - nx * nx - nz * nz, 0.0)), nz);
    let high = dot(pose.p - under.p, up);
    if (up.y < 0.7 || high > 0.35) {
      return o;
    }
    let flat_way = pose.way - up * dot(pose.way, up);
    let lies = length(flat_way);
    let t = normalize(select(vec3f(1.0, 0.0, 0.0), flat_way, lies > 1e-3) -
                      up * up.x * select(1.0, 0.0, lies > 1e-3));
    let b = cross(up, t);
    let soft = r * 1.1 + max(high, 0.0) * 0.8;
    let q = vec2f(f32(1u - c.x), f32(c.y)) * 2.0 - 1.0;
    let half = vec2f(0.5 * long* lies + r + soft, r + soft);
    let p =
        centre - up * (high + r - 0.0015 - 0.0006 * dist) + t * (q.x * half.x) + b * (q.y * half.y);
    o.position = frame.view_proj * vec4f(p, 1.0);
    o.at = vec4f(q, 2.0, 0.62 * exp(-max(high, 0.0) / 0.07));
    return o;
  }

  // No depth of its own, so its rings are laid farthest first: down its mouth, then from the end
  // turned away from the eye to the end turned to it.
  let order = (quad - 1u) / kSides;
  let from_base = dot(pose.way, centre) < 0.0;
  let strip = select(select(8u - order, order - 1u, from_base), 8u, order == 0u);
  // The other way round, so its outside is the front.
  let k = f32((quad - 1u) % kSides + 1u - c.x) / f32(kSides) * 6.2831853;
  let ring = strip + c.y;
  let rim = casings[id].rim;
  let neck = casings[id].neck;
  let neck_at = casings[id].neck_at;
  let body = neck_at < 0.999;
  // Along it (base to mouth) and round it: base, rim, groove, body, shoulder, neck, and back in.
  let ys = array<f32, 10>(0.0, 0.0, 0.035, 0.05, 0.085, select(0.9, neck_at, body),
                          select(0.985, neck_at + 0.09, body), 1.0, 1.0, 0.45);
  let rs = array<f32, 10>(0.0, rim, rim, 0.84, 1.0, select(1.0, 0.97, body),
                          select(0.97, neck, body), neck, neck * 0.84, neck * 0.8);
  let w = pose.way;
  let u = normalize(cross(w, select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(w.y) > 0.9)));
  let v = cross(w, u);
  let radial = u * cos(k) + v * sin(k);
  // Never thinner than a pixel.
  let wide = max(r, dist * clock.pixel * 0.5);
  let p = centre + w * ((ys[ring] - 0.5) * long)+radial * (rs[ring] * wide);
  o.position = frame.view_proj * vec4f(p, 1.0);
  o.p = p;
  let along = vec2f((ys[strip + 1u] - ys[strip]) * long, (rs[strip + 1u] - rs[strip]) * r);
  let out = normalize(vec2f(-along.y, along.x) + vec2f(0.0, 1e-9));  // along w, along the radial
  o.normal = w * out.x + radial * out.y;
  o.at = vec4f(ys[ring], rs[ring], select(0.0, 1.0, strip == 8u), 0.0);
  return o;
}

struct CasePixel {
  @location(0) colour : vec4f, @location(1) motion : vec4f,
}

// What a mirror looking along `d` shows of the room, whites: a dim wall round the middle, a lit
// band above it, the ceiling dimmer over that, the floor below. The hard steps are what the eye
// reads as polished metal; an even room reads as clay, and a wall near black makes a case flying
// past the eye a black bar.
fn case_room(d: vec3f) -> f32 {
  return 0.3 + 1.2 * smoothstep(0.18, 0.42, d.y) * (1.0 - 0.6 * smoothstep(0.6, 0.85, d.y)) +
         0.3 * smoothstep(0.15, 0.5, -d.y);
}

@fragment fn fs_case(in : CaseOut) -> CasePixel {
  var o : CasePixel;
  o.motion = vec4f(0.0);
  if (in.at.z > 1.5) {
    let q = in.at.xy;
    let e = max(1.0 - dot(q, q), 0.0);
    o.colour = vec4f(0.0, 0.0, 0.0, in.at.w * e * e * in.seen.x);
    return o;
  }
  let light = casings[in.id].light * white_luminance();
  let to = casings[in.id].to;
  let share = casings[in.id].share;
  let v = normalize(-in.p);
  var n = normalize(in.normal);
  let along = in.at.x;
  let metal = casings[in.id].metal;
  let base = casings[in.id].base;
  let is_metal = along <= base || in.at.z > 0.5;
  let nv = max(dot(n, v), 0.0);
  let seen = reflect(-v, n);
  let glint = pow(max(dot(seen, to), 0.0), 60.0);
  let sheen = pow(max(dot(seen, to), 0.0), 9.0);
  let fresnel = pow(1.0 - nv, 5.0);
  var c : vec3f;
  if (is_metal) {
    let f = mix(metal, vec3f(1.0), fresnel);
    let room = case_room(seen) * (1.0 - 0.55 * share);
    // Metal keeps its own hue in a coloured room: the light on it is half greyed.
    let grey = dot(light, vec3f(0.2126, 0.7152, 0.0722));
    c = f * (room + share * (6.0 * glint + 1.1 * sheen)) *
        mix(vec3f(1.0), vec3f(grey) / max(light, vec3f(1e-6 + 0.2 * grey)), 0.5);
    // Powder burnt onto it by the mouth, and the primer's ring in its base.
    c *= mix(1.0, 0.55, smoothstep(0.82, 1.0, along) * step(0.999, base));
    if (along < 0.001) {
      let ring = abs(in.at.y - 0.42);
      c *= 1.0 - 0.75 * (1.0 - smoothstep(0.02, 0.07, ring));
    }
  } else {
    // The hull: a dull shine, its crimp opened out and singed.
    let diffuse = mix(0.6 + 0.4 * n.y, 1.5 * max(dot(n, to), 0.0) + 0.15, share);
    c = casings[in.id].hull * (diffuse * mix(1.0, 0.35, smoothstep(0.9, 1.0, along))) +
        vec3f(0.05 * case_room(seen) + 0.5 * fresnel * case_room(seen) + share * 0.35 * sheen);
  }
  if (in.at.z > 0.5) {
    c = metal * 0.06;  // down its mouth
  }
  o.colour = vec4f(c * light * in.seen.x, in.seen.x);
  o.motion.z = 0.8 * in.seen.y;
  return o;
}
