// THE GLOW ROUND THE DISC seen through a cloud (render/cloud_dome.cpp): the light its droplets or
// crystals bend a little way off the sun or the moon, worked out where it is seen from how much
// cloud is on the ray, since it comes nearly straight from the disc and so crosses all of it.
// Needs frame.wgsl.

// The 22 degree halo's peak in an ice layer, per steradian (the forward lobe is about 0.4 there).
const kHalo = 0.5;
// THE GLOW ROUND THE DISC: half of what a particle much larger than the light's wavelength takes
// out of a beam is diffracted round its edge, into a lobe a few degrees wide (the aureole), with
// coloured rings out from it where the particles are of one size (the corona: blue inside, red
// outside each). A layer's particles diffract as their radius (`glow.x`, um), over five sizes a
// share `glow.y` either side of it, which washes the outer rings out: a thin altocumulus's rings,
// an altostratus's or an ice veil's plain bright glare (the `diffraction` below).
//
// How a glow round the MOON is seen beside its disc: as the disc's brightness as seen
// (frame.wgsl's `as_seen`) times its ratio to the disc's own to this power, the law sky.wgsl's
// faint parts of the moon are seen by (never brighter than it is).
const kGlowSeen = 0.35;
// The most the sun's glow adds, against the picture's white, and the glow (against the white)
// whose colour is a share 1 - 1/e of the way to white.
const kSunGlowTop = 8.0;
// The core of a particle's glow as a Gaussian's width (rad um): a round edge's lobe's half width
// at half its peak, 0.257 wavelengths over the radius, at 0.55 um.
const kGlowCore = 0.141;
const kSunGlowWhite = 1.5;
// THE DISC DRAWN LARGER (render/view.hpp's sun_size and moon_size): a glow is a point's pattern
// spread over the disc, so off a disc drawn larger than the real one it stands off the drawn
// limb, its core filling the face. The real discs' radii, rad: the sun's, and the moon's at its
// nearest, so a disc no larger than these is the point the pattern was cut for.
const kSunDisc = 0.00465;
const kMoonDiscMost = 0.0049;

// How far past the real disc's the key light's drawn disc reaches, rad (0: drawn as it is).
fn disc_swell() -> f32 {
  if (frame.moon_light.w < 0.5) {
    return max(kSunDisc * frame.style[2].w - kSunDisc, 0.0);
  }
  return max(frame.moon_light.z - kMoonDiscMost, 0.0);
}

// The Bessel function J1 (rational fits under 8, the asymptotic form over it).
fn bessel_j1(x: f32) -> f32 {
  if (x < 8.0) {
    let y = x * x;
    let a = x * (72362614232.0 + y * (-7895059235.0 + y * (242396853.1 + y * (-2972611.439 +
            y * (15704.4826 + y * -30.16036606)))));
    let b = 144725228442.0 + y * (2300535178.0 + y * (18583304.74 + y * (99447.43394 +
            y * (376.9991397 + y))));
    return a / b;
  }
  let z = 8.0 / x;
  let y = z * z;
  let xx = x - 2.356194491;
  let a = 1.0 + y * (0.00183105 + y * (-3.516396496e-5 + y * (2.457520174e-6 + y * -2.40337019e-7)));
  let b = 0.04687499995 + y * (-2.002690873e-4 + y * (8.449199096e-6 + y * (-8.8228987e-7 +
          y * 1.05787412e-7)));
  return sqrt(0.636619772 / x) * (cos(xx) * a - z * sin(xx) * b);
}

// The diffraction lobe per steradian (it sums to one over the sphere) at `theta` rad off the
// light, red, green and blue, for particles of radius `a` um spread `spread` either side (five
// sizes): a round edge's Airy pattern, (k a)^2 / 4 pi (2 J1(k a theta) / (k a theta))^2.
fn diffraction(theta: f32, a: f32, spread: f32) -> vec3f {
  let wave = vec3f(0.61, 0.55, 0.465);
  let sizes = array<f32, 5>(1.0 - spread, 1.0 - 0.5 * spread, 1.0, 1.0 + 0.5 * spread, 1.0 + spread);
  let shares = array<f32, 5>(0.1, 0.2, 0.4, 0.2, 0.1);
  var out = vec3f(0.0);
  for (var i = 0; i < 5; i++) {
    let ka = 2.0 * PI * a * sizes[i] / wave;
    let u = max(ka * theta, vec3f(1e-4));
    let j = vec3f(bessel_j1(u.x), bessel_j1(u.y), bessel_j1(u.z));
    let airy = 2.0 * j / u;
    out += shares[i] * ka * ka / (4.0 * PI) * airy * airy;
  }
  return out;
}

// The glow round the key light as seen. Round the sun it dazzles: eased toward kSunGlowTop of the
// picture's white and whitened as it brightens, so its middle is a white glare and its rings show
// only as pastel where it is about as bright as the cloud (each channel clipped on its own would
// band a glare hundreds of times the white into rainbows). Round the moon, seen beside the disc as the
// disc is seen (kGlowSeen), so its rings show.
fn glow_seen(l: vec3f) -> vec3f {
  let lum = dot(l, kLuma);
  if (lum <= 0.0) {
    return l;
  }
  if (frame.moon_light.w < 0.5) {
    let white = 1.0 / exposure();
    let top = kSunGlowTop * white;
    let seen = top * (1.0 - exp(-lum / top));
    let hue = mix(l / lum, vec3f(1.0), 1.0 - exp(-lum / (kSunGlowWhite * white)));
    return hue * seen;
  }
  let disc = frame.moon_light.x * frame.moon_east.w * dot(key_at_eye(), kLuma);
  let seen = as_seen(disc) * pow(lum / max(disc, 1e-30), kGlowSeen);
  return l * (min(seen, lum) / lum);
}

// What the cloud of layer `i` on the ray `d`, letting `through` past, adds round the light `key`.
fn glow_round(key: vec3f, through: f32, i: i32, d: vec3f, moon: bool) -> vec3f {
  let l = cloud_layer(i);
  let to = select(frame.night_sun.xyz, frame.moon.xyz, moon);
  let theta = 2.0 * asin(min(0.5 * length(d - to), 1.0));
  if (theta > 0.5) {
    return vec3f(0.0);
  }
  // ICE bends the light 22 degrees through its hexagonal plates: a ring, red inside, blue outside.
  let off = (theta - vec3f(0.3787, 0.3840, 0.3910)) / 0.016;
  let halo = l.glow.z * kHalo * exp(-off * off);
  let tau = -log(max(through, 1e-30));
  let ring = halo * tau * through;
  if (theta > 0.3) {
    return key * ring;
  }
  let off_limb = max(theta - disc_swell(), 0.0);
  let glow = 0.5 * diffraction(off_limb, l.glow.x, l.glow.y);
  // Lit by the light the cloud bends times the ray's own transmittance: brightest through a thin
  // patch about one deep, gone behind a thick core. Through a thicker one the light is bent again
  // and again (the diffracted half of each extinction, Poisson in their count), each bend
  // widening the glow as the root of its order, and takes the disc's place: a bright smudge
  // where the sun stands.
  let tf = 0.5 * tau;
  let many = exp(-0.5 * tau) * (1.0 - exp(-tf) * (1.0 + tf));
  let s = kGlowCore / l.glow.x * sqrt(max(2.0, tf));
  let spread = many * exp(-0.5 * off_limb * off_limb / (s * s)) / (2.0 * PI * s * s);
  return key * ring + glow_seen(key * (glow * (tau * through) + spread));
}
