// THE PARTICLES DRAWN (render/particles.hpp): one quad a slot, instanced. A live particle is a
// streak along its motion over `streak` s, at least `size` long and `size` wide, laid in the plane
// facing the eye; a dead one folds to a point off the screen. A PUFF (one that spreads: smoke,
// mist, dust) is never streaked and never takes the pool's shape: a round billow torn at its rim by
// its own noise, turning slowly (`puff_cover`), so no edge of its quad ever shows. Lit as the instances are (the sun
// past the ground's horizon and the shadow maps, the sky, the lamps) with a forward lobe toward the
// sun and each lamp,
// hazed, faded in and out over its life, thinned by its length, and softened against the depth
// behind it; a glowing one adds its blackbody light at the heat it has cooled to. Premultiplied over
// the picture; the motion target's reactive channel only.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/terrain_common.wgsl"
#include "render/wgsl/sun_shadow.wgsl"
#include "render/wgsl/particle_types.wgsl"
#include "render/wgsl/blackbody.wgsl"
#include "render/wgsl/gas_lights.wgsl"

@group(1) @binding(0) var<uniform> ground: TerrainParams;
@group(1) @binding(1) var horizon0: texture_2d<f32>;
@group(1) @binding(2) var horizon1: texture_2d<f32>;

@group(2) @binding(0) var<uniform> pp: ParticleParams;
@group(2) @binding(1) var<storage, read> slots: array<Particle>;
@group(2) @binding(2) var scene_depth: texture_depth_2d;

@group(3) @binding(0) var<uniform> shadow: SunShadow;
@group(3) @binding(1) var shadow_maps: texture_depth_2d_array;
@group(3) @binding(2) var shadow_cmp: sampler_comparison;

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) quad: vec2f,                    // -1..1 along the streak, -1..1 across it
  @location(1) rel: vec3f,                     // camera-relative, m
  @location(2) @interpolate(flat) look: vec4f, // albedo, opacity at this age, thinning, size
  // Its glow's light now (glow_light; 0 cold); w: 1 when it shines by its own light alone.
  @location(3) @interpolate(flat) hot: vec4f,
  @location(4) @interpolate(flat) tint: vec3f,  // the colour its albedo reflects
  // One light for the whole quad, so no pixel works it out: a shining speck's own, else the sky's
  // from above.
  @location(5) @interpolate(flat) even: vec3f,
  @location(6) @interpolate(flat) glow: f32,    // its soft glow's share (Particle::glow)
  // A PUFF of smoke (Particle::grow at least kPuffGrow): x 1, y its turn now (radians), zw its own
  // place in the billows' noise. x 0: a speck, drawn in the pool's shape.
  @location(7) @interpolate(flat) puff: vec4f,
  @location(8) gas: vec3f,  // what this frame's flashes light a puff with, brighter toward them
}

// A particle that spreads at least this fast, m/s, is a PUFF (smoke, mist, steam, dust): drawn
// as a billow (`puff_cover`), never in the pool's shape nor streaked. Slower (a speck marked to be
// lit by the room) keeps the pool's shape.
const kPuffGrow = 0.01;
const kSparkMost = 0.006;  // a spark's thickness, a share of its distance
const kFaintest = 0.002;  // a pixel holding less of a particle than this is left alone
const kLeastPixels = 1.25;  // the narrowest a grain is drawn, render pixels

