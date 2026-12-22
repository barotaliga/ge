// THE GAS GLOBES DRAWN (render/gas_globe.hpp): one card for the globe, then one a bubble it tears
// into. Gas in water is a mirror from inside the water: its rim throws back the light round it like
// quicksilver, its middle shows what is behind, and while the blast burns it is lit from within.
#include "render/wgsl/frame.wgsl"

struct Globe {
  at: vec3f,
  born: f32,
  light: vec3f,
  radius: f32,
  tint: vec3f,
  surface_y: f32,
  seed: u32,
  pad0: u32,
  pad1: u32,
  pad2: u32,
}
struct GlobeClock {
  now: f32,
  pixel: f32,  // a pixel's size 1 m away, m
  pad: vec2f,
}

@group(1) @binding(0) var<uniform> clock: GlobeClock;
@group(1) @binding(1) var<storage, read> globes: array<Globe>;

const kBeats = vec2f(0.19, 0.13);  // kGlobeBeatS
const kSecond = 0.62;              // the second beat's widest
const kCrushed = 0.3;              // between them
const kBubbles = 11u;
const kGlobeLife = 4.5;

struct GlobeOut {
  @builtin(position) position: vec4f,
  @location(0) q: vec3f,                        // the card, -1.6..1.6; how lumpy it is
  @location(1) @interpolate(flat) light: vec4f, // on a white face there; how much of it is left
  @location(2) @interpolate(flat) fire: vec4f,  // the light inside it; its own place in the noise
}

struct GlobePixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

const kGlobeCard = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                                   vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

fn globe_dealt(seed: u32, salt: u32) -> f32 {
  var x = (seed ^ (salt * 2654435761u)) * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
  return f32(((x >> 22u) ^ x) & 0xffffu) / 65535.0;
}

// globe_radius's twin.
fn globe_radius(age: f32) -> f32 {
  if (age < kBeats.x) {
    let s = sin(3.14159265 * age / kBeats.x);
    return max(sqrt(max(s, 0.0)), select(0.0, kCrushed, age > 0.5 * kBeats.x));
  }
  let x = (age - kBeats.x) / kBeats.y;
  if (x >= 1.0) {
    return 0.0;
  }
  return kCrushed + (kSecond - kCrushed) * sqrt(sin(3.14159265 * min(x, 0.5)));
}

