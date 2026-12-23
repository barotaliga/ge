// AIRLINERS AND THEIR TRAILS (render/aircraft.hpp), blended over the sky at the end of its pass, where
// nothing nearer covers it (the far plane, depth `equal`), and under every cloud: a flight an
// instance, its trail a ribbon, its body a flat outline, its lights five points.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/night_sky.wgsl"
#include "render/wgsl/high_air.wgsl"

struct Craft {
  at: vec4f,    // from the eye, m; w: its speed, m/s
  way: vec4f,   // its heading's sine and cosine; its span, m; its trail's last age, s
  look: vec4f,  // the trail's width at a minute, m; its phase; its height over the world's 0, m
}
@group(1) @binding(0) var<storage, read> crafts: array<Craft>;

const kSteps = 40u;  // the trail's segments (render/aircraft.hpp's kFlightVertices)
const kEarth = 6.371e6;
// The wind aloft the trail is left to, m/s, and what it bends it by across.
const kAloft = vec3f(9.0, 0.0, 5.0);

struct Out {
  @builtin(position) position: vec4f,
  // a trail: across it (-1..1), its age (s), how long the air it is in has lain (m), its width (m);
  // a body: its outline's place in half spans; a light: its place in spreads
  @location(0) at: vec4f,
  @location(1) light: vec3f,  // what a white thing there is lit to
  @location(2) @interpolate(flat) kind: vec4f,  // 0 trail, 1 body, 2 light; its strength; the trail's end
  @location(3) rel: vec3f,    // from the eye, m
}

fn sunk(p: vec3f) -> vec3f {
  return vec3f(p.x, p.y - dot(p.xz, p.xz) / (2.0 * kEarth), p.z);
}

// The clip place of a point far off, on the far plane.
fn far_place(p: vec3f) -> vec4f {
  let q = frame.view_proj * vec4f(p, 0.0);
  return vec4f(q.xy, 0.0, q.w);
}

