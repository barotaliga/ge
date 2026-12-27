// THE SKY PASS (render/sky.hpp): the sky-view table behind everything the opaque passes drew,
// the sun's disc, and at night the moon's disc and the galaxy's light. A full-screen
// triangle at the far plane (depth 0, reversed-z) tested `equal`, so only the pixels nothing
// covered are shaded. Its motion is the camera's turn alone: a direction at infinity does not
// move with the eye.
//
// THE NIGHT (render/night.hpp's numbers in `frame.moon`, `frame.night`):
// - the MOON's disc at its true size, its lit part by Lommel-Seeliger's law toward the real sun
//   over its real face (render/moon.hpp's albedo map, turned by core/moon.hpp's pole and prime
//   meridian) and the rest earthlit, the Earth's shadow on it in an eclipse, dimmed and reddened
//   by the air as the sun is, drawn as the eye adapted to it sees it (`as_seen`);
// - the GALAXY's light, a map of the whole celestial sphere (render/sky_maps.hpp) turned by the
//   sidereal angle about the pole the latitude lifts, seen as far as the sky before it is darker;
//   the STARS over it are quads of their own, drawn after this triangle (render/stars.wgsl);
// - OTHER WORLDS' MOONS (render/wgsl/moons.wgsl), drawn as the moon is, the nearer over the farther;
// all of it behind the deck's share and lost in a fog's or a fall's air.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/moons.wgsl"
#include "render/wgsl/night_sky.wgsl"

// The galaxy's light over the celestial sphere (render/sky_maps.hpp).
@group(1) @binding(0) var galaxy_map: texture_2d_array<f32>;
// The moon's albedo map (render/moon.hpp): selenographic longitude -180..180 east along u,
// latitude 90 N..90 S down v, its bytes over 255 times `frame.moon_shadow.w` the albedo against
// the near side's mean; mipmapped.
@group(1) @binding(1) var moon_map: texture_2d<f32>;
// Other worlds' moons' maps (render/moon_maps.hpp), a layer a kind: the luminance (a byte over
// kMoonMapMean the albedo against the kind's mean) and the colour over it (128 a byte of 1).
@group(1) @binding(2) var moon_maps: texture_2d_array<f32>;
@group(1) @binding(3) var moon_colours: texture_2d_array<f32>;
// This frame's cloud, lit, its transmittance in alpha (clouds.wgsl's fs_lit), or a texel that lets
// all through.
@group(1) @binding(5) var cloud_before: texture_2d<f32>;

// The sun's angular radius, rad.
const kSunRadius = 0.00465;
// The moon's colour (its dust is a little red), luminance 1.
const kMoonTint = vec3f(1.04, 0.99, 0.93);
// The moon's map's width (render/moon.hpp's kMoonMapWidth).
const kMoonMapWidth = 1024.0;
// The light the air bends into the Earth's umbra: its colour, luminance 1, and its share of full
// sunlight at the axis (render/night.cpp's kUmbraLight; ten times it at the umbra's edge).
const kUmbraTint = vec3f(2.24, 0.70, 0.36);
const kUmbraLight = 1.0e-4;
struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) uv: vec2f,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VertexOut {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u)) * 2.0 - 1.0;
  var out: VertexOut;
  out.position = vec4f(p, 0.0, 1.0);
  out.uv = vec2f(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
  return out;
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // rg: the screen motion (uv); the sky turns with the camera only
}

// THE GALAXY along celestial direction `c`, the sun's units (render/sky_maps.hpp's map: the root of
// the light): its brightest clouds several times the dark sky's own glow, its lanes none.
const kGalaxy = 22.0;
const kGalaxyFloor = 0.02;  // the map's own sky between the stars, already in the dark sky's glow
fn galaxy(c: vec3f) -> vec3f {
  let uv = vec2f(0.5 - atan2(c.y, c.x) / (2.0 * PI), 0.5 - asin(clamp(c.z, -1.0, 1.0)) / PI);
  let v = textureSampleLevel(galaxy_map, linear_clamp, uv, 0, 0.0).rgb;
  let l = max(v * v - kGalaxyFloor, vec3f(0.0));
  // Its dust's red held back: at this light the eye has little colour left.
  return mix(vec3f(dot(l, kLuma)), l, 0.75) * vec3f(1.12, 1.0, 0.9) * (kGalaxy * frame.night.x);
}

