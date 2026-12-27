// WINGS (power_skins.wgsl's kFlight, included by it): one who weighs nothing has grown them. Two
// great wings of light open from his shoulders, feather over feather, each a pale quill in a veil of
// colour; they beat slowly and their tips lag behind. An item is carried on a pair of its own.
//
// - `vs_wings`, `fs_wings`: the feathers; `under_wings`: his body in their light;
//   `feathered`: the weapon in his hands.
//
// ge:summary Flight's look: two great beating wings of light, feather over feather
// ge:keywords powerup flight wings feathers beat angel levitation antigravity
// ge:skill render shooter
// ge:test tests/shooter_power_skins_test.cpp

const kFeathers = 26u;     // a wing's: the long ones, then as many short ones over their roots
const kFeatherCuts = 5u;

struct WingOut {
  @builtin(position) position: vec4f,
  @location(0) q: vec2f,       // across it, -1..1, and along it, 0..1
  @location(1) at: vec3f,
  @location(2) @interpolate(flat) body: u32,
  @location(3) @interpolate(flat) luck: vec3f,
}

fn wing_beat(ago: f32) -> f32 {
  let t = powers.time - ago;
  return 0.34 * sin(t * 2.5) + 0.10 * sin(t * 5.0 + 0.8);
}

// A point of a wing (out, up, back; in its body's radii), its beat over its shoulder's joint.
fn beaten(p: vec3f, u: f32) -> vec3f {
  let a = 0.20 + wing_beat(u * 0.28) * (0.55 + 0.6 * u);
  let c = cos(a);
  let s = sin(a);
  return vec3f(p.x * c - p.y * s, p.x * s + p.y * c, p.z);
}

