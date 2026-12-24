// THE AIR OVER A LAVA (render/lava_air.hpp; docs/liquids.md § The air over a lava): the smoke a
// melt gives off, marched through the box of air over the pool, one ray a block of pixels.
//
// Everything in it comes off the melt (lava_air_map.wgsl). SMOKE stands over what is open: a column
// leans and wavers as it climbs, so what is at a height came from a foot off to one side, wider the
// higher; it is carved by a noise that climbs with it. LIGHT comes from below and only from below:
// a point sees the melt as wide as it is high over it, through the smoke between, so a seam lights
// a curtain over itself, a raft leaves a dark one, and a billow is bright under and dark on top.
// Light that has come far is redder, as the smoke takes the blue and the green first.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/liquid_body.wgsl"

struct AirRow {
  map: vec4f,    // the map's corner x, z (m), a cell's width (m), its smallest mip
  size: vec4f,   // the map's width and depth (m), the air's height (m), a block's pixels
  gas: vec4f,    // extinction in a plume (1/m), its e-folding height (m), its climb (m/s), 0
  tint: vec4f,   // the smoke's albedo; the light's gain
}
@group(2) @binding(0) var<uniform> air: AirRow;
@group(2) @binding(1) var air_map: texture_2d<f32>;

struct BoxOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) @interpolate(flat) near: vec3f,  // the melt's light close over it, the frame's
  @location(2) @interpolate(flat) far: vec3f,   // and once smoke has filtered it
  @location(3) @interpolate(flat) room: vec3f,  // the room's and the sky's
}

// The melt's glow at `kelvin` as bright as the frame's white.
fn glow_white(kelvin: f32, white: f32) -> vec3f {
  let g = glow_at(kelvin);
  return g * (white / max(dot(g, kLuma), 1e-9));
}

@vertex
fn vs_air(@builtin(vertex_index) vid: u32) -> BoxOut {
  // Wound as liquid.wgsl's box: its far faces alone, from outside and from in it.
  let quads = array<vec4u, 6>(vec4u(0u, 4u, 6u, 2u), vec4u(1u, 3u, 7u, 5u), vec4u(0u, 1u, 5u, 4u),
                              vec4u(2u, 6u, 7u, 3u), vec4u(0u, 2u, 3u, 1u), vec4u(4u, 5u, 7u, 6u));
  let q = quads[vid / 6u];
  let k = array<u32, 6>(q.x, q.y, q.z, q.x, q.z, q.w)[vid % 6u];
  let bit = vec3f(f32(k & 1u), f32((k >> 1u) & 1u), f32((k >> 2u) & 1u));
  let w = vec3f(mix(body.box.x, body.box.z, bit.x), body.info.x + air.size.z * bit.y,
                mix(body.box.y, body.box.w, bit.z));
  var out: BoxOut;
  out.rel = w - frame.eye.xyz;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  let white = white_luminance();
  out.near = glow_white(body.lava0.x + 390.0, white) * air.tint.w;
  out.far = glow_white(body.lava0.x + 80.0, white) * air.tint.w;
  let middle = 0.5 * (body.box.xy + body.box.zw);
  out.room = 0.11 * white * (room_at(middle, body.flow.w) + 0.6 * body.flow.z);
  return out;
}

fn map_at(xz: vec2f, wide: f32) -> vec4f {
  let lod = clamp(log2(max(wide / air.map.z, 1.0)), 0.0, air.map.w);
  return textureSampleLevel(air_map, linear_clamp, (xz - air.map.xy) / air.size.xy, lod);
}

struct Gas {
  sigma: f32,  // 1/m
  below: f32,  // the smoke just under the point, for the shade it casts up
}