// The light a point of the moon `s` rad from the Earth's shadow's axis gets against full
// sunlight (render/night.hpp's `shadow_light`): the sun's share the Earth leaves it, white, and
// the air's red light bent into the umbra.
fn earth_shadow(s: f32) -> vec3f {
  let umbra = frame.moon_pole.w;
  let penumbra = frame.moon_prime.w;
  if (penumbra <= 0.0 || s >= penumbra) {
    return vec3f(1.0);
  }
  let t = clamp(2.0 * (s - umbra) / (penumbra - umbra) - 1.0, -1.0, 1.0);
  let sun = 1.0 - (acos(t) - t * sqrt(1.0 - t * t)) / PI;
  let red = kUmbraLight * pow(10.0, min(s, umbra) / umbra);
  return vec3f(sun) + kUmbraTint * ((1.0 - sun) * red);
}

// The moon's disc along `d`, through the air to the eye, `px` rad a pixel: its lit part toward
// the real sun by Lommel-Seeliger's law over its albedo map (read at the level the disc's size
// asks), the rest earthlit, the Earth's shadow over both.
fn moon_disc(d: vec3f, r: f32, px: f32) -> vec3f {
  let m = frame.moon.xyz;
  let rad = frame.moon_light.z;
  let c = dot(d, m);
  if (rad <= 0.0 || c < cos(rad)) {
    return vec3f(0.0);
  }
  let q = (d - m * c) / sin(rad);
  let rho2 = min(dot(q, q), 1.0);
  let mu = sqrt(1.0 - rho2);
  let n = q - m * mu;
  let mu0 = dot(n, frame.night_sun.xyz);
  let lit = select(0.0, 2.0 * mu0 / (mu0 + mu), mu0 > 0.0);
  // The face: the point's selenographic place on the map, at the level a pixel covers.
  let lat = asin(clamp(dot(n, frame.moon_pole.xyz), -1.0, 1.0));
  let lon = atan2(dot(n, frame.moon_east.xyz), dot(n, frame.moon_prime.xyz));
  let uv = vec2f(lon / (2.0 * PI) + 0.5, 0.5 - lat / PI);
  let texel = 2.0 * PI * rad / kMoonMapWidth;
  let lod = max(log2(px / max(texel, 1e-12)), 0.0);
  let albedo = textureSampleLevel(moon_map, linear_clamp, uv, lod).r * frame.moon_shadow.w;
  // A soft edge a twentieth of the radius wide against the stair of the pixels.
  let edge = 1.0 - smoothstep(0.95, 1.0, sqrt(rho2));
  let air = air_out(r, m.y);
  // The lit surface's and the earthlit part's brightness as seen, at the disc's brightest point
  // under the shadow; their shape, face and shadow as they are against it, so the seas keep
  // their contrast however bright the moon.
  let through = dot(kMoonTint * air, kLuma);
  let peak = max(frame.moon_east.w, 1e-9);
  // A faint part beside a bright one is seen as the eye sees it: its ratio to it to the power
  // 0.35 (a crescent's ashen light a twenty-fifth of its lit limb, a quarter's a thirtieth); the
  // Earth's shadow to the power 0.5, so the umbra's red stays a deep thirtieth of the penumbra.
  let sunlit = as_seen(frame.moon_light.x * peak * through);
  // Never brighter than the earthshine is on its own: in twilight the lit part's compression
  // would otherwise lift it with the sky.
  let earthlit = min(as_seen(frame.moon_light.y * through),
                     sunlit * pow(frame.moon_light.y / max(frame.moon_light.x * peak, 1e-30), 0.35));
  // The shadow's light: its brightness as seen against the peak, its colour as it is.
  let shadow = earth_shadow(length(d - frame.moon_shadow.xyz));
  let level = max(dot(shadow, kLuma), 1e-30);
  let shade = shadow / level * pow(level / peak, 0.5);
  return kMoonTint * air * ((sunlit * lit * shade + earthlit) * albedo * edge /
                            max(through, 1e-30));
}

