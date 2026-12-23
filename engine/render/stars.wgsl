// THE STARS (render/stars.hpp's field), drawn after the sky and before the cloud: a small quad a
// star, added to the sky behind it, only where nothing nearer covers it (the far plane, depth
// `equal`). A star is worked once, in its first vertex's stage, and not in the pixels:
//
// - WHERE: its place on the celestial sphere turned over the horizon by the hour and the latitude
//   (night_sky.wgsl), none under it (but where the sky has no
//   horizon), none behind the moon, another world's moon or its planet.
// - SEEN OR NOT: against the sky behind it, by the faintest magnitude the eye finds there (the
//   sixth and a half under a dark sky, the fifth under a full moon, the first as civil twilight
//   ends), so they come out one by one, brightest first, high in the east before low in the west.
//   The field's faint stars reach further, as eyes long in the dark do.
// - HOW BRIGHT: a few times the sky behind it at the threshold and rising by magnitude, less than
//   its light does (a screen has a hundredth of the range), what is lost given to its size: the
//   brightest are wider and wear a faint skirt of glare, as in any eye or lens.
// - ITS COLOUR by B-V: a black body's tint, blue-white to orange, a little fuller than the eye's.
// - TWINKLE: the air's lenses, more the lower it stands (the third power of the air's depth over
//   it), red and blue apart near the horizon, so a low bright star flashes in colours.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/night_sky.wgsl"

@group(1) @binding(0) var<storage, read> field: array<vec4f>;

// How many times the sky behind it a star at the threshold is, and the decades of brightness drawn
// a magnitude (its light's own are 0.4).
const kSeen = 9.0;
const kRise = 0.33;
// How far past the threshold the faint stars are drawn, magnitudes.
const kPast = 1.4;
// A star's spread at the threshold, pixels of a picture 1080 high, and what a magnitude adds over
// the third.
const kSpread = 0.62;
const kSwell = 0.24;

struct StarOut {
  @builtin(position) position: vec4f,
  @location(0) at: vec2f,                      // pixels from its middle
  @location(1) @interpolate(flat) light: vec4f,   // rgb its peak; w: one over twice its spread squared
  @location(2) @interpolate(flat) glare: vec4f,   // the skirt's peak; w: one over its reach
}

// A black body's tint by B-V, luminance 1: its warmth by Ballesteros' fit, its colour by a curve
// through the white points of 2000 to 30000 K.
fn star_tint(bv: f32) -> vec3f {
  let t = 4600.0 * (1.0 / (0.92 * bv + 1.7) + 1.0 / (0.92 * bv + 0.62));
  let x = clamp(6600.0 / clamp(t, 2000.0, 30000.0), 0.22, 3.3);
  let c = vec3f(pow(x, select(0.55, 0.2, x > 1.0)), 1.0 - 0.1 * abs(log2(x)), pow(x, select(-0.42, -1.25, x > 1.0)));
  return c / dot(c, kLuma);
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32, @builtin(instance_index) k: u32) -> StarOut {
  var out: StarOut;
  out.position = vec4f(2.0, 2.0, 0.0, 1.0);  // culled
  let s = field[k];
  let d = from_celestial(s.xyz);
  let clear = (1.0 - frame.weather.y) * exp(-frame.weather.z * 10000.0);
  let by_day = select(0.0, frame.style[10].y, frame.night.x <= 0.0);
  if (!sky_reaches(d, -0.01) || clear <= 0.0) {
    return out;
  }
  let p = frame.view_proj * vec4f(d, 0.0);
  if (p.w <= 0.0 || abs(p.x) > 1.02 * p.w || abs(p.y) > 1.02 * p.w) {
    return out;
  }
  let mag = floor(s.w) / 64.0 - 2.0;
  let bv = fract(s.w) * 4.0 - 0.5;
  // The sky behind it, and the faintest seen there; under a world's sky with stars by day, the
  // share of it that style says, the faintest a small share of the snow's white.
  var bg = dot(sky_luminance(sky_dir(d)), kLuma) + frame.night.x * 0.5;
  var limit = limiting_magnitude(bg * kSunLux / frame.world.y) + kPast;
  if (by_day > 0.0) {
    bg = 0.015 * white_luminance();
    limit = mix(1.0, 7.0, by_day);
  }
  let fade = 1.0 - smoothstep(limit - 1.0, limit, mag);
  let hides = max(on_moon(d), select(0.0, planet(d).w, frame.style[5].w > 0.0));
  if (fade <= 0.0 || hides >= 1.0) {
    return out;
  }
  let air = air_out(kGroundRadius + max(frame.eye.w, 0.0), max(d.y, 0.0));
  // The twinkle: three slow beats a star's own, a fifth of a second to a second long, and the
  // colours a little apart.
  let own = hash4(vec3u(k, 77u, 5u));
  let depth = select(1.0 / max(d.y, 0.12), 1.0, floating());
  let shake = select(clamp(0.05 * depth * sqrt(depth), 0.0, 0.7), 0.0, frame.style[10].y > 0.0);
  let beat = frame.time.x * (vec3f(9.0, 14.3, 23.1) * (0.7 + 0.6 * own.x)) + own.yzw * 6.2832;
  let apart = 0.35 * min(depth - 1.0, 4.0) * vec3f(-1.0, 0.0, 1.0);
  let wave = 0.45 * sin(beat.x + apart) + 0.35 * sin(beat.y + 1.7 * apart) +
             0.2 * sin(beat.z + 2.3 * apart);
  let flicker = max(1.0 + shake * wave, vec3f(0.05));

  let over = max(limit - kPast - mag, -kPast);
  let scale = clamp(frame.size.y / 1080.0, 0.75, 3.0);
  let spread = (kSpread + kSwell * max(3.0 - mag, 0.0)) * scale;
  let peak = kSeen * bg * pow(10.0, kRise * over) * fade * clear * (1.0 - hides);
  let tint = mix(vec3f(1.0), star_tint(bv), 2.0) * air * flicker * peak;
  let bright = clamp((2.2 - mag) * 0.4, 0.0, 1.3) * smoothstep(1.5, 4.0, over);
  let reach = 3.2 * scale * (1.0 + bright);
  let half_size = ceil(max(3.0 * spread, select(0.0, 3.0 * reach, bright > 0.0))) + 1.0;
  let corner = vec2f(f32(i & 1u), f32(i >> 1u)) * 2.0 - 1.0;
  out.at = corner * half_size;
  out.position = vec4f(p.xy + vec2f(out.at.x, -out.at.y) * 2.0 * frame.size.zw * p.w, 0.0, p.w);
  out.light = vec4f(max(tint, vec3f(0.0)), 0.5 / (spread * spread));
  out.glare = vec4f(max(tint, vec3f(0.0)) * 0.045 * bright, 1.0 / reach);
  return out;
}

@fragment
fn fs_main(in: StarOut) -> @location(0) vec4f {
  let r2 = dot(in.at, in.at);
  let core = in.light.rgb * exp(-r2 * in.light.w);
  // The glare ends at three reaches, before the quad does, or a bright star shows its square.
  let skirt = in.glare.rgb * max(exp(-sqrt(r2) * in.glare.w) - exp(-3.0), 0.0);
  return vec4f(min(core + skirt, vec3f(30000.0)), 0.0);
}
