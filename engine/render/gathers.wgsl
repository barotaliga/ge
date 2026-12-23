// THE WIND-UP DRAWN (render/gather.hpp): one card for the light itself and one for each mote on its
// way in.
//
// THE LIGHT lies along the line between its two ends (a point's are the same): a white heart and
// its glow by how near the pixel's ray passes the line, in closed form; the arcs are lines across
// the card shaken by the noise, a new shape twenty times a second, each fading as the next leaps.
// A MOTE starts somewhere round it, winds in quickening and is drawn out along its way.
//
// All of it is light: nothing behind it is hidden.
#include "render/wgsl/frame.wgsl"

struct Gather {
  a: vec3f,
  age: f32,
  b: vec3f,
  lasts: f32,
  power: f32,
  scale: f32,
  look: u32,
  seed: u32,
}
struct Look {
  rgb: vec3f,
  heart: f32,
  reach: f32,
  mote: f32,
  motes: f32,
  drawn: f32,
  swirl: f32,
  arcs: f32,
  climbs: f32,
  pad: f32,
}
struct Params {
  pixel: f32,
  pad0: f32,
  pad1: vec2f,
  looks: array<Look, 8>,
}
@group(1) @binding(0) var<uniform> gathers: Params;
@group(1) @binding(1) var<storage, read> list: array<Gather>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;

fn gather_dealt(seed: u32, salt: u32) -> f32 {
  var x = (seed ^ (salt * 2654435761u)) * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
  return f32(((x >> 22u) ^ x) & 0xffffu) / 65535.0;
}

struct GatherOut {
  @builtin(position) position: vec4f,
  @location(0) q: vec4f,                         // over the card: m along it and across, or -1..1; the ray's length
  @location(1) @interpolate(flat) id: u32,
  @location(2) @interpolate(flat) mote: vec2f,   // its light (0: the light's own card)
  @location(3) @interpolate(flat) size: vec4f,   // the line's length as seen, the heart's radius, how far across, its middle's distance
}

const kCard = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                              vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

// Where a mote is at `k` of its way in.
fn gather_mote(to: vec3f, dir: vec3f, side: vec3f, reach: f32, swirl: f32, k: f32) -> vec3f {
  let left = pow(1.0 - k, 1.5);
  let turn = swirl * k * k;
  return to + (dir * cos(turn) + side * sin(turn)) * (reach * left);
}