// THE SKY'S STYLE (render/sky_style.hpp; frame_types.wgsl's `style` rows): what a world that is
// not the Earth shows over its sky. Each part is drawn only when its strength is set, so the
// Earth's sky (every strength 0) is drawn as it always was.

// How much a halo round a disc is seen: the air's scattering against the Earth's, so an airless
// sky has none.
fn air_halo() -> f32 {
  let air = frame.style[0];
  return min(dot(air.xyz, kLuma) * 0.6 + air.w * 0.25, 2.0);
}

// The second sun along `d`: its disc as bright as the sun's times its share, darkened toward the
// limb, and a halo round it in the air, all through the air to the eye.
fn second_sun(d: vec3f) -> vec3f {
  let s = frame.style[3];
  let look = frame.style[4];
  let r = kSunRadius * look.w;
  let ang = acos(clamp(dot(d, s.xyz), -1.0, 1.0));
  let sun = frame.night_sun.w * frame.weather.x * s.w;
  var light = sun * (0.5 * exp(-ang / (6.0 * r)) + 0.06 * exp(-ang / 0.3)) * air_halo();
  if (ang < r) {
    let x = ang / r;
    let limb = 1.0 - 0.6 * (1.0 - sqrt(max(1.0 - x * x, 0.0)));
    light += sun / (PI * kSunRadius * kSunRadius) * limb;
  }
  let through = air_out(radius_at(frame.eye.y), s.y);
  return look.xyz * through * light;
}

// THE NEBULA along celestial direction `c`: glowing gas in two tints, at its brightest a few times
// its strength times the sunlit snow's white. A field bent twice by itself, so it curls and shears
// as gas pushed by young stars does; bright along its FRONTS, the thin sheets seen edge on; white
// at its hearts; with cold dust in front, which is what gives a real one its shape.
fn nebula_field(p: vec3f) -> f32 {
  return mottle(p) * 0.5 + mottle(p * 2.13 + 1.7) * 0.27 + mottle(p * 4.41 + 4.1) * 0.15 +
         mottle(p * 9.3 + 7.3) * 0.08;
}

fn nebula(c: vec3f) -> vec3f {
  let a = frame.style[7];
  let q = c * (0.15 / max(frame.style[8].w, 0.05));
  let w1 = vec3f(mottle(q * 0.9 + 3.1), mottle(q * 0.9 + 8.7), mottle(q * 0.9 + 5.3)) - 0.5;
  let w2 = vec3f(mottle(q * 2.6 + w1 * 0.4 + 1.3), mottle(q * 2.6 + w1 * 0.4 + 6.1), 0.5) - 0.5;
  let p = q + w1 * 0.13 + w2 * 0.025;
  let where_ = smoothstep(0.36, 0.72, mottle(q * 0.55 + 2.2) * 0.7 + 0.3 * mottle(q * 1.3 + 9.1));
  let gas = nebula_field(p * 1.6);
  let fold = nebula_field(p * 3.1 + 11.0);
  let front = pow(1.0 - min(abs(fold - 0.5) * 4.5, 1.0), 2.5);
  let dust = smoothstep(0.46, 0.7, nebula_field(p * 2.6 + 21.0));
  let body = smoothstep(0.35, 0.75, gas);
  let glow = where_ * (1.0 * body * body + 0.7 * front * body + 0.12) * (1.0 - 0.88 * dust);
  let hot = smoothstep(0.55, 1.2, glow);
  let tint = mix(mix(a.xyz, frame.style[8].xyz, smoothstep(0.32, 0.68, 0.5 * gas + 0.5 * w1.x + 0.25)),
                 vec3f(1.0, 0.93, 0.85), 0.7 * hot);
  return tint * (a.w * 2.2 * white_luminance() * glow);
}

// THE GLOW FROM BELOW along `d`: strongest at and under the horizon (its strength times the snow's
// white there), fading by its height.
fn glow_below(d: vec3f) -> vec3f {
  let g = frame.style[9];
  return g.xyz * (white_luminance() * exp(-max(d.y, 0.0) / max(g.w, 1e-3)));
}

