// WHAT THE SKY PASS AND THE STARS SHARE (render/sky.wgsl, render/stars.wgsl): the celestial sphere
// turned over the place, the faintest star the eye finds, a cheap noise on the sphere, and another
// world's planet, which hides the stars behind it. Requires frame.wgsl.

// NO HORIZON (render/sky_style.hpp's `floating`): a world hanging in the void, its sky going on
// under it in every direction.
fn floating() -> bool {
  return frame.style[11].x > 0.0;
}

// Whether the sky's lights are drawn along `d`: over the horizon (`under` a little below it), or
// everywhere where there is none.
fn sky_reaches(d: vec3f, under: f32) -> bool {
  return d.y > under || floating();
}

// The direction whose sky lies behind the lights along `d`: with no horizon there is no ground
// under it, and the horizon's sky goes on.
fn sky_dir(d: vec3f) -> vec3f {
  if (floating() && d.y < 0.0) {
    return normalize(vec3f(d.x, 1e-4, d.z) + vec3f(0.0, 0.0, 1e-6));
  }
  return d;
}

// The air from height `r` out to space along a ray whose cosine to the zenith is `mu`. With no
// horizon nothing stands in the way below: the air's there is the horizon's.
fn air_out(r: f32, mu: f32) -> vec3f {
  return transmittance_to_top(transmittance_lut, linear_clamp, r, select(mu, max(mu, 0.0), floating()));
}

// The sky's turn over the place: the sine and the cosine of the latitude, then the cosine and the
// sine of the sidereal angle. A vertex works it out once for every pixel's `celestial`.
fn sky_turn() -> vec4f {
  return vec4f(sin(frame.night.w), cos(frame.night.w), cos(frame.night.z), sin(frame.night.z));
}

// A world direction (x east, y up, z north) on the celestial sphere: x toward the vernal
// equinox, z toward the north pole. `turn` is `sky_turn()`, the same for the whole sky.
fn celestial(d: vec3f, turn: vec4f) -> vec3f {
  let sl = turn.x;
  let cl = turn.y;
  let sin_dec = d.y * sl + d.z * cl;
  let ch = d.y * cl - d.z * sl;  // cos(dec) cos(hour angle)
  let sh = -d.x;                 // cos(dec) sin(hour angle), the hour angle west
  // The right ascension is the sidereal angle less the hour angle.
  let cs = turn.z;
  let ss = turn.w;
  return vec3f(cs * ch + ss * sh, ss * ch - cs * sh, sin_dec);
}

// Back: a celestial direction in the world.
fn from_celestial(c: vec3f) -> vec3f {
  let sl = sin(frame.night.w);
  let cl = cos(frame.night.w);
  let cs = cos(frame.night.z);
  let ss = sin(frame.night.z);
  let ch = cs * c.x + ss * c.y;
  let sh = ss * c.x - cs * c.y;
  return vec3f(-sh, sl * c.z + cl * ch, cl * c.z - sl * ch);
}

// The magnitude of the faintest star seen against a sky of luminance `l` (cd/m2).
fn limiting_magnitude(l: f32) -> f32 {
  let b = -2.5 * log2(max(l, 1e-9) / 108000.0) * 0.30103;
  return 7.93 - 5.0 * log2(pow(10.0, 4.316 - b / 5.0) + 1.0) * 0.30103;
}

// Four uniform numbers off a cell.
fn hash4(cell: vec3u) -> vec4f {
  var v = cell * vec3u(1664525u, 1013904223u, 2654435761u) + vec3u(1013904223u, 12345u, 7u);
  v.x += v.y * v.z;
  v.y += v.z * v.x;
  v.z += v.x * v.y;
  v ^= v >> vec3u(16u);
  v.x += v.y * v.z;
  v.y += v.z * v.x;
  v.z += v.x * v.y;
  let w = v.x ^ v.y ^ v.z;
  return vec4f(vec4u(v, w * 747796405u + 2891336453u) >> vec4u(8u)) / 16777216.0;
}

