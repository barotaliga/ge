// BLACK FLUID (power_skins.wgsl's kWard, included by it) that a charge pulls into points: the skin of
// one nothing can hurt. It lies smooth and wet on him; where the charge passes it stands up in
// needles, and sinks back behind it.
//
// - `vs_spikes`: the needles (and a guard's crystals, power_crystal.wgsl); `charge_at`: where it is.
// - `black_fluid`: its colour.
//
// ge:summary Invulnerability's look: wet black fluid that a passing charge stands up in needles
// ge:keywords powerup invulnerability battle-suit ferrofluid needles spikes wet-black charge
// ge:skill render shooter
// ge:test tests/shooter_power_skins_test.cpp

const kSpikes = 220u;      // app/power_skins.cpp's kSpikeVerts
const kSpikeSides = 7u;
const kSpikeSteps = 5u;

@vertex
fn vs_spikes(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> SkinOut {
  let which = iid / kPerBody;
  let b = bodies[which];
  let quad = vid / 6u;
  let own = quad / (kSpikeSides * kSpikeSteps);
  let corner = array<vec2u, 6>(vec2u(0u, 0u), vec2u(1u, 0u), vec2u(1u, 1u), vec2u(0u, 0u),
                               vec2u(1u, 1u), vec2u(0u, 1u))[vid % 6u];
  // Its place on him is always the same; of a few, the one on the widest face, so they stand as
  // close on his chest as on his fingers.
  var p = some_point(b, vec3u(own, b.seed, 11u));
  for (var i = 1u; i < 4u; i++) {
    let other = some_point(b, vec3u(own, b.seed, 11u + i));
    if (other.wide > p.wide) {
      p = other;
    }
  }
  let luck = chance3(vec3u(own, b.seed, 41u));
  if (b.kind == kGuard) {
    var c = vs_crystal(b, p, own, quad % kSpikeSides, corner.x, (quad / kSpikeSides) % kSpikeSteps, corner.y, luck);
    c.body = which;
    c.layer = 1u;
    return c;
  }
  let charge = charge_at(b, p.rest);
  let s = f32((quad / kSpikeSides) % kSpikeSteps + corner.y) / f32(kSpikeSteps);
  let a = f32(quad % kSpikeSides + corner.x) / f32(kSpikeSides) * 6.2831853;
  let size = clamp(b.radius, 0.12, 0.9) * fine(b) * b.amount;
  let tall = size * charge * (0.11 + 0.21 * luck.x * luck.x);
  let foot = size * (0.030 + 0.022 * luck.y) * (0.35 + 0.65 * charge);
  let up = normalize(p.normal + (luck - 0.5) * 0.35);
  let side = normalize(cross(up, vec3f(0.31, 0.2, 0.93)));
  let round_ = side * cos(a) + cross(up, side) * sin(a);
  // A needle that runs out into the skin round its foot.
  let left = 1.0 - s;
  var o: SkinOut;
  o.at = p.at + up * (tall * s * s * 0.35 + tall * s * 0.65 - 0.002) + round_ * (foot * left * left * left + foot * 0.28 * left +
                                                     length(p.at) * powers.pixel * 0.7 * step(0.01, left));
  o.home = o.at;
  o.rest = p.rest;
  o.normal = normalize(round_ * tall + up * foot * (0.5 + 2.5 * left * left));
  o.body = which;
  o.layer = 1u;
  o.lift = s;
  o.position = on_screen(o.at, b);
  if (charge < 0.04) {
    o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  }
  return o;
}

// Where the charge is, 0..1: broad waves of it that go round him.
fn charge_at(b: Body, rest: vec3f) -> f32 {
  let t = powers.time;
  let q = rest / max(b.radius, 0.05);
  let w = air_noise(q * 0.42 + vec3f(t * 0.07, -t * 0.11, t * 0.05)).r;
  return smoothstep(0.37, 0.52, w + 0.05 * sin(t * 1.7 + q.y * 5.0));
}

// The fluid's colour: black, wet, the room in it only where it is seen along; the power shines
// through where the charge is new, `glow` 0..1.
fn black_fluid(b: Body, at: vec3f, n: vec3f, to_eye: vec3f, glow: f32) -> vec3f {
  let white = white_luminance();
  let r = reflect(-to_eye, n);
  let facing = clamp(dot(n, to_eye), 0.0, 1.0);
  let sheen = 0.05 + 0.95 * pow(1.0 - facing, 4.0);
  // A lit line high in the room, as wet things show it on every point they have.
  let strip = smoothstep(0.25, 0.4, r.y) * smoothstep(0.75, 0.6, r.y);
  let glint = pow(max(dot(n, normalize(to_eye + vec3f(0.25, 0.9, 0.1))), 0.0), 160.0);
  // Thin oil on it: its edge runs through colours near the power's own.
  let oil = 0.5 + 0.5 * cos(vec3f(0.0, 1.1, 2.3) + facing * 7.0 + powers.time * 0.4);
  let rim = pow(1.0 - clamp(dot(n, to_eye), 0.0, 1.0), 5.0);
  return room_along(at, r) * sheen +
         (mix(b.rgb, b.rgb * oil * 1.6, 0.5) * (rim * 0.45) + b.hot * (glint * 2.4 + strip * 0.06) +
          b.rgb * (glow * 0.7)) * (white * b.keys);
}