// THE SMOKE at world point `w`, `h` m over the melt.
fn gas_at(w: vec3f, h: f32, t: f32) -> Gas {
  var g = Gas(0.0, 0.0);
  let here = map_at(w.xz, 0.0);
  let open = here.z * smoothstep(0.0, 0.25, here.w - h);
  if (open <= 0.004) {
    return g;
  }
  let climb = air.gas.z;
  // The draught it leans on: slow, wide, stronger higher up.
  let high = h * 0.05 - t * climb * 0.03;
  let sway = textureSampleLevel(cloud_noise, linear_repeat, vec3f(w.x * 0.03, high, w.z * 0.03), 0.0).rg;
  let foot = w.xz + (sway * 2.0 - 1.0) * (0.3 + 1.1 * h);
  let from_melt = map_at(foot, 0.35 + 0.6 * h).y;
  // Where columns stand: broad bodies of smoke with clear air between them, each there for a while.
  let q = vec3f(foot.x, h * 0.55 - t * climb * 0.55, foot.y);
  let broad = textureSampleLevel(cloud_noise, linear_repeat,
                                 vec3f(q.x, 0.45 * q.y, q.z) / 22.0, 0.0).r;
  let column = broad + 0.20 * (from_melt - 0.5) - 0.03 * h;
  // The billows that carve them, rolling over as they climb: round heads outside, folds within.
  let roll = (sway - 0.5) * 1.6;
  let q1 = q + vec3f(roll.x, 0.0, roll.y);
  let head = textureSampleLevel(cloud_noise, linear_repeat, q1 / 8.5, 0.0).g;
  let q2 = vec3f(q.x, q.y - t * climb * 0.15, q.z) + (head - 0.5) * vec3f(0.9, 0.5, -0.9);
  let fold = textureSampleLevel(cloud_noise, linear_repeat, q2 / 3.1, 0.0).g;
  let carve = 0.62 * head + 0.38 * fold;
  let shape = smoothstep(0.0, 0.20, column - 0.43 - 1.15 * (0.60 - carve));
  // Hot gas is clear: it turns to smoke as it cools on its way up, and the rock under it stays crisp.
  let cooled = mix(0.3, 1.0, smoothstep(0.0, 1.5, h));
  let fall = cooled * exp(-h / air.gas.y) * (1.0 - smoothstep(0.55, 1.0, h / air.size.z));
  // A thin shimmer of gas lies on the melt itself under all of it.
  let skin = 0.045 * from_melt * exp(-h / 0.35);
  g.sigma = air.gas.x * open * (shape * fall * (0.4 + 0.9 * from_melt) + skin);
  // The smoke a little under it, for the shade it throws up: bright folds beneath, dark tops.
  let under = textureSampleLevel(cloud_noise, linear_repeat, (q1 - vec3f(0.0, 0.35, 0.0)) / 8.5, 0.0).g;
  g.below = smoothstep(0.0, 0.20, column - 0.43 - 1.15 * (0.60 - (0.62 * under + 0.38 * fold)));
  return g;
}

struct MarchOut {
  @location(0) gas: vec4f,
  @location(1) depth: vec4f,
}

const kStepsMost = 18;
const kStepLong = 0.45;  // m: a step of a short ray; a long one's are longer
const kReach = 48.0;  // m: how far through the air a ray is marched

@fragment
fn fs_air(in: BoxOut) -> MarchOut {
  let block = vec2i(in.position.xy);
  let px = i32(air.size.w);
  let pixel = min(block * px + px / 2, vec2i(frame.size.xy) - 1);
  let uv = (vec2f(pixel) + 0.5) * frame.size.zw;
  let dir = normalize(in.rel);
  let lo = vec3f(body.box.x, body.info.x, body.box.y) - frame.eye.xyz;
  let hi = vec3f(body.box.z, body.info.x + air.size.z, body.box.w) - frame.eye.xyz;
  let inv = 1.0 / select(dir, vec3f(1e-6), abs(dir) < vec3f(1e-6));
  let ta = lo * inv;
  let tb = hi * inv;
  let near = min(ta, tb);
  let far = max(ta, tb);
  let t0 = max(max(max(near.x, near.y), near.z), 0.0);
  let t1 = min(min(min(min(far.x, far.y), far.z), behind_distance(pixel, uv)), t0 + kReach);
  if (t1 <= t0) {
    discard;
    return MarchOut();
  }
  let t = frame.time.x;
  // Four rays of a square of blocks start a quarter of a step apart; laid over the picture four at a
  // time (lava_air_up.wgsl) they are one ray of four times the steps.
  let turn = (f32(((block.x & 1) * 2 + (block.y & 1) * 3) & 3) + 0.5) / 4.0;
  let run = t1 - t0;
  let steps = clamp(i32(ceil(run / kStepLong)), 5, kStepsMost);
  var clear = 1.0;
  var way = 0.0;  // the smoke's distance, by what of it is seen
  var c = vec3f(0.0);
  // The light comes up: toward an eye that looks down into it, it scatters on the more.
  let toward = 1.0 - 0.45 * dir.y;
  for (var i = 0; i < steps; i++) {
    let u = (f32(i) + turn) / f32(steps);
    let s = t0 + run * u * (0.4 + 0.6 * u);
    let ds = run * (0.4 + 1.2 * u) / f32(steps);
    let w = frame.eye.xyz + dir * s;
    let h = max(w.y - body.info.x, 0.0);
    let g = gas_at(w, h, t);
    if (g.sigma <= 1e-4) {
      continue;
    }
    // The melt it sees: as wide as it is high, and some of what lies farther round.
    let up = 0.65 * map_at(w.xz, 0.3 + 1.6 * h).x + 0.35 * map_at(w.xz, 1.5 + 5.0 * h).x;
    let shade = exp(-1.4 * g.below - 0.32 * h);
    let red = clamp(0.22 * h + 0.6 * (1.0 - shade), 0.0, 1.0);
    let light = mix(in.near, in.far, red) * (0.5 * up * shade * toward) + in.room;
    // Smoke against the eye is only a veil: it parts round the head.
    let part = 1.0 - exp(-g.sigma * ds * smoothstep(0.3, 4.0, s));
    c += clear * part * light * air.tint.rgb;
    way += clear * part * s;
    clear *= 1.0 - part;
    if (clear < 0.02) {
      break;
    }
  }
  var out: MarchOut;
  let thick = 1.0 - clear;
  // The fog of the place lies over the smoke as over all else at its distance.
  out.gas = local_fog_over(vec4f(min(c, vec3f(60000.0)), thick), uv, way / max(thick, 1e-4));
  out.depth = vec4f(textureLoad(scene_depth, pixel, 0).r, 0.0, 0.0, 0.0);
  return out;
}