// A cheap value noise on the celestial sphere, 0..1.
fn mottle(c: vec3f) -> f32 {
  let q = c * 24.0;
  let i = floor(q);
  let f = q - i;
  let w = f * f * (3.0 - 2.0 * f);
  let o = vec3u(vec3i(i) + vec3i(64));
  let n000 = hash4(o).x;
  let n100 = hash4(o + vec3u(1u, 0u, 0u)).x;
  let n010 = hash4(o + vec3u(0u, 1u, 0u)).x;
  let n110 = hash4(o + vec3u(1u, 1u, 0u)).x;
  let n001 = hash4(o + vec3u(0u, 0u, 1u)).x;
  let n101 = hash4(o + vec3u(1u, 0u, 1u)).x;
  let n011 = hash4(o + vec3u(0u, 1u, 1u)).x;
  let n111 = hash4(o + vec3u(1u, 1u, 1u)).x;
  let x0 = mix(mix(n000, n100, w.x), mix(n010, n110, w.x), w.y);
  let x1 = mix(mix(n001, n101, w.x), mix(n011, n111, w.x), w.y);
  return mix(x0, x1, w.z);
}

// How much of the sky the planet's ball and ring dim behind them.
const kPlanetDims = 0.5;

// The planet's bands: a stripe along its axis's latitude, mottled.
fn bands(lat: f32, q: vec3f) -> f32 {
  return 0.82 + 0.18 * sin(lat * 23.0 + 2.0 * mottle(q * 0.2)) + 0.08 * (mottle(q * 0.6) - 0.5);
}

// THE PLANET along `d`: rgb its light (lit by the sun as a ball is, its phase following, its
// night side faint; banded) and its ring's (a flat lit annulus round it, tilted toward the eye,
// the near half over the ball and the far half behind it), through the air; a: the share of the
// sky behind it the ball and the ring hide.
fn planet(d: vec3f) -> vec4f {
  let p = frame.style[5];
  let c = dot(d, p.xyz);
  if (c <= 0.0) {
    return vec4f(0.0);
  }
  // The disc's own frame: east and up across it, and a place on it in planet radii.
  let east = normalize(vec3f(p.z, 0.0, -p.x) + vec3f(1e-6, 0.0, 0.0));
  let up = cross(p.xyz, east);
  let q = vec2f(dot(d, east), dot(d, up)) / sin(p.w);
  let rho2 = dot(q, q);
  let tilt = frame.style[10].x;
  let outer = frame.style[6].w;
  // The ring's plane: its normal leans from the disc's up toward the eye by the tilt.
  let axis = normalize(up * cos(tilt) - p.xyz * sin(tilt));
  let rq = vec2f(q.x, q.y / max(sin(tilt), 0.02));
  let rr = length(rq);
  let sun = frame.night_sun.xyz;
  let e = frame.night_sun.w * frame.weather.x;
  var light = vec3f(0.0);
  var hide = 0.0;
  // The ball.
  let ball = rho2 < 1.0;
  if (ball) {
    let n = q.x * east + q.y * up - sqrt(1.0 - rho2) * p.xyz;
    let lambert = max(dot(n, sun), 0.0);
    let lat = asin(clamp(dot(n, axis), -1.0, 1.0));
    light = frame.style[6].xyz * (bands(lat, n * 40.0) * (lambert + 0.004) * e / PI);
    hide = 1.0 - smoothstep(0.96, 1.0, sqrt(rho2));
  }
  // The ring: the near half (under the disc's middle on screen) over the ball, the far half
  // where the ball does not cover it.
  if (outer > 1.0 && rr > 1.2 && rr < outer) {
    let near = rq.y < 0.0;
    if (near || !ball) {
      let t = (rr - 1.2) / (outer - 1.2);
      let gaps = smoothstep(0.0, 0.05, abs(t - 0.62)) * (0.6 + 0.4 * sin(t * 61.0));
      let lit = 0.25 + 0.75 * abs(dot(axis, sun));
      let alpha = 0.75 * gaps * smoothstep(0.0, 0.05, t) * smoothstep(1.0, 0.95, t);
      light = mix(light, frame.style[6].xyz * (0.7 * lit * e / PI), alpha);
      hide = max(hide, alpha);
    }
  }
  let through = air_out(radius_at(frame.eye.y), p.y);
  return vec4f(light * through, hide);
}