const kCorners = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                                 vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> VertexOut {
  var out: VertexOut;
  let p = slots[iid];
  if (p.age >= p.life || p.age < 0.0) {
    out.position = vec4f(2.0, 2.0, 2.0, 1.0);
    return out;
  }
  let c = kCorners[vid];
  // A puff spreads as it ages, thinning as it grows (by its width: a puff is deeper as it spreads).
  let grown = p.size + p.grow * p.age;
  let spread = p.size / max(grown, 1e-4);
  // A PUFF (spreading at kPuffGrow or more): its quad a little wider than the puff, which is gone
  // well inside its rim.
  let puffed = p.grow >= kPuffGrow;
  let rel = p.p - frame.eye.xyz;
  let to_eye = -normalize(rel);
  // A grain finer than kLeastPixels on the screen (a fine drop of spray far off) is drawn that
  // wide and fainter by the share of it the pixel holds, so it neither flickers in and out
  // between pixels nor vanishes. Fainter by its width's share, not its area's: a grain streaked
  // by its motion keeps its length, so its width alone is what the pixel spreads.
  let side0 = cross(vec3f(0.0, 1.0, 0.0), to_eye);
  let c0 = frame.view_proj * vec4f(rel, 1.0);
  let c1 = frame.view_proj * vec4f(rel + side0 / max(length(side0), 1e-4), 1.0);
  let px_per_m = length((c1.xy / c1.w - c0.xy / c0.w) * frame.size.xy * 0.5);
  // A glowing spark is a thread of light: past the eye it is never thicker than a thread, or a blast
  // close by throws glowing sausages.
  let wide = grown * select(1.0, 1.3, puffed);
  let natural = select(wide, min(wide, length(rel) * kSparkMost), p.kelvin > 0.0 && !puffed);
  let least = kLeastPixels / max(px_per_m, 1e-4);
  let size = select(max(natural, least), natural, puffed || c0.w <= 0.0);
  let coverage = natural / size;
  // The streak: the motion over the shutter, laid flat in the plane facing the eye.
  // A puff of smoke is never streaked: it is a billow, not a mark of its motion.
  let motion = p.v * select(p.streak, 0.0, puffed);
  let flat_motion = motion - dot(motion, to_eye) * to_eye;
  let len = length(flat_motion);
  var along = vec3f(0.0);
  if (len > size) {
    along = flat_motion / len;
  } else {
    // Too slow to streak: a round speck, its along any line in the plane.
    let side = cross(vec3f(0.0, 1.0, 0.0), to_eye);
    along = side / max(length(side), 1e-4);
  }
  let across = normalize(cross(to_eye, along));
  let half_len = max(len, size) * 0.5;
  // The streak trails behind the particle: its head where it is now.
  let centre = rel - flat_motion * 0.5 * select(0.0, 1.0, len > size);
  let corner = centre + along * (c.x * half_len) + across * (c.y * size * 0.5);
  out.position = frame.view_proj * vec4f(corner, 1.0);
  out.quad = c;
  out.rel = corner;
  let t = p.age / max(p.life, 1e-4);
  let fade = smoothstep(0.0, 0.1, t) * (1.0 - smoothstep(0.66, 1.0, t));
  // A streak spreads the same grain over its length: thinner the longer it is.
  let thin = size / max(len, size);
  // Too faint for any pixel to keep (fs_main's kFaintest, a cover is at most 1): no quad at all.
  if (p.opacity * fade * spread * coverage * thin <= kFaintest) {
    out.position = vec4f(2.0, 2.0, 2.0, 1.0);
    return out;
  }
  out.look = vec4f(p.albedo, p.opacity * fade * spread * coverage, thin, size);
  out.puff = vec4f(0.0);
  if (puffed) {
    // Its own turn and place in the noise from its slot; it turns slowly as it spreads, one way or
    // the other.
    let h = puff_hash(iid);
    let spin = (h.z - 0.5) * 1.2;
    out.puff = vec4f(1.0, h.x * 6.2831853 + spin * p.age, h.y * 97.0, h.z * 61.0);
  }
  out.tint = p.tint;
  out.glow = clamp(p.glow, 0.0, 1.0);
  out.hot = vec4f(0.0);
  var shine = vec3f(0.0);
  if (p.kelvin > 0.0) {
    out.hot = vec4f(glow_light(kBlackbodyLoK + (p.kelvin - kBlackbodyLoK) *
                               exp(-p.age / max(p.cool_s, 1e-3))), 0.0);
  } else if (p.kelvin < 0.0) {
    // Shining: its tint drifting to its albedo's grey.
    let k = select(1.0, exp(-p.age / p.cool_s), p.cool_s > 0.0);
    shine = mix(vec3f(p.albedo), p.tint, k) * -p.kelvin;
  }
  // A SHINING speck (a classic palette speck, an ember) has no albedo: the sun, the sky and the
  // lamps add nothing to it, so fs_main works none of them out for it (the same light, bit for bit).
  if (any(shine > vec3f(0.0))) {
    out.hot.w = 1.0;
    out.even = shine * white_luminance();
  } else {
    out.even = sky_irradiance(vec3f(0.0, 1.0, 0.0));
  }
  out.gas = vec3f(0.0);
  if (puffed && pp.glow.y > 0.0) {
    // The light at its middle and how it changes across it, laid flat over the quad.
    let mid = centre + frame.eye.xyz;
    let ax = along * (0.5 * half_len);
    let ay = across * (0.25 * size);
    let l = flashes_on(mid, size);
    let gx = flashes_on(mid + ax, size) - flashes_on(mid - ax, size);
    let gy = flashes_on(mid + ay, size) - flashes_on(mid - ay, size);
    let white = select(vec3f(p.albedo) * p.tint, p.tint, p.kelvin < 0.0);
    out.gas = max(l + c.x * gx + c.y * gy, vec3f(0.0)) * white * white_luminance();
  }
  return out;
}