// What the sun, the moon and the sky give a trail's ice along `d`, `p` from the eye.
fn lit_ice(p: vec3f, height: f32) -> vec3f {
  let dist = length(p);
  let d = p / dist;
  let sky = clear_sky_up() + dark_light();
  let s = light_there(false, height, d, dist);
  let m = light_there(true, height, d, dist);
  let cs = dot(d, frame.night_sun.xyz);
  let cm = dot(d, frame.moon.xyz);
  // Ice throws most of it on ahead: a trail toward the sun burns.
  let ps = 1.5 + 0.5 * cs * cs + 3.5 * pow(max(cs, 0.0), 24.0);
  let pm = 1.5 + 0.5 * cm * cm + 3.5 * pow(max(cm, 0.0), 24.0);
  return (s * ps + m * pm) / (2.0 * PI) + sky * 0.8 / PI;
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32, @builtin(instance_index) k: u32) -> Out {
  var out: Out;
  out.position = vec4f(2.0, 2.0, 0.0, 1.0);
  let c = crafts[k];
  let ahead = vec3f(c.way.x, 0.0, c.way.y);
  let right = vec3f(c.way.y, 0.0, -c.way.x);
  let corner = array<vec2f, 6>(vec2f(-1.0, 0.0), vec2f(1.0, 0.0), vec2f(-1.0, 1.0), vec2f(-1.0, 1.0),
                               vec2f(1.0, 0.0), vec2f(1.0, 1.0))[i % 6u];
  let px = 2.0 / (frame.size.y * length(vec3f(frame.view_proj[0].y, frame.view_proj[1].y, frame.view_proj[2].y)));
  if (i < kSteps * 6u) {
    let s = (f32(i / 6u) + corner.y) / f32(kSteps);
    let last = min(c.way.w, 170000.0 / c.at.w);
    let age = last * s * s;
    let p0 = c.at.xyz - ahead * (c.at.w * age + 0.45 * c.way.z);
    let waves = sin(age * 0.021 + c.look.y * 40.0) * 0.12 * age;
    let p = sunk(p0 + kAloft * age + right * waves);
    let width = c.way.z * 0.5 + c.look.x * pow(age / 60.0, 0.8);
    let dist = length(p);
    // Never thinner than a pixel: fainter instead.
    let least = 1.3 * px * dist;
    let shown = max(width, least);
    let side = normalize(cross(ahead, p));
    let q = p + side * (corner.x * shown * 0.5);
    if (p.y < 0.0) {
      return out;
    }
    out.position = far_place(q);
    out.at = vec4f(corner.x, age, c.at.w * (frame.time.x - age) + c.look.y * 5000.0, width);
    out.light = lit_ice(p, c.look.z);
    out.kind = vec4f(0.0, width / shown, c.way.w, 0.0);
    out.rel = p;
    return out;
  }
  let p = sunk(c.at.xyz);
  let dist = length(p);
  if (p.y < 0.0) {
    return out;
  }
  out.light = lit_ice(p, c.look.z);
  out.rel = p;
  if (i < kSteps * 6u + 6u) {
    let place = vec2f(corner.x, corner.y * 2.0 - 1.0) * 1.1;
    out.position = far_place(p + (right * place.x + ahead * place.y) * (0.5 * c.way.z));
    out.at = vec4f(place, 2.0 * px * dist / c.way.z, 0.0);
    out.kind = vec4f(1.0, 1.0, 0.0, 0.0);
    return out;
  }
  // THE LIGHTS, seen once the sun is low where the eye is: which, where on it, how bright and when.
  let which = (i - kSteps * 6u - 6u) / 6u;
  let dusk = 1.0 - smoothstep(-0.05, 0.08, frame.night_sun.y);
  if (dusk <= 0.0) {
    return out;
  }
  let t = frame.time.x + c.look.y * 7.0;
  var place = vec2f(0.0);
  var tint = vec3f(1.0);
  var power = 0.35;
  if (which == 0u) {  // the beacon
    tint = vec3f(1.0, 0.12, 0.06);
    power = 1.6 * smoothstep(0.86, 0.93, sin(t * 6.2832)) ;
  } else if (which == 1u) {  // the strobes: two flashes close, then a wait
    let beat = fract(t / 1.3) * 1.3;
    power = 9.0 * (step(beat, 0.06) + step(abs(beat - 0.2), 0.03));
  } else if (which == 2u) {
    place = vec2f(1.0, -0.1);
    tint = vec3f(0.1, 1.0, 0.35);
  } else if (which == 3u) {
    place = vec2f(-1.0, -0.1);
    tint = vec3f(1.0, 0.1, 0.08);
  } else {
    place = vec2f(0.0, -0.95);
    power = 0.6;
  }
  if (power <= 0.0) {
    return out;
  }
  let scale = clamp(frame.size.y / 1080.0, 0.75, 3.0);
  let mid = far_place(p + (right * place.x + ahead * place.y) * (0.5 * c.way.z));
  let at = vec2f(corner.x, corner.y * 2.0 - 1.0) * 4.0;
  out.position = vec4f(mid.xy + at * scale * 0.8 * 2.0 * frame.size.zw * mid.w, 0.0, mid.w);
  out.at = vec4f(at, 0.0, 0.0);
  // Seen as the stars are (stars.wgsl): so many magnitudes over the faintest its sky lets show,
  // a steady light the second's at 15 km, a strobe brighter than any star.
  let near = clamp(pow(15000.0 / dist, 2.0), 0.02, 2.0);
  let bg = dot(sky_luminance(p / dist), kLuma) + frame.night.x * 0.5;
  let limit = limiting_magnitude(bg * kSunLux / frame.world.y) + 1.4;
  let over = limit - 1.0 + 1.0857 * log(power * near);
  out.light = tint * (9.0 * bg * pow(10.0, 0.33 * over) * dusk * smoothstep(0.0, 1.0, over));
  out.kind = vec4f(2.0, 1.0, 0.0, 0.0);
  return out;
}