// THE EMBERS: flecks of melt the draught carries up, each a streak of a few pixels. A fleck is a place in
// a square round the eye and a turn of its own clock: it leaves the melt where the melt is hottest,
// wavers up on the smoke's own draught and goes out as it cools. Nothing is stored.
struct EmberOut {
  @builtin(position) position: vec4f,
  @location(0) at: vec2f,                         // across and along the streak, -1..1
  @location(1) @interpolate(flat) glow: vec3f,
}

const kEmberSquare = 22.0;  // m: the square round the eye they fill

fn ember_at(birth: vec2f, age: f32, quick: f32, wave: vec2f) -> vec3f {
  let climb = air.gas.z * (1.1 + 1.3 * quick);
  let y = climb * (age + 0.35 * age * age / (1.0 + age));
  let sway = vec2f(sin(age * (2.1 + 2.0 * wave.x) + 40.0 * wave.y), cos(age * (1.7 + 2.3 * wave.y) + 40.0 * wave.x)) *
             (0.05 + 0.09 * y);
  let drift = (wave * 2.0 - 1.0) * 0.22 * y;
  return vec3f(birth.x + sway.x + drift.x, body.info.x + 0.02 + y, birth.y + sway.y + drift.y);
}

@vertex
fn vs_ember(@builtin(vertex_index) vid: u32, @builtin(instance_index) i: u32) -> EmberOut {
  var out: EmberOut;
  out.position = vec4f(0.0, 0.0, -1.0, 1.0);  // behind everything until it is seen to live
  out.at = vec2f(0.0);
  out.glow = vec3f(0.0);
  let own = hash2(vec2i(i32(i), 7));
  let life = 2.2 + 3.0 * own.x;
  let clock = frame.time.x / life + own.y * 17.0;
  let turn = i32(floor(clock));
  let age = fract(clock) * life;
  let a = hash2(vec2i(i32(i) + 1301, turn));
  let b = hash2(vec2i(i32(i) + 7919, turn));
  // Its place in the square, the copy of it nearest the eye.
  let birth = (a - round(a - frame.eye.xz / kEmberSquare)) * kEmberSquare;
  let from_melt = map_at(birth, 0.0);
  if (from_melt.x < 0.2 + 0.5 * b.x) {
    return out;
  }
  let now = ember_at(birth, age, b.y, b);
  let was = ember_at(birth, max(age - 0.03, 0.0), b.y, b);
  let over = map_at(now.xz, 0.0);
  if (over.z < 0.5 || now.y - body.info.x > min(over.w, air.size.z) - 0.1) {
    return out;
  }
  let left = 1.0 - age / life;
  let kelvin = mix(1250.0, body.lava0.x + 380.0, left * left);
  let white = white_luminance();
  let c0 = frame.view_proj * vec4f(now - frame.eye.xyz, 1.0);
  let c1 = frame.view_proj * vec4f(was - frame.eye.xyz, 1.0);
  if (c0.w < 0.15 || c1.w < 0.15) {
    return out;
  }
  let half_px = 0.5 * frame.size.xy;
  let p0 = c0.xy / c0.w * half_px;
  let p1 = c1.xy / c1.w * half_px;
  let run = p0 - p1;
  let along = select(vec2f(0.0, 1.0), run / max(length(run), 1e-4), length(run) > 0.5);
  let across = vec2f(-along.y, along.x);
  // Never thinner than a pixel: a far one is dimmer instead.
  let true_px = (0.004 + 0.005 * own.y) * length(vec3f(frame.view_proj[0].y, frame.view_proj[1].y, frame.view_proj[2].y)) *
                half_px.y / c0.w;
  let r = max(true_px, 0.9);
  let quad = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, -1.0),
                             vec2f(1.0, 1.0), vec2f(-1.0, 1.0))[vid];
  let mid = 0.5 * (p0 + p1);
  let px = mid + across * quad.x * r * 1.6 + along * quad.y * (r * 1.6 + 0.5 * length(run));
  let flick = 0.75 + 0.25 * sin(frame.time.x * (23.0 + 19.0 * own.x) + 50.0 * own.y);
  out.position = vec4f(px / half_px * c0.w, c0.z, c0.w);
  out.at = quad;
  out.glow = glow_white(kelvin, white) * (1.7 * flick * smoothstep(0.0, 0.25, left) *
                                          min(1.0, true_px * true_px / (r * r) + 0.12));
  return out;
}

struct EmberInk {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_ember(in: EmberOut) -> EmberInk {
  let k = max(1.0 - dot(in.at, in.at), 0.0);
  var out: EmberInk;
  out.colour = vec4f(in.glow * k * k, 0.0);
  out.motion = vec4f(0.0, 0.0, k, 0.0);
  return out;
}