// This frame's flashes on a puff `wide` m across, at `at` (world m), whites.
fn flashes_on(at: vec3f, wide: f32) -> vec3f {
  var sum = vec3f(0.0);
  for (var k = 0u; k < u32(pp.glow.y); k++) {
    sum += gas_light(at, wide, pp.lights[2u * k], pp.lights[2u * k + 1u]);
  }
  return sum;
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // b only: the reactive mask
}

// A glowing particle's own light at `kelvin`, in the frame's units (pre-exposed sun units), never
// brighter on the screen than kGlowKeys times the white the eye is adapted to: by day a spark is
// as hot as it is, but in a dark room at night the eye, opened to the dark, would see every spark
// swell into a blinding ball through the bloom.
const kGlowKeys = 4.0;
fn glow_light(kelvin: f32) -> vec3f {
  let x = blackbody_coord(kelvin);
  let i = u32(x);
  let lo = pp.table[i];
  let hi = pp.table[min(i + 1u, kBlackbodyRows - 1u)];
  let c = blackbody_mix(lo, hi, x - f32(i), 1.0) * pp.glow.x * frame.world.y / kSunLux;
  let top = kGlowKeys / max(exposure(), 1e-20);
  return c * min(1.0, top / max(dot(c, kLuma), 1e-20));
}

// Henyey–Greenstein, normalised to 1 over the sphere times 4 pi: light scattered by cos `c`
// between the ray to the eye's continuation and the sun.
fn forward_lobe(c: f32, g: f32) -> f32 {
  let d = 1.0 + g * g - 2.0 * g * c;
  return (1.0 - g * g) / (d * sqrt(d));
}

// How much of the particle covers `q` on its quad (-1..1 each way) in its shape (ParticleShape):
// the soft stadium, full on its axis and gone at its rim, round at its ends; the soft dot, falling
// straight to nothing at 15/16 of the way out; the square, the middle 5/8 at 60 %; the sharp dot,
// 60 % out to 13/16, its rim falling four times as steeply.
fn shape_cover(q: vec2f, thin: f32) -> f32 {
  let r = length(q);
  switch (pp.info.y) {
    case 1u: {
      return clamp(1.0 - r / 0.9375, 0.0, 1.0);
    }
    case 2u: {
      return select(0.0, 0.6, max(abs(q.x), abs(q.y)) <= 0.625);
    }
    case 3u: {
      return clamp(4.0 * (0.9375 - r) / 0.9375, 0.0, 0.6);
    }
    default: {
      // A stadium: the distance, in half widths, from the line down its middle, so a speck too
      // slow to streak is a round dot and a streak has round ends; never a square's corners.
      let w = 1.0 / max(thin, 1e-3);
      let d = length(vec2f(max(abs(q.x) * w - (w - 1.0), 0.0), q.y));
      return clamp(1.0 - d * d, 0.0, 1.0);
    }
  }
}

// A slot's three numbers in 0..1 (a puff's turn and its place in the noise).
fn puff_hash(i: u32) -> vec3f {
  var x = i * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
  let a = (x >> 22u) ^ x;
  let b = a * 1664525u + 1013904223u;
  let c = b * 1664525u + 1013904223u;
  return vec3f(f32(a & 0xffffu), f32(b & 0xffffu), f32(c & 0xffffu)) / 65535.0;
}

fn puff_lattice(p: vec2i) -> f32 {
  var x = (u32(p.x) * 1597334677u) ^ (u32(p.y) * 3812015801u);
  x = (x ^ (x >> 16u)) * 2246822519u;
  x = x ^ (x >> 13u);
  return f32(x & 0xffffu) / 65535.0;
}

