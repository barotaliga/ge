// THE ENERGY BALLS DRAWN (render/orb.hpp): one card a ball, on it a ball of light met by the
// pixel's ray in closed form. Drawn out along its flight, the ball is a sphere in a space squeezed
// along that way, so the same sums hold for a bolt six times as long as it is wide.
//
// - THE HEART: a bell of how near the ray passes its middle.
// - THE BODY: as thick as the ray's way through it, so it has no edge; where the ray goes in and
//   out the charge's veins are ridges of the noise volume carried round as the ball turns, the far
//   side's seen through the near.
// - THE CORONA: hair-thin arcs standing on it, bent, each reaching its own way out and letting go.
//
// `colour.rgb + picture x (1 - colour.a)`: the body hides a share of what is behind it, so it
// keeps its colour before a bright wall.
#include "render/wgsl/frame.wgsl"

struct Orb {
  at: vec3f,
  age: f32,
  way: vec3f,
  look: u32,
  tint: u32,
  seed: u32,
  pad: vec2u,
}
struct Look {
  radius: f32,
  long_by: f32,
  heart: f32,
  corona: f32,
  rgb: vec3f,
  veins: f32,
  heart_keys: f32,
  body_keys: f32,
  vein_scale: f32,
  turns: f32,
  grow: f32,
  hot_r: f32,  // the heart's own colour
  hot_g: f32,
  hot_b: f32,
}
struct Params {
  pixel: f32,
  pad0: f32,
  pad1: vec2f,
  looks: array<Look, 8>,
}

@group(1) @binding(0) var<uniform> orbs: Params;
@group(1) @binding(1) var<storage, read> list: array<Orb>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;

const kReach = 2.3;  // the card's half width, in the skin's radii

struct OrbOut {
  @builtin(position) position: vec4f,
  @location(0) ray: vec3f,                      // from the eye, reaching the card
  @location(1) @interpolate(flat) at: vec4f,    // its middle; its radius
  @location(2) @interpolate(flat) way: vec4f,   // its flight; how much longer than wide
  @location(3) @interpolate(flat) rgb: vec4f,   // its colour, linear; how far a thin one is faded
  @location(4) @interpolate(flat) own: vec4f,   // its turn (cos, sin), its seat in the noise, its age
  @location(5) @interpolate(flat) look: u32,
}

@vertex
fn vs_orb(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> OrbOut {
  let b = list[iid];
  let l = orbs.looks[b.look];
  let q = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, -1.0),
                          vec2f(1.0, 1.0), vec2f(-1.0, 1.0))[vid];
  let dist = max(length(b.at), 1e-3);
  let e = -b.at / dist;
  // The card's long side is the flight as the eye sees it.
  let flat_way = b.way - e * dot(b.way, e);
  let seen = length(flat_way);
  let along = select(normalize(cross(vec3f(0.0, 1.0, 0.001), e)), flat_way / max(seen, 1e-4),
                     seen > 0.02);
  let across = cross(e, along);
  // Never thinner than a pixel and a half: wider, its light kept.
  let true_r = l.radius * clamp(b.age / l.grow, 0.05, 1.0);
  let r = max(true_r, dist * orbs.pixel * 0.9);
  let long_by = 1.0 + (l.long_by - 1.0) * seen;
  // Stood toward the eye, so its near side is not cut by what it is beside.
  let c = b.at + (along * (q.x * (r * long_by + r * (kReach - 1.0))) + across * (q.y * r * kReach));
  var o: OrbOut;
  o.position = frame.view_proj * vec4f(c, 1.0);
  o.ray = c;
  o.at = vec4f(b.at, r);
  o.way = vec4f(b.way, l.long_by);
  let t = vec3f(f32((b.tint >> 16u) & 255u), f32((b.tint >> 8u) & 255u), f32(b.tint & 255u)) / 255.0;
  o.rgb = vec4f(select(l.rgb, pow(t, vec3f(2.2)) + 0.02, b.tint != 0u), true_r / r);
  let turn = 6.2831853 * l.turns * b.age + f32(b.seed & 255u);
  o.own = vec4f(cos(turn), sin(turn), f32(b.seed % 61u) * 0.173, b.age);
  o.look = b.look;
  return o;
}