@vertex
fn vs_gather(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> GatherOut {
  var o: GatherOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  o.id = iid;
  let g = list[iid];
  let l = gathers.looks[g.look];
  let q = kCard[vid % 6u];
  let part = vid / 6u;
  let mid = 0.5 * (g.a + g.b);
  let dist = max(length(mid), 1e-3);
  if (part == 0u) {
    let e = -mid / dist;
    let u = g.b - g.a;
    let flat_u = u - e * dot(u, e);
    let long = length(flat_u);
    let ex = select(normalize(cross(vec3f(0.0, 1.0, 0.001), e)), flat_u / max(long, 1e-4), long > 1e-3);
    let ey = cross(e, ex);
    let r = max(l.heart * g.scale * (0.35 + 0.65 * sqrt(g.power)), dist * gathers.pixel);
    let across = max(r * 4.5, l.arcs * 0.42 * long);
    // Stood toward the eye, so the claw it lies in does not cut it in two.
    let near = max(dist - r * 1.5, 0.15) / dist;
    let c = (mid + ex * (q.x * (0.5 * long + r * 4.5)) + ey * (q.y * across)) * near;
    o.position = frame.view_proj * vec4f(c, 1.0);
    o.q = vec4f(q.x * (0.5 * long + r * 4.5), q.y * across, length(c), 0.0);
    o.size = vec4f(long, r, across, dist * near);
    return o;
  }
  let m = part - 1u;
  if (f32(m) >= l.motes || g.age > g.lasts) {
    return o;
  }
  // Each comes in again and again, sooner as it fills.
  let own = gather_dealt(g.seed + m * 131u, 1u);
  let beat = g.age / (l.drawn * (0.75 + 0.5 * own)) + own;
  let turn = u32(floor(beat));
  let k = fract(beat);
  let seed = g.seed + m * 131u + turn * 977u;
  // Few at first; and none that set out before it began.
  if (gather_dealt(seed, 2u) > 0.3 + 0.9 * g.age / g.lasts || (turn == 0u && own > 0.05)) {
    return o;
  }
  let z = 2.0 * gather_dealt(seed, 3u) - 1.0;
  let a = 6.2831853 * gather_dealt(seed, 4u);
  let dir = vec3f(cos(a) * sqrt(1.0 - z * z), z, sin(a) * sqrt(1.0 - z * z));
  let side = normalize(cross(dir, vec3f(0.31, 0.9, 0.17)));
  let reach = l.reach * g.scale * (0.35 + 0.65 * gather_dealt(seed, 5u));
  var along = gather_dealt(seed, 6u);
  if (l.climbs > 0.0) {
    along *= min(1.15 * g.age / g.lasts, 1.0);
  }
  let to = mix(g.a, g.b, along);
  let p = gather_mote(to, dir, side, reach, l.swirl, k);
  let back = gather_mote(to, dir, side, reach, l.swirl, max(k - 0.07 - 0.05 * k, 0.0));
  let far = max(length(p), 1e-3);
  if (far < 0.2) {
    return o;
  }
  let e = -p / far;
  let s = p - back;
  let flat_s = s - e * dot(s, e);
  let long = length(flat_s);
  let ex = select(normalize(cross(vec3f(0.0, 1.0, 0.001), e)), flat_s / max(long, 1e-5), long > 1e-4);
  let ey = cross(e, ex);
  let r = l.mote * g.scale * (0.5 + 0.7 * gather_dealt(seed, 7u));
  let wide = max(r, far * gathers.pixel * 0.6);
  let c = p - ex * (0.5 * long);
  o.position = frame.view_proj *
               vec4f(c + ex * (q.x * (0.5 * long + wide)) + ey * (q.y * wide * 1.4), 1.0);
  o.q = vec4f(q, far, 0.0);
  o.mote = vec2f(max(smoothstep(0.0, 0.3, k) * (0.3 + 1.2 * k * k) * min(r / wide, 1.0), 1e-4), 1.0);
  return o;
}

struct GatherPixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_gather(in: GatherOut) -> GatherPixel {
  let g = list[in.id];
  let l = gathers.looks[g.look];
  var o: GatherPixel;
  let white = white_luminance();
  if (in.mote.x > 0.0) {
    // Brightest at its head, thinning behind.
    let head = smoothstep(-1.0, 0.9, in.q.x);
    let b = exp(-3.5 * in.q.y * in.q.y / max(head, 0.05)) * head * head *
            (1.0 - smoothstep(0.86, 1.0, in.q.x));
    let light = mix(l.rgb, vec3f(max(l.rgb.r, max(l.rgb.g, l.rgb.b))), 0.35 * b) * (b * in.mote.x);
    o.colour = vec4f(light * white, 0.0);
    o.motion = vec4f(0.0, 0.0, min(b, 0.8), 0.0);
    return o;
  }
  let long = in.size.x;
  let r = in.size.y;
  let x = in.q.x;
  let y = in.q.y;
  var on = clamp(x, -0.5 * long, 0.5 * long);
  var strength = 1.0;
  if (l.climbs > 0.0) {
    // The heat's front, on its way up the blade.
    let front = -0.5 * long + long * min(1.15 * g.age / g.lasts, 1.0);
    on = min(on, front);
    strength = 0.45 + 0.9 * exp(-pow((on - front) / (0.22 * long + 0.01), 2.0));
  } else if (long > 3.0 * r) {
    // Between two hands the light is in the hands.
    on = select(-0.5 * long, 0.5 * long, x > 0.0);
  }
  let d2 = ((x - on) * (x - on) + y * y) / (r * r);
  let d = sqrt(d2);
  let own = f32(g.seed & 63u) * 0.13;
  // THREADS OF LIGHT WOUND IN: read round the heart and down to it, sheared the nearer they are, and
  // running inward. A blade's rise off it instead, as flame does.
  var seat = vec3f(x / r * 0.035 - g.age * 0.5, abs(y) / r * 0.05 - g.age * 0.6, own + select(0.0, 0.4, y > 0.0));
  if (l.climbs <= 0.0) {
    let turn = l.swirl * 0.5 / (0.35 + d) + g.age * 2.0;
    let way = vec2f((x - on) * cos(turn) - y * sin(turn), (x - on) * sin(turn) + y * cos(turn)) / max(d * r, 1e-5);
    seat = vec3f(way * 0.33, own + 0.22 * log(d + 0.12) + g.age * 0.7);
  }
  let n = textureSampleLevel(cloud_noise, linear_repeat, seat, 0.0).rg;
  let fine = textureSampleLevel(cloud_noise, linear_repeat, seat * 2.3 + 0.37, 0.0).r;
  let thread = smoothstep(0.42, 0.74, 0.65 * n.r + 0.35 * fine);
  var heart = exp(-d2 * 14.0);
  var halo = (0.12 + 1.5 * thread) * exp(-1.35 * d) + 0.5 * exp(-d2 * 3.0) + 0.05 * exp(-0.8 * d);
  if (l.climbs > 0.0) {
    // Flame stands off the hot metal in tongues.
    let tongue = d / (0.5 + 2.4 * smoothstep(0.35, 0.8, n.r) + 0.5 * fine);
    heart = 0.6 * exp(-d2 * 9.0);
    halo = 0.9 * exp(-1.7 * tongue * tongue) + 0.05 * exp(-0.8 * d);
  }
  var arcs = 0.0;
  var lit = 0.0;
  if (l.arcs > 0.0 && long > 0.02) {
    let k = clamp(x / long + 0.5, 0.0, 1.0);
    let within = smoothstep(-0.02, 0.02, x / long + 0.5) * smoothstep(1.02, 0.98, x / long + 0.5);
    let swell = sqrt(max(4.0 * k * (1.0 - k), 0.0));
    let thin = max(0.0045 * g.scale, in.size.w * gathers.pixel * 0.7);
    for (var j = 0u; j < 4u; j++) {
      let beat = g.age * (15.0 + 4.0 * f32(j)) + f32(j) * 0.37;
      let turn = floor(beat);
      let seed = g.seed + j * 57u + u32(turn) * 211u;
      // Rarely at first, nearly always at the end.
      if (gather_dealt(seed, 1u) > 0.15 + 0.85 * g.power) {
        continue;
      }
      let own = vec3f(gather_dealt(seed, 2u), gather_dealt(seed, 3u), gather_dealt(seed, 4u));
      let wide = textureSampleLevel(cloud_noise, linear_repeat, vec3f(k * 0.16 * long + own.x, own.y, own.z), 0.0).rg;
      let small = textureSampleLevel(cloud_noise, linear_repeat, vec3f(k * 0.9 * long + own.z, own.x, own.y), 0.0).rg;
      let line = ((wide.r - 0.5) * 1.5 + (small.r - 0.5) * 0.3 + (own.y - 0.5) * 0.45) * swell * 0.5 * long;
      let off = (y - line) / thin;
      let left = 1.0 - fract(beat);
      let past = max(abs(x) - 0.5 * long, 0.0) / (0.035 * g.scale);
      lit += exp(-past * past) * left * left * 0.2 / pow(1.0 + pow((y - line) / (0.05 * g.scale), 2.0), 2.0);
      arcs += within * left * left * (1.0 / (1.0 + off * off * 0.8)) *
              smoothstep(1.0, 0.7, abs(y) / in.size.z);
    }
  }
  let edge = (1.0 - smoothstep(0.7, 1.0, abs(y) / in.size.z)) *
             (1.0 - smoothstep(0.65, 1.0, max(abs(x) - 0.5 * long, 0.0) / (4.5 * r)));
  let round_ = 1.0 - smoothstep(2.4, 4.5, d);
  let depth = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  let wall = in.q.z * in.position.z / max(depth, 1e-9);
  let clear = smoothstep(-0.02, 0.1, wall - in.q.z);
  let p = g.power * strength * edge * clear;
  let hot = vec3f(max(l.rgb.r, max(l.rgb.g, l.rgb.b)));
  let light = mix(l.rgb, hot, 0.75) * (2.2 * heart * p) + l.rgb * (1.1 * halo * p * round_) +
              (mix(l.rgb, hot, 0.55) * (1.4 * arcs) + l.rgb * lit) * (l.arcs * edge * clear);
  o.colour = vec4f(min(light * white, vec3f(60000.0)), 0.0);
  o.motion = vec4f(0.0, 0.0, clamp(heart * p + arcs, 0.0, 0.9), 0.0);
  return o;
}