// How far the air's glow round a flash is taken along the ray, and how high over the eye a
// deck's base lit by a flash is taken, m.
const kFlashReach = 40000.0;
const kDeckOver = 1500.0;

// What a cloud must let through for the sky behind it to be worked out: under it even the sun's disc,
// some hundred times the white, is a ten-thousandth of it.
const kHidden = 1e-6;

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let d = view_ray(frame, in.uv);
  let px = max(length(dpdx(d)), length(dpdy(d)));
  // BEHIND A CLOUD that lets nothing through nothing is worked out: `clouds` lays the same four
  // texels over this pixel, and what is under them is multiplied by nothing.
  let through = textureGather(3, cloud_before, linear_clamp, in.uv);
  if (all(through <= vec4f(kHidden))) {
    var hidden_out: FragmentOut;
    hidden_out.colour = vec4f(0.0, 0.0, 0.0, 1.0);
    hidden_out.motion = vec4f(screen_motion(frame, vec4f(d, 0.0), in.position.xy), 0.0, 0.0);
    return hidden_out;
  }
  // Under the horizon while there is a reach, the horizon's sky (frame.wgsl's `mist_dir`), as where the
  // sky has no horizon at all.
  let h = mist_dir(sky_dir(d));
  var colour = sky_luminance(h);
  // The shafts: the cloud's shadow across the air in front of the sky, strongest toward the sun
  // where the air scatters most of what it scatters forward.
  let toward = pow(max(dot(h, frame.sun.xyz), 0.0), 4.0);
  colour *= mix(1.0, shafts(in.uv, kShaftReach), kShaftShare * mix(0.4, 1.0, toward) * (1.0 - frame.weather.y));
  // The disc: the sun's light over its solid angle, darkened toward the limb, and only where
  // the planet does not hide it; behind a deck it is lost in the deck's grey. It is the real
  // sun's, whichever light is the key.
  let sun_r = kSunRadius * frame.style[2].w;
  // Near the horizon the air lifts the disc's foot more than its head: it is flatter than round, by
  // a sixth at the horizon itself.
  let sun_y = frame.night_sun.y;
  let squat = 1.0 - select(0.17 * exp(-max(sun_y, 0.0) / 0.025), 0.0, floating());
  let apart = d - frame.night_sun.xyz;
  let x = length(vec3f(apart.x, apart.y / squat, apart.z)) / sun_r;
  if (x < 1.0 && dot(d, frame.night_sun.xyz) > 0.0) {
    let limb = 1.0 - 0.6 * (1.0 - sqrt(max(1.0 - x * x, 0.0)));
    // Through the air of each height of it, so its foot is redder than its head.
    let through = transmittance_to_top(transmittance_lut, linear_clamp, radius_at(frame.eye.y),
                                       max(sun_y + (d.y - sun_y) * 1.5, 0.0));
    let disc = frame.style[2].xyz * (frame.night_sun.w * frame.weather.x / (PI * sun_r * sun_r)) *
               through * limb;
    // As an eye sees it: high it is too bright to look into; low, a disc with an edge and a colour
    // over a sky it outshines a few times, not a white blot.
    let top = white_luminance() * mix(14.0, 400.0, select(smoothstep(0.02, 0.3, sun_y), 1.0, floating()));
    let l = max(dot(disc, kLuma), 1e-20);
    // The Earth's own edge hides what of it has set, where no land is drawn to do it.
    let eye_r = radius_at(frame.eye.y);
    let dip = -sqrt(max(1.0 - (kGroundRadius / eye_r) * (kGroundRadius / eye_r), 0.0));
    let above = select(smoothstep(dip - 0.5 * px, dip + 0.5 * px, d.y), 1.0, floating());
    let edge = 1.0 - smoothstep(0.97, 1.0, x);
    colour += disc * (min(top * (1.0 - exp(-l / top)), l) / l * edge * above * (1.0 - frame.weather.y));
  }
  // THE SKY'S STYLE: the second sun, the nebula and the stars by day, the planet over them, the
  // glow from below; behind the deck's share and lost in a fog's or a fall's air as the night is.
  let open = (1.0 - frame.weather.y) * exp(-frame.weather.z * 10000.0);
  if (frame.style[3].w > 0.0) {
    colour += second_sun(d) * (1.0 - frame.weather.y);
  }
  var hidden = 0.0;
  if (frame.style[5].w > 0.0) {
    let pl = planet(d);
    hidden = pl.w * (1.0 - frame.weather.y);
    // Not as the air would have it (its light in front of the ball is all there is of the sky
    // there) but as a world's sky is drawn: the ball and the ring stand out of it, dimming half
    // of the sky behind them.
    colour = colour * (1.0 - kPlanetDims * hidden) + pl.rgb * (1.0 - frame.weather.y);
  }
  if (frame.style[7].w > 0.0 && sky_reaches(d, -0.02) && open > 0.0) {
    let air = air_out(kGroundRadius + max(frame.eye.w, 0.0), d.y);
    colour += nebula(celestial(d)) * air * open * (1.0 - hidden);
  }
  if (frame.style[9].w > 0.0 && dot(frame.style[9].xyz, vec3f(1.0)) > 0.0) {
    colour += glow_below(d) * (1.0 - 0.6 * frame.weather.y);
  }
  // THE LIGHTNING (render/wgsl/flash.wgsl): the air's glow along the ray, and a deck's base lit
  // from inside, taken 1500 m over the eye (its light off a base of albedo 0.8, out to 40 km).
  if (flash_count() > 0) {
    colour += flash_air(d, kFlashReach);
    if (frame.weather.y > 0.0 && d.y > 0.0) {
      let q = frame.eye.xyz + d * min(kDeckOver / max(d.y, 1e-3), kFlashReach);
      colour += frame.weather.y * 0.8 / PI * flash_light(q, 0.0);
    }
  }
  // THE NIGHT: behind the deck's share, lost in a fog's or a fall's air, under the horizon none
  // but where there is no horizon.
  let clear = (1.0 - frame.weather.y) * exp(-frame.weather.z * 10000.0);
  if (frame.night.x > 0.0 && clear > 0.0 && sky_reaches(d, -0.02)) {
    let r = kGroundRadius + max(frame.eye.w, 0.0);
    let air = air_out(r, d.y);
    let cel = celestial(d);
    // The disc hides the stars behind it; the post pass leaves its colour to the cones, so the
    // sky in front of it is given to the rods here (frame.wgsl's night_vision).
    let cover = on_moon(d);
    colour += galaxy(cel) * air * clear * (1.0 - max(cover, hidden));
    // Other worlds' moons as the moon is: the stars behind them hidden (`cover`), the air's light
    // in front of them kept.
    colour = mix(colour, rods(colour), cover) +
             (moon_disc(d, r, px) + other_moons(d, r, px).rgb) * clear / sky_lift();
  } else {
    let r = kGroundRadius + max(frame.eye.w, 0.0);
    if (frame.moon_light.z > 0.0) {
      colour += moon_disc(d, r, px) * (1.0 - frame.weather.y) / sky_lift();
    }
    // Other worlds' moons by day, pale in the blue as the moon is.
    colour += other_moons(d, r, px).rgb * (1.0 - frame.weather.y);
  }
  // Seen through the fog's or the fall's veil, the sea of fog in the valleys, and the fog in areas
  // in front of it all.
  colour = local_fog(valley_fog(veil_sky(h, colour), in.uv, 1e30), in.uv, 1e30);
  // A LIGHTNING FLASH (frame.wet.w): the storm's cloud lit from within, a cool white brightest
  // overhead, over whatever the sky was.
  if (frame.wet.w > 0.0) {
    colour += vec3f(0.85, 0.9, 1.0) * white_luminance() * frame.wet.w * mix(0.6, 1.4, max(d.y, 0.0));
  }
  var out: FragmentOut;
  out.colour = vec4f(min(colour, vec3f(60000.0)), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(d, 0.0), in.position.xy), 0.0, 0.0);
  return out;
}