// The veins at `n` on the skin: thin bright ridges where the noise crosses its middle.
fn orb_veins(n: vec3f, own: vec4f, scale: f32) -> f32 {
  let p = vec3f(n.x * own.x - n.z * own.y, n.y, n.x * own.y + n.z * own.x);
  let s = textureSampleLevel(cloud_noise, linear_repeat,
                             p * (0.11 * scale) + vec3f(own.z, own.w * 0.21, own.z * 1.7), 0.0).rg;
  let d = abs(s.r - 0.5) * 7.0 + abs(s.g - 0.5) * 1.2;
  return exp(-d * d * 3.0);
}

struct OrbPixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_orb(in: OrbOut) -> OrbPixel {
  let l = orbs.looks[in.look];
  let r = in.at.w;
  let ray = normalize(in.ray);
  // Into the space where the ball is a unit sphere: squeezed along its flight.
  let keep = 1.0 / in.way.w - 1.0;
  let c = (in.at.xyz + in.way.xyz * (dot(in.at.xyz, in.way.xyz) * keep)) / r;
  let d0 = (ray + in.way.xyz * (dot(ray, in.way.xyz) * keep)) / r;
  let speed = max(length(d0), 1e-6);
  let d = d0 / speed;
  let mid = dot(c, d);
  var miss = d * mid - c;  // from its middle to where the ray passes nearest
  // One drawn out is a drop: full and bright at its head, thin and fading at its tail.
  var burn = 1.0;
  if (in.way.w > 1.01) {
    let u = dot(miss, in.way.xyz);
    let full = smoothstep(-1.1, 0.55, u);
    miss = in.way.xyz * u + (miss - in.way.xyz * u) / mix(0.3, 1.0, full);
    burn = mix(0.12, 1.0, full * full);
  }
  let b = length(miss);
  if (b >= kReach) {
    discard;
  }
  // Cut where a wall stands before it, softly over its own depth.
  let depth = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  let wall = length(in.ray) * in.position.z / max(depth, 1e-9);
  let soft = clamp((wall - mid / speed) / r + 1.0, 0.0, 1.0);

  let heart_r = max(l.heart, 0.05);
  let heart = exp(-b * b / (heart_r * heart_r));
  // The body thins toward its edge and has none: gas held by its own charge, no shell.
  let thick = max(1.0 - b * b, 0.0);
  var body = 0.0;
  if (thick > 0.0) {
    let h = sqrt(thick);
    let near = orb_veins(miss - d * h, in.own, l.vein_scale);
    let far = orb_veins((miss + d * h) * 0.8, in.own, l.vein_scale);
    body = thick * mix(0.8, 0.22 + 1.9 * near + 0.8 * far, l.veins);
  }
  let hide = 0.6 * thick;
  var air = 0.3 * exp(-1.9 * b * b) + 0.05 * exp(-1.6 * b);
  // The corona: a few hair-thin arcs standing on it, bent as they turn with it, each reaching its
  // own way out and letting go.
  if (l.corona > 0.0 && b > 0.55) {
    let out = b - 0.55;
    let bend = 0.5 * out * (textureSampleLevel(cloud_noise, linear_repeat,
                                               miss * 0.23 + vec3f(in.own.w * 0.9, in.own.z, 0.0),
                                               0.0).r - 0.5) * 6.0;
    let n = miss / b;
    let seat = n + cross(d, n) * bend;
    let s = textureSampleLevel(cloud_noise, linear_repeat,
                               seat * (0.19 * l.vein_scale) +
                                 vec3f(in.own.z, in.own.w * 0.55, in.own.w * 0.4),
                               0.0).rg;
    let line = abs(s.r - 0.5) / (0.010 + 0.012 * out);
    let reach = clamp((s.g - 0.42) * 5.0, 0.0, 1.0);
    air += l.corona * 2.2 * exp(-line * line) * reach * exp(-out * 3.0) * smoothstep(0.55, 0.8, b);
  }
  air *= smoothstep(kReach, 1.3, b);
  let white = white_luminance();
  let hot = mix(in.rgb.rgb, vec3f(l.hot_r, l.hot_g, l.hot_b), 0.75);
  let light = hot * (heart * l.heart_keys) + in.rgb.rgb * ((body + air) * l.body_keys);
  let k = soft * in.rgb.w * burn;
  var o: OrbPixel;
  o.colour = vec4f(min(light * (white * k), vec3f(60000.0)), hide * k);
  o.motion = vec4f(0.0, 0.0, clamp(heart + body + air, 0.0, 1.0) * k, 0.0);
  return o;
}