@vertex
fn vs_globe(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> GlobeOut {
  var o: GlobeOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  let g = globes[iid];
  let age = clock.now - g.born;
  if (age < 0.0 || age > kGlobeLife) {
    return o;
  }
  let k = vid / 6u;
  let torn = kBeats.x + kBeats.y;
  var c = g.at - frame.eye.xyz;
  var radius = 0.0;
  var left = 1.0;
  var flat_by = 1.0;  // a big bubble rises as a cap, wider than it is tall
  var fire = vec3f(0.0);
  var lumpy = 0.0;
  if (k == 0u) {
    radius = g.radius * globe_radius(age);
    if (radius <= 0.0) {
      return o;
    }
    c.y += 0.35 * age * g.radius;
    left = 1.0 - smoothstep(torn - 0.05, torn, age);
    lumpy = 0.22 + 0.9 * smoothstep(0.08, torn, age);
    // The blast's own fire, choked in a twentieth of a second, and the spark of the crushing.
    let crush = (age - kBeats.x) / 0.018;
    let burn = exp(-age / 0.045);
    fire = (vec3f(1.0, 0.74, 0.42) * (16.0 * burn) +
            vec3f(1.0, 0.42, 0.12) * (3.0 * exp(-age / 0.11)) +
            vec3f(0.75, 0.88, 1.0) * (3.0 * exp(-crush * crush))) * white_luminance();
  } else {
    let r0 = globe_dealt(g.seed, 20u + k);
    let late = torn - 0.08 + 0.16 * globe_dealt(g.seed, 40u + k);
    let t = age - late;
    if (t < 0.0) {
      return o;
    }
    radius = g.radius * (0.07 + 0.2 * r0 * r0 * r0);
    let way = vec3f(globe_dealt(g.seed, 60u + k), globe_dealt(g.seed, 80u + k),
                    globe_dealt(g.seed, 100u + k)) * 2.0 - 1.0;
    // Up at what its size is worth, once the water lets it.
    let up = 0.72 * sqrt(9.81 * radius) + 0.12;
    let turn = t * (5.0 + 5.0 * r0) + 25.0 * r0;
    c += way * g.radius * (0.3 + 0.55 * (1.0 - exp(-t * 2.2))) +
         vec3f(sin(turn), 0.0, cos(turn * 0.83)) * (radius * 0.8 * smoothstep(0.0, 0.5, t)) +
         vec3f(0.0, up * (t - 0.18 * (1.0 - exp(-t / 0.18))) + 0.35 * late * g.radius, 0.0);
    flat_by = mix(1.0, 0.62 + 0.1 * sin(turn * 2.3), smoothstep(0.02, 0.07, radius));
    lumpy = 0.32 * smoothstep(0.02, 0.09, radius);
    left = smoothstep(0.0, 0.05, t) * (1.0 - smoothstep(kGlobeLife - 0.5, kGlobeLife, age));
    if (c.y + radius * flat_by > g.surface_y - frame.eye.y) {
      return o;  // burst
    }
  }
  let dist = max(length(c), 1e-3);
  let e = -c / dist;
  let right = normalize(cross(vec3f(0.0, 1.0, 0.001), e));
  let up = cross(e, right);
  let least = dist * clock.pixel * 0.8;
  let wide = max(radius, least);
  let q = kGlobeCard[vid % 6u] * 1.6;
  o.position = frame.view_proj *
               vec4f(c + (right * q.x + up * (q.y * mix(flat_by, 1.0, abs(e.y)))) * wide, 1.0);
  o.q = vec3f(q, lumpy);
  let cover = radius / wide;
  o.light = vec4f(g.light * g.tint * white_luminance(), left * cover * cover);
  o.fire = vec4f(fire, globe_dealt(g.seed, 7u + k) + age * 0.25);
  return o;
}

@fragment
fn fs_globe(in: GlobeOut) -> GlobePixel {
  let lump = textureSampleLevel(cloud_noise, linear_repeat,
                                vec3f(in.q.xy * 0.2, in.fire.w), 0.0).rg - 0.5;
  let q = in.q.xy * (1.0 + in.q.z * (lump.r + 0.5 * lump.g));
  let r2 = dot(q, q);
  if (r2 >= 1.0) {
    discard;
  }
  // The skin's way out, ruffled.
  let z = sqrt(1.0 - r2);
  let n = normalize(vec3f(q + lump * (0.9 * in.q.z), z));
  // From the water every slant past the critical angle is a perfect mirror: a broad bright rim.
  let mirror = smoothstep(0.35, 0.75, 1.0 - n.z);
  let above = smoothstep(-0.7, 0.9, n.y + 0.35 * lump.g);
  let glint = pow(max(dot(n, normalize(vec3f(-0.35, 0.75, 0.55))), 0.0), 60.0);
  let deep = in.light.rgb * (mirror * (0.12 + 1.5 * above * above) + 2.6 * glint + 0.06);
  // The light inside, thickest through the middle, and the skin's far side catching it.
  // It burns in billows: bright where they face the eye, sooty red between them, dark at the skin.
  let billow = textureSampleLevel(cloud_noise, linear_repeat,
                                  vec3f(q * (0.3 + 0.12 * z), in.fire.w * 1.7 + 0.35 * z), 0.0).rg;
  let hot = clamp(1.6 * billow.g + 1.1 * billow.r - 0.75, 0.0, 1.0);
  let glow = in.fire.rgb * mix(vec3f(0.16, 0.045, 0.02), vec3f(1.0), hot * hot) *
             (z * z * z + 0.3 * mirror * above);
  let a = in.light.a * (1.0 - smoothstep(0.94, 1.0, r2));
  let hides = 0.12 + 0.68 * mirror;
  var o: GlobePixel;
  o.colour = vec4f((deep + glow) * a, hides * a);
  o.motion = vec4f(0.0, 0.0, 0.8 * a, 0.0);
  return o;
}
