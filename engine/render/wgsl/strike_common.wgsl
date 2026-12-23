// WHAT THE STRIKES' SHADERS SHARE (render/strikes.hpp): the record, the clock, the light on a
// strike, the heat's colour. Included after frame.wgsl and blackbody.wgsl.
//
// ge:summary Shared WGSL of the strikes: the hit's record, its age, the light on it, its heat
// ge:keywords render strike wgsl record age light heat strike_light strike_heat
// ge:skill render

struct Strike {
  at: vec3f,
  born: f32,
  normal: vec3f,
  radius: f32,
  dir: vec3f,
  seed: u32,
  wall: vec3f,
  kind: u32,
  light: vec3f,
  fresh: f32,
  floor_y: f32,
  nail_m: f32,
  heat_k: f32,
  heat_s: f32,
  glow: vec3f,
  depth: f32,
  chips: f32,
  sparks: f32,
  powder: f32,
  speed: f32,
  chip_m: f32,
  furrow: f32,
  reach: f32,
  over: f32,
  to: vec3f,
  share: f32,
}

struct StrikeClock {
  now: f32,       // s, the records' own clock
  pixel: f32,     // a pixel's size 1 m away, m
  pad0: f32,
  pad1: f32,
  heat: array<vec4f, kBlackbodyRows>,
}

@group(1) @binding(0) var<uniform> clock: StrikeClock;
@group(1) @binding(1) var<storage, read> strikes: array<Strike>;

const kStrikeWet = 16u;
const kStrikeMolten = 32u;
const kStrikeCut = 64u;       // a blade's
const kStrikeCutHeld = 128u;  // its mark is an earlier strike's

// How black a blast burns the wall round its crater, 0 for any other round.
fn strike_soot(s: Strike) -> f32 {
  return f32((s.kind >> 8u) & 255u) / 255.0;
}

const kStrikeHotK = 2400.0;  // the temperature whose glow is kStrikeHotKeys
const kStrikeHotKeys = 9.0;  // whites the eye is adapted to

fn strike_dealt(seed: u32, salt: u32) -> f32 {
  var x = (seed ^ salt) * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
  return f32(((x >> 22u) ^ x) & 0xffffu) / 65535.0;
}

// The glow of something at `kelvin`, in the picture's units.
fn strike_heat(kelvin: f32) -> vec3f {
  if (kelvin < kBlackbodyLoK) {
    return vec3f(0.0);
  }
  let c = blackbody_coord(kelvin);
  let i = u32(c);
  let hot = blackbody_coord(kStrikeHotK);
  let g = blackbody_mix(clock.heat[i], clock.heat[min(i + 1u, kBlackbodyRows - 1u)], fract(c),
                        clock.heat[u32(hot)].w);
  // The eye compresses it: a dull red still shows.
  return g * pow(max(max(g.r, max(g.g, g.b)), 1e-5), -0.6) *
         (kStrikeHotKeys * white_luminance());
}

// The axes in the surface: `t` along what the crater runs along, `b` across it.
fn strike_axes(s: Strike) -> mat2x3f {
  let n = s.normal;
  var t = vec3f(0.0);
  if ((s.kind & 15u) == 2u && (s.kind & kStrikeCut) == 0u) {
    // Wood: along its grain, taken as up a wall and along x on a floor.
    t = select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(n.y) > 0.7);
  } else {
    let a = 6.2831853 * strike_dealt(s.seed, 0x33u);
    // The round's way along the surface; a hit square on takes any angle.
    t = s.dir - n * dot(s.dir, n) + 0.02 * vec3f(cos(a), sin(a), cos(a * 1.7));
  }
  t = t - n * dot(t, n);
  t = normalize(select(t, vec3f(n.y, n.z, n.x), dot(t, t) < 1e-8));
  return mat2x3f(t, cross(n, t));
}

// The irradiance on a strike's face over pi (a white face's luminance there).
fn strike_light(s: Strike) -> vec3f {
  return s.light * white_luminance();
}

// The broken inside of a wall of colour `wall`: paler, a little greyer, its own hue kept. A dark wall
// is dark by its grime and its paint; what is under them never is, so it shows on the darkest.
fn strike_pale(wall: vec3f) -> vec3f {
  let y = max(dot(wall, kLuma), 0.02);
  let to = max(y, min(0.48, 1.8 * y + 0.07));
  return mix(wall * (to / y), vec3f(to), 0.18) * vec3f(1.0, 0.985, 0.955);
}

// The same thrown up in the light: finely ground, so whiter than any face of what it came from.
fn strike_dust(wall: vec3f) -> vec3f {
  let y = max(dot(wall, kLuma), 0.02);
  let to = max(y, min(0.55, 2.4 * y + 0.13));
  return mix(wall * (to / y), vec3f(to), 0.25) * vec3f(1.0, 0.985, 0.955);
}