// Smooth value noise, 0..1.
fn puff_noise(p: vec2f) -> f32 {
  let i = vec2i(floor(p));
  let f = fract(p);
  let u = f * f * (3.0 - 2.0 * f);
  let a = puff_lattice(i);
  let b = puff_lattice(i + vec2i(1, 0));
  let c = puff_lattice(i + vec2i(0, 1));
  let d = puff_lattice(i + vec2i(1, 1));
  return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

// A PUFF OF SMOKE's cover and shade at `q` on its quad: no edge of the quad anywhere in it. Round
// at heart, its rim torn by billows (three octaves of noise at its own place, turned with it), thick
// in its lumps and thin between them, and gone well inside the quad, so overlapping puffs build a
// ragged, lumpy cloud and never a straight-edged band. y: the light on it, its lumps' tops lit and
// the hollows between them in their shade.
fn puff_cover(q: vec2f, puff: vec4f) -> vec2f {
  let cs = vec2f(cos(puff.y), sin(puff.y));
  let w = vec2f(q.x * cs.x - q.y * cs.y, q.x * cs.y + q.y * cs.x);
  let o = puff.zw;
  let n = 0.5 * puff_noise(w * 1.7 + o) + 0.3 * puff_noise(w * 3.6 + o * 1.3) +
          0.2 * puff_noise(w * 7.5 + o * 0.7);
  let r = length(q);
  let edge = r + (0.5 - n) * 0.7;
  let body = 1.0 - smoothstep(0.25, 0.85, edge);
  let lump = smoothstep(0.2, 0.8, n);
  let cover = body * (0.45 + 0.55 * lump) * (1.0 - smoothstep(0.8, 1.0, r));
  return vec2f(cover, 0.7 + 0.5 * lump);
}

// A soft glow's cover: round (an ellipse along a streak), full only at its middle, falling as the
// square of the way out to nothing at the rim.
fn glow_cover(q: vec2f) -> f32 {
  let f = clamp(1.0 - length(q), 0.0, 1.0);
  return f * f;
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let puffed = in.puff.x > 0.5;
  // A puff is gone at its rim whatever its noise: the quad's corners read none.
  if (puffed && dot(in.quad, in.quad) >= 1.0) {
    discard;
  }
  var a = in.look.y * in.look.z;
  // Softened where it nears what is behind it.
  let d = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  let behind = pp.step.y / max(d, 1e-7);
  let here = pp.step.y / max(in.position.z, 1e-7);
  let soft = clamp((behind - here) / max(pp.step.z, 1e-3), 0.0, 1.0);
  if (a * soft <= kFaintest) {
    discard;
  }
  var cover = 0.0;
  var shade = 1.0;
  if (puffed) {
    let pc = puff_cover(in.quad, in.puff);
    cover = pc.x;
    shade = pc.y;
  } else {
    cover = mix(shape_cover(in.quad, in.look.z), glow_cover(in.quad), in.glow);
  }
  a = a * cover * soft;
  if (a <= kFaintest) {
    discard;
  }
  let shining = in.hot.w > 0.5;
  var c = in.even;
  if (!shining) {
    c = vec3f(0.0);
    let y = in.rel.y + frame.eye.y;
    let xz = in.rel.xz + frame.eye.xz;
    let to_eye = -normalize(in.rel);
    // With no sun (indoors, a map without one) its shadows are not looked up.
    let sun = sun_light(y, xz);
    var lit = 0.0;
    if (any(sun > vec3f(0.0))) {
      lit = ground_shadow(ground, horizon0, horizon1, linear_clamp, frame.sun.xyz, xz) *
            sun_shadow(shadow, shadow_maps, shadow_cmp, in.rel, to_eye, in.position.xy,
                       frame.time.y);
    }
    // Snow scatters most of the light forward: spray between the eye and a low sun is silver. A
    // cloud of grains is lit through, not on one face: the sun's whole light round the lobe, as
    // bright as the snow it came off facing the sun.
    let lobe = mix(1.0, forward_lobe(dot(-to_eye, frame.sun.xyz), 0.6), 0.6);
    let albedo = in.look.x * in.tint * shade;
    c += albedo / PI * (sun * lit * lobe + in.even);
    // The lamps lit through the cloud the same way: a headlamp's beam in the spray, a floodlight's
    // haloed by the snow thrown under it.
    c += albedo / PI * lamps_through(in.rel, -to_eye, in.position.xyz, 0.6, 0.6);
  }
  c += in.hot.rgb + in.gas * shade;
  let hazed = haze(c, in.position.xy * frame.size.zw, length(in.rel));
  var out: FragmentOut;
  // Added to what is behind (ParticleSettings::additive): the light alone, nothing hidden.
  // A soft glow's light added in its share.
  out.colour = vec4f(hazed * a, select(a * (1.0 - in.glow), 0.0, pp.info.z != 0u));
  out.motion = vec4f(0.0, 0.0, a, 0.0);
  return out;
}