fn hash1(n: f32) -> f32 {
  return fract(sin(n * 127.1) * 43758.547);
}
fn lumps(x: f32) -> f32 {
  let i = floor(x);
  let f = x - i;
  return mix(hash1(i), hash1(i + 1.0), f * f * (3.0 - 2.0 * f));
}

// An airliner from below: `p` in half spans, x to its right, y ahead; under 0 inside.
fn outline(p: vec2f) -> f32 {
  let x = abs(p.x);
  // The body, a long capsule drawn in behind; an engine under each wing; the wings and the tail, swept back and tapering.
  let body = length(vec2f(x, p.y - clamp(p.y, -0.9, 0.86))) -
             0.085 * (1.0 - smoothstep(0.3, 0.95, -p.y) * 0.75);
  let engine = length(vec2f(x - 0.34, p.y - clamp(p.y, 0.02, 0.17))) - 0.04;
  let sweep = p.y - (0.22 - 0.62 * x);
  let wing = max(max(sweep, -(sweep + mix(0.34, 0.09, x))), x - 1.0);
  let tail_at = p.y - (-0.76 - 0.55 * x);
  let tail = max(max(tail_at, -(tail_at + mix(0.2, 0.09, x * 2.6))), x - 0.38);
  return min(min(body, engine), min(wing, tail));
}

@fragment
fn fs_main(in: Out) -> @location(0) vec4f {
  let dist = length(in.rel);
  let d = in.rel / dist;
  let clear = (1.0 - frame.weather.y) * exp(-frame.weather.z * 10000.0);
  if (in.kind.x > 1.5) {
    return vec4f(in.light * exp(-0.5 * dot(in.at.xy, in.at.xy)) * clear, 0.0);
  }
  if (in.kind.x > 0.5) {
    let a = clamp(0.5 - outline(in.at.xy) / max(in.at.z, 1e-4), 0.0, 1.0) * clear;
    // Pale paint in its own shade from below, white where the sun is low enough to reach under.
    let shade = 0.32 + 0.4 * (1.0 - smoothstep(0.0, 0.5, frame.night_sun.y));
    // Round where the body is, darker along its flanks.
    let round = mix(1.0, 0.55, smoothstep(0.02, 0.09, abs(in.at.x)) * step(abs(in.at.x), 0.1));
    return vec4f(through_air(in.light * shade * round * a, a, d, dist), a);
  }
  let u = in.at.x;
  let age = in.at.y;
  let width = in.at.w;
  // Two threads at first, one by ten seconds, then a loose band.
  let apart = 0.45 * exp(-age / 6.0);
  let thin = mix(0.2, 0.42, 1.0 - exp(-age / 12.0));
  let one = exp(-pow((u - apart) / thin, 2.0)) + exp(-pow((u + apart) / thin, 2.0));
  let old = smoothstep(8.0, 90.0, age);
  let rolls = lumps(in.at.z / 90.0 + 0.8 * u * old) * 0.6 + lumps(in.at.z / 260.0) * 0.4;
  let torn = mix(1.0, smoothstep(0.1, 0.75, rolls + 0.25 * (1.0 - abs(u))), 0.75 * old);
  // It starts a little behind the engines, thins as it spreads and is gone at its end.
  let end = max(in.kind.z, 1.0);
  let made = smoothstep(0.02, 0.35, age) * pow(clamp(1.0 - age / end, 0.0, 1.0), 0.8);
  let edge = 1.0 - smoothstep(0.75, 1.0, abs(u));
  let depth = 1.7 * pow(18.0 / max(width, 18.0), 0.62) * one * torn * made * edge;
  let a = (1.0 - exp(-depth)) * in.kind.y * clear;
  if (a <= 0.0005) {
    discard;
  }
  return vec4f(through_air(in.light * a, a, d, dist), a);
}