@vertex
fn vs_wings(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> WingOut {
  let which = iid / kPerBody;
  let b = bodies[which];
  let quad = vid / 6u;
  let corner = array<vec2f, 6>(vec2f(-1.0, 0.0), vec2f(1.0, 0.0), vec2f(1.0, 1.0), vec2f(-1.0, 0.0),
                               vec2f(1.0, 1.0), vec2f(-1.0, 1.0))[vid % 6u];
  let feather = quad / kFeatherCuts;
  let own = feather % kFeathers;
  let hand = select(-1.0, 1.0, feather >= kFeathers);
  let half_ = kFeathers / 2u;
  let short = own >= half_;
  let u = (f32(own % half_) + select(0.0, 0.5, short)) / f32(half_ - 1u);
  let luck = chance3(vec3u(own, 5u, 9u));
  let v = (f32(quad % kFeatherCuts) + corner.y) / f32(kFeatherCuts);
  // The arm: out and up to the wrist, then along the hand to the tip.
  let arm = vec3f(0.10 + 0.95 * u, 0.62 * sin(min(u * 2.3, 1.9)) - 0.10 * u, 0.16 + 0.20 * u * u);
  let lean = mix(-1.75, -0.12, pow(u, 1.35)) + (luck.x - 0.5) * 0.10;
  let long = mix(0.62, 1.18, smoothstep(0.0, 0.85, u)) * select(1.0, 0.5, short) * (0.92 + 0.16 * luck.y);
  let way = vec2f(cos(lean), sin(lean));
  let droop = -0.10 * v * v * long;
  let along = arm + vec3f(way * (v * long), 0.10 * v * v + select(0.0, 0.025, short)) + vec3f(0.0, droop, 0.0);
  let wide = 0.072 * long * sqrt(max(sin(min(v * 1.15 + 0.10, 1.0) * 3.14159265), 0.0)) + 0.004;
  let p = beaten(along + vec3f(-way.y, way.x, 0.10) * (corner.x * wide), u + v * 0.6);
  var root = b.centre + vec3f(0.0, b.radius * 0.1, 0.0);
  if (has_head(b)) {
    root = vec3f(mix(b.head.x, b.centre.x, 0.4), b.head.y - b.radius * 0.34, mix(b.head.z, b.centre.z, 0.4));
  }
  let size = b.radius * select(1.25, 1.12, b.worn > 0.5) * smoothstep(0.0, 1.0, b.amount);
  var o: WingOut;
  o.at = root + (side_of(b) * (hand * p.x) + vec3f(0.0, p.y, 0.0) - ahead_of(b) * p.z) * size;
  o.q = vec2f(corner.x, v);
  o.body = which;
  o.luck = vec3f(luck.xy, select(0.0, 1.0, short));
  o.position = on_screen(o.at, b);
  return o;
}

@fragment
fn fs_wings(in: WingOut) -> Drawn {
  let b = bodies[in.body];
  let lit = white_luminance() * b.keys;
  let x = in.q.x;
  let v = in.q.y;
  // Barbs: fine lines that leave the quill at a slant, parted here and there.
  let slant = v * 34.0 - abs(x) * 5.0 + in.luck.x * 9.0;
  let barb = 0.72 + 0.28 * sin(slant * 3.1);
  let gap = smoothstep(0.03, 0.12, abs(fract(slant * 0.09 + in.luck.y) - 0.5) + (1.0 - abs(x)) * 0.12);
  let quill = exp(-x * x * 130.0) * (1.0 - v * 0.8);
  let rim = smoothstep(0.55, 1.0, abs(x)) * 0.6 + smoothstep(0.75, 1.0, v) * 0.7;
  let edge = smoothstep(1.0, 0.86, abs(x)) * smoothstep(1.0, 0.97, v);
  // Light runs out along them with each beat.
  let run = pow(0.5 + 0.5 * sin(v * 3.0 + in.luck.x * 1.5 - powers.time * 2.5), 6.0);
  let glow = b.rgb * (0.16 + 0.34 * rim + 0.30 * run) * barb + b.hot * (0.07 + 0.75 * quill + 0.34 * rim * barb + 0.25 * run * rim);
  let a = edge * gap * b.amount * mix(0.85, 1.0, in.luck.z);
  return drawn(glow * (lit * a * 1.15), a * 0.5, a * 0.5);
}

// The weapon in his own hands has no wings to show: it is feathered, row under row back from the
// muzzle and down its sides, with the light of each beat running down the rows.
fn feathered(b: Body, rest: vec3f, paint: vec3f, lit: f32) -> vec3f {
  // Along it (its own +x is ahead), and out and down from its ridge.
  let g = vec2f((abs(rest.z) - rest.y) / 0.024, -rest.x / 0.042);
  let first = floor(g.y);
  // The tip of the row before lies over the roots of this one.
  var row = first - 1.0;
  var q = vec2f(fract(g.x + 0.5 * row) - 0.5, g.y - row);
  var room = 0.5 * sqrt(max(1.0 - pow(max(q.y - 0.9, 0.0) / 0.85, 2.0), 0.0)) - abs(q.x);
  var shade = 1.0;
  if (room < 0.0) {
    shade = smoothstep(-0.22, 0.0, -room) * 0.3 + 0.7 * smoothstep(0.0, 0.25, -room);
    row = first;
    q = vec2f(fract(g.x + 0.5 * row) - 0.5, g.y - row);
    room = 0.5 - abs(q.x);
  }
  let luck = chance3(vec3u(u32(i32(floor(g.x + 0.5 * row)) + 4096), u32(i32(row) + 4096), 11u));
  let barb = 0.7 + 0.3 * sin(q.y * 26.0 - abs(q.x) * 30.0 + luck.x * 9.0);
  let quill = exp(-q.x * q.x * 420.0) * clamp(1.25 - q.y * 0.6, 0.0, 1.0);
  let rim = smoothstep(0.10, 0.0, room);
  let run = pow(0.5 + 0.5 * sin(row * 0.42 - powers.time * 2.5 + luck.y * 0.6), 6.0);
  let glow = b.rgb * (0.12 + 0.60 * rim + 0.55 * run) * barb +
             mix(b.rgb, b.hot, 0.6) * (0.55 * quill + 0.45 * rim * barb + 0.6 * run * (rim + quill));
  return paint * 0.25 * shade + glow * (lit * shade);
}

// His own body, his paint paler and the wings' light on his back and shoulders.
fn under_wings(b: Body, in: SkinOut, paint: vec3f, lit: f32, to_eye: vec3f) -> vec3f {
  if (b.worn > 1.5) {
    return feathered(b, in.rest, paint, lit);
  }
  let n = normalize(in.normal);
  let rim = pow(1.0 - clamp(dot(n, to_eye), 0.0, 1.0), 3.0);
  let behind = clamp(-dot(n, ahead_of(b)) * 0.6 + n.y * 0.5, 0.0, 1.0);
  // Marks of light climb him, thin as script, from the feet up.
  let q = in.rest / b.radius * 2.0;
  let mark = abs(air_noise(q * 0.7).r - 0.5);
  let climb = pow(0.5 + 0.5 * sin(q.y * 1.6 - powers.time * 1.7), 5.0);
  let line = exp(-mark * mark * 3000.0) * climb;
  return paint * (0.85 + 0.25 * behind) + (b.rgb * (rim * 0.5 + behind * 0.10 + line * 0.7) + b.hot * (rim * rim * 0.4 + line * 0.6)) * lit;
}
