// THE EXPLOSIONS DRAWN (render/explosions.hpp): one quad round each staged blast's ball on the
// screen (the whole screen when the eye is inside it); a pixel's ray cut by the ball and by the
// scene's depth and marched front to back through hot gas that glows by its temperature and
// smoke that the sun, the sky and the fire light, each through the smoke between it and the
// point (a short march toward the key light and one read toward the core): the lit side bright,
// the far side and the underside in its own shade. A muzzle's flame is the same ball stretched
// along the barrel and carved into prongs round it, and too thin to hide anything: it only adds
// its light (`flame`). Premultiplied over the picture; the motion target's reactive channel only.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/blackbody.wgsl"

struct Blast {
  centre: vec4f,  // camera-relative, m; the fireball's radius
  state: vec4f,   // the core's temperature, K; the fire share; the smoke; the age, s
  look: vec4f,    // the noise's offset; the bound's radius, m
  more: vec4f,    // 1 when the eye is inside the bound; the prongs' depth; the glow;
                  // the fire's own colour, seven bits each (0: the heat's)
  shape: vec4f,   // the look's billows; fray; the noise's tiles per radius; roll, radii/s
  soot: vec4f,    // the smoke's single-scattering albedo times its tint; 1: a thin flame, no smoke
  axis: vec4f,    // the stretch's axis (unit); the stretch (1: a ball)
  side: vec4f,    // the first prong's way (unit, square to the axis); the prongs (0: none)
  light: vec4f,   // the local light on it, whites; the share of the sun and the sky reaching it
  burn: vec4f,    // the pull upward, 0..1; the fire's light on its smoke; the ring's turn, rad; 1: fire
}

struct ExplosionParams {
  info: vec4f,  // the near plane, m; the steps; the table's last row's luminance, cd/m^2; the
                // render's pixels to one of the march's
  table: array<vec4f, 64>,
}

@group(1) @binding(0) var<uniform> xp: ExplosionParams;
@group(1) @binding(1) var<storage, read> blasts: array<Blast>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;

override kSteps: u32 = 10u;

// How thick the gas is: a full ball is about 2 kExtinction optical depths across. The fray's
// noise is kFine times finer than the billows'.
const kExtinction = 4.0;
const kFine = 3.0;
// How sharply the gas's edge rises from clear air to full density: the billows read as crisp
// lobes rather than a soft blur.
const kEdge = 4.0;

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) @interpolate(flat) blast: u32,
  // The light its smoke gets, one for the whole ball, so no pixel looks up the sun and the sky.
  @location(1) @interpolate(flat) sun_in: vec3f,
  @location(2) @interpolate(flat) sky_in: vec3f,
  @location(3) @interpolate(flat) fire_in: vec3f,
  @location(4) @interpolate(flat) fire_dimmed: f32,
  @location(5) @interpolate(flat) white: f32,  // the light the screen shows as white
}

const kCorners = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                                 vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> VertexOut {
  var out: VertexOut;
  out.blast = iid;
  let b = blasts[iid];
  // The light the smoke gets: the sun at the ball's height, the sky's from above, the fire's
  // from inside it (the core's glow, by how much still burns).
  // As far as the open sky reaches it, and the room's own light (in whites: a white surface's
  // luminance, so its irradiance is pi times it).
  let world_c = b.centre.xyz + frame.eye.xyz;
  out.sun_in = sun_light(world_c.y, world_c.xz) * b.light.w;
  out.sky_in = sky_irradiance(vec3f(0.0, 1.0, 0.0)) * b.light.w +
               b.light.rgb * (PI * white_luminance());
  out.white = kWhiteKey / max(exposure(), 1e-20);
  out.fire_dimmed = fire_dimmed(out.white);
  out.fire_in = fire_dyed(fire_light(mix(kBlackbodyLoK, b.state.x, 0.7), out.fire_dimmed),
                          dye_of(b), 0.5);
  out.fire_in = fire_shown(out.fire_in, out.white * kSmokeWhites) * b.burn.y *
                min(4.0 * b.state.y, 1.0);
  let c = kCorners[vid];
  if (b.more.x > 0.5) {
    out.position = vec4f(c, 0.5, 1.0);
    return out;
  }
  let centre = b.centre.xyz;
  let d = length(centre);
  let to_eye = -centre / d;
  var side = cross(vec3f(0.0, 1.0, 0.0), to_eye);
  if (dot(side, side) < 1e-6) {
    side = cross(vec3f(1.0, 0.0, 0.0), to_eye);
  }
  side = normalize(side);
  let up = cross(to_eye, side);
  // The cone from the eye that just holds the ball, cut at its centre.
  let r = b.look.w;
  let half = r * d / sqrt(max(d * d - r * r, 1e-6));
  out.position = frame.view_proj * vec4f(centre + (side * c.x + up * c.y) * half, 1.0);
  return out;
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // b only: the reactive mask
}

// A per-pixel offset in 0..1 that differs frame to frame (interleaved gradient noise).
fn jitter(px: vec2f) -> f32 {
  let p = px + vec2f(5.588238, 5.588238) * f32(u32(frame.time.y) % 64u);
  return fract(52.9829189 * fract(dot(p, vec2f(0.06711056, 0.00583715))));
}

// The light of gas at `kelvin`, in the frame's units, never brighter on the screen than the same gas
// by day: an eye opened to the dark would see the whole ball clip to white and the bloom spread it
// over the picture. Its temperatures keep their colours and their steps, since all dim alike.
const kFireDayCd = 25000.0;  // a white face's luminance on a clear day, cd/m^2
// `dimmed` is `fire_dimmed`'s answer: one for the frame, so the vertices work it out.
fn fire_dimmed(white: f32) -> f32 {
  return min(1.0, white / (kFireDayCd * frame.world.y / kSunLux));
}
fn fire_light(kelvin: f32, dimmed: f32) -> vec3f {
  let x = blackbody_coord(kelvin);
  let i = u32(x);
  let lo = xp.table[i];
  let hi = xp.table[min(i + 1u, kBlackbodyRows - 1u)];
  return blackbody_mix(lo, hi, x - f32(i), 1.0) * xp.info.z * (frame.world.y / kSunLux) * dimmed;
}

// The fire's light in its own colour, when it has one: as bright as the heat's, whiter as it is
// hotter.
fn fire_dyed(light: vec3f, dye: vec3f, heat: f32) -> vec3f {
  if (dye.r + dye.g + dye.b <= 0.0) {
    return light;
  }
  let own = mix(dye, vec3f(1.0), 0.45 * heat * heat * heat);
  let luma = vec3f(0.2126, 0.7152, 0.0722);
  return own * (dot(light, luma) / max(dot(own, luma), 0.25));
}
fn dye_of(b: Blast) -> vec3f {
  let bits = u32(b.more.w);
  return vec3f(vec3u(bits, bits >> 7u, bits >> 14u) & vec3u(127u)) / 127.0;
}

// A vector with its part along `axis` shrunk by `stretch`.
fn squeeze(v: vec3f, axis: vec3f, stretch: f32) -> vec3f {
  let along = dot(v, axis);
  return v - along * axis + axis * (along / stretch);
}

// The gas at `q` (radii from the centre): the ball's edge carved into billows (the cells' tops
// bulge, the fbm frays them), squeezed along the axis by the stretch (a flame's length over its
// width; 1 for a ball) and cut into prongs round it. `fine` adds the fray's finer read; a shadow's
// reads take the billows alone.
struct Gas {
  shape: f32,  // over 0 inside the gas
  r: f32,      // the squeezed distance from the centre, radii
  along: f32,  // along the axis, radii
  n: f32,      // the billows' noise
  m: f32,      // the fray's noise
}

// The noise's grain runs square to its axes and a ball cut by it square on comes out as a box, so a
// fire reads it turned off all three.
const kTilt = mat3x3f(vec3f(0.36, 0.48, -0.8), vec3f(-0.8, 0.6, 0.0), vec3f(0.48, 0.64, 0.6));

// THE RING: a fireball turns over like a smoke ring, up through its heart and down its sides. The
// noise at `qs` is read where that gas was before the ring turned it by `turn` (most on the ring,
// half a radius out, and less away from it).
fn turned(qs: vec3f, across: vec3f, along: f32, axis: vec3f, turn: f32) -> vec3f {
  if (turn == 0.0) {
    return qs;
  }
  let rho = length(across);
  let d = vec2f(rho - 0.55, along);
  // None on the axis itself, where there is no way out to turn toward.
  let a = turn * exp(-2.5 * dot(d, d)) * min(3.0 * rho, 1.0);
  let s = sin(a);
  let c = cos(a);
  let out = max(0.55 + c * d.x - s * d.y, 0.0);
  return across * (out / max(rho, 1e-3)) + axis * (s * d.x + c * d.y);
}

// How much fuel the gas at `g` has, about 0..1: it burns while that is over the front, which climbs
// as the share alight falls. The noise deals it, the ball's depth and (for a fire pulled upward)
// its height add to it, so the skin goes out first and the top last.
fn fuel_of(b: Blast, g: Gas, stretch: f32) -> f32 {
  return 0.4 + 2.0 * (g.n - 0.5) + 1.2 * (g.m - 0.5) + 0.35 * clamp(g.shape, 0.0, 1.0) +
         0.3 * b.burn.x * g.along / stretch;
}
// What the smoke beside a flame gives back of its light past its own albedo: soot glowing hot in it
// and the light bounced on from puff to puff.
const kFireDeep = 0.16;
const kFrontSoft = 0.1;   // the front's half width, in fuel
const kFrontGlow = 1.0;   // how far off the front, in fuel, the smoke still shines by it

fn gas_at(b: Blast, q: vec3f, axis: vec3f, stretch: f32, flow: vec3f, side_a: vec3f,
          side_b: vec3f, fine: bool) -> Gas {
  var g: Gas;
  g.along = dot(q, axis);
  var across = q - g.along * axis;
  // A fire pulled upward stands on a narrower foot.
  across *= 1.0 + b.burn.x * (0.75 - 0.75 * smoothstep(-1.1, 0.3, g.along / stretch));
  let qs = across + axis * (g.along / stretch);
  g.r = length(qs);
  var qn = turned(qs, across, g.along / stretch, axis, b.burn.z);
  if (b.burn.w > 0.5) {
    qn = kTilt * qn;
  }
  let n = textureSampleLevel(cloud_noise, linear_repeat, qn * b.shape.z + flow, 0.0).rg;
  g.n = n.r;
  g.m = 0.5;
  g.shape = 1.0 - g.r + b.shape.x * (n.g - 0.5) + b.shape.y * (1.4 * (n.r - 0.5) + 0.5);
  // The fray at its strongest leaves no gas here: its read is not worth making.
  if (fine && g.shape <= 0.0) {
    return g;
  }
  if (fine) {
    g.m = textureSampleLevel(cloud_noise, linear_repeat, qn.zxy * (b.shape.z * kFine) - flow * 1.7,
                             0.0).r;
  }
  g.shape = 1.0 - g.r + b.shape.x * (n.g - 0.5) + b.shape.y * (1.4 * (n.r - 0.5) + (g.m - 0.5));
  // A flame's prongs: petals round the axis, cut deeper away from it.
  if (b.side.w > 0.5) {
    let phi = atan2(dot(across, side_b), dot(across, side_a));
    let petal = 0.5 + 0.5 * cos(b.side.w * phi);
    g.shape -= b.more.y * (1.0 - petal) * smoothstep(0.05, 0.5, length(across));
  }
  return g;
}

// The gas's cover at `q` for a shadow's read, 0..1: `gas_at`'s shape without the fray, through
// kEdge. Where the billows at their extremes could change nothing (well inside, or past them) the
// noise is not read.
fn cover_at(b: Blast, q: vec3f, axis: vec3f, stretch: f32, flow: vec3f, side_a: vec3f,
            side_b: vec3f) -> f32 {
  let deep = 1.0 - length(squeeze(q, axis, stretch));
  let most = 0.5 * abs(b.shape.x) + 0.7 * abs(b.shape.y) + 1e-3;
  if (deep + most <= 0.0) {
    return 0.0;
  }
  if (b.side.w <= 0.5 && (deep - most) * kEdge >= 1.0) {
    return 1.0;
  }
  return clamp(gas_at(b, q, axis, stretch, flow, side_a, side_b, false).shape * kEdge, 0.0, 1.0);
}

// How far from `q` (radii, inside or outside the ball) along the unit `dir` to the ball's edge.
fn chord(q: vec3f, dir: vec3f) -> f32 {
  let qd = dot(q, dir);
  let c = dot(q, q) - 1.0;
  let disc = qd * qd - c;
  if (disc <= 0.0) {
    return 0.0;
  }
  return max(-qd + sqrt(disc), 0.0);
}

// A MUZZLE'S FLAME, `t0`..`t1` along the ray: burning gas so thin that it hides nothing behind
// it, so it only adds light and never darkens the room (alpha 0). An eye or a camera sees it
// against the picture's white whatever the room's light, so its brightness is a share of that:
// `more.z` times kFlameWhites through its heart. It is hottest at the muzzle and deep inside, pale
// yellow there and orange at its tips and edges.
const kFlameWhites = 110.0;
// The heat its colour is read at, over the gas's own: its heart is shown past white.
const kFlameHue = 1.45;
// Burning powder's own colour over the heat's: the salts in it burn yellow.
const kFlameSalts = vec3f(1.0, 1.35, 0.5);
// A blast's burning fuel, a little of the same.
const kFireSalts = vec3f(1.0, 1.0, 0.45);
// The most a burning parcel shows, in the picture's whites. A fire's own light is ten times that,
// and clipped at white it is a pink-white blob without a flame in it, however dark the room.
// So the hottest shows a little over white and the cooler lanes well under it, in the colour of
// their own heat.
const kFireWhites = 2.2;
// The fire's light on a white thing in it, in the picture's whites: what its smoke is lit by.
const kSmokeWhites = 3.0;
fn fire_shown(light: vec3f, whites: f32) -> vec3f {
  let most = max(light.r, max(light.g, light.b)) / max(whites, 1e-20);
  return light * ((1.0 - exp(-most)) / max(most, 1e-4));
}
fn flame(b: Blast, ray: vec3f, t0: f32, t1: f32, seed: vec2f, white: f32) -> vec3f {
  let axis = b.axis.xyz;
  let stretch = max(b.axis.w, 1.0);
  let side_b = cross(axis, b.side.xyz);
  let inv = 1.0 / b.centre.w;
  let dt = (t1 - t0) / f32(kSteps);
  let dye = dye_of(b);
  let reach = 1.0 + 0.5 * abs(b.shape.x) + 1.2 * abs(b.shape.y);  // `march`'s: no gas past it
  var light = vec3f(0.0);
  var t = t0 + dt * jitter(seed);
  for (var i = 0u; i < kSteps; i++) {
    let q = (ray * t - b.centre.xyz) * inv;
    t += dt;
    if (length(squeeze(q, axis, stretch)) >= reach) {
      continue;
    }
    let g = gas_at(b, q, axis, stretch, b.look.xyz, b.side.xyz, side_b, true);
    let density = clamp(g.shape * 2.0, 0.0, 1.0);
    if (density <= 0.0) {
      continue;
    }
    // 1 at the muzzle, 0 at the far tip.
    let base = 0.5 - 0.5 * clamp(g.along / stretch, -1.0, 1.0);
    let heat = clamp(0.25 + 0.75 * base + 0.5 * g.shape - 0.4 * (1.0 - g.n), 0.0, 1.0);
    let kelvin = kFlameHue * mix(0.6, 1.0, heat) * b.state.x;
    let x = blackbody_coord(kelvin);
    let row = u32(x);
    let hue = mix(xp.table[row].rgb, xp.table[min(row + 1u, kBlackbodyRows - 1u)].rgb, fract(x));
    let own = fire_dyed(hue / max(hue.r, 1e-6) * kFlameSalts, dye, heat);
    light += own * (density * (0.1 + 0.9 * heat * heat * heat));
  }
  return light * (dt * inv * sqrt(b.state.y) * b.more.z * kFlameWhites * white);
}

// The march through blast `index` along the ray of the render's pixel `px` (its centre, in the
// full render's pixels), cut by the scene's depth `dz` there; `seed` is the pixel the jitter
// reads. Premultiplied light and its alpha (0: nothing).
fn march(in: VertexOut, px: vec2f, seed: vec2f, dz: f32) -> vec4f {
  let b = blasts[in.blast];
  let uv = px * frame.size.zw;
  let ray = view_ray(frame, uv);
  let centre = b.centre.xyz;
  let bound = b.look.w;
  // The ball along the ray, squeezed along its axis by the stretch (a flame's bound is the
  // ellipsoid round it, so the march spends its steps on the flame, not the air beside it).
  let axis = b.axis.xyz;
  let stretch = max(b.axis.w, 1.0);
  let o2 = squeeze(-centre, axis, stretch);
  let d2 = squeeze(ray, axis, stretch);
  let held = bound / stretch;
  let qa = dot(d2, d2);
  let qb = dot(o2, d2);
  let disc = qb * qb - qa * (dot(o2, o2) - held * held);
  if (disc <= 0.0) {
    return vec4f(0.0);
  }
  let s = sqrt(disc);
  let near = xp.info.x;
  let t0 = max((-qb - s) / qa, near);
  var t1 = (-qb + s) / qa;
  // The scene in front of it.
  if (dz > 0.0) {
    let ndc = vec2f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
    let p = frame.inv_view_proj * vec4f(ndc, dz, 1.0);
    t1 = min(t1, length(p.xyz / p.w));
  }
  if (t1 <= t0) {
    return vec4f(0.0);
  }

  if (b.soot.w > 0.5) {
    // The air in front of it dims it; the air's own light is in the picture already.
    let c = flame(b, ray, t0, t1, seed, in.white);
    return vec4f(max(haze(c, uv, length(centre)) - haze(vec3f(0.0), uv, length(centre)),
                     vec3f(0.0)), 0.0);
  }

  let radius = b.centre.w;
  let inv = 1.0 / radius;
  let core_k = b.state.x;
  let dye = dye_of(b);
  let fire = b.state.y;
  let smoke = b.state.z;
  let age = b.state.w;
  let presence = fire + 0.7 * smoke * (1.0 - fire);
  let shine = min(b.more.z, 1.0);  // 1 in the flash, which shows past white, then a flame's
  let front = mix(1.0 + 3.0 * kFrontSoft, -3.0 * kFrontSoft, fire);
  var rise = vec3f(0.0, -age * b.shape.w * b.shape.z, 0.0);
  if (b.burn.w > 0.5) {
    rise = kTilt * rise;
  }
  let flow = b.look.xyz + rise;
  let side_a = b.side.xyz;
  let side_b = cross(axis, side_a);
  // A flame has finer edges than smoke: a quarter more steps while it burns.
  let steps = select(kSteps, kSteps + kSteps / 4u, fire > 0.0);
  let dt = (t1 - t0) / f32(steps);
  let sun = frame.sun.xyz;
  let sun_in = in.sun_in;
  let sky_in = in.sky_in;
  let fire_in = in.fire_in;
  let sunlit = any(sun_in > vec3f(0.0));
  // The way the gas is lit from: the sun as far as it reaches, else straight down from above (a
  // room's lamps and the open sky). The smoke between a point and its light shades it, so the
  // cloud's underside and far side go dark and its lit tops stand out: a volume, not a disc.
  let key = normalize(vec3f(0.0, 1.0, 0.0) + sun * (2.0 * b.light.w));

  // The farthest the billows and the fray push the gas's edge out past the ball (gas_at's shape
  // with every noise read at its extreme): a step beyond it finds no gas, so it skips the reads.
  // Squared, and a hair over, so the test needs no root and rounding never skips a step with gas.
  let reach = 1.0 + 0.5 * abs(b.shape.x) + 1.2 * abs(b.shape.y);
  let reach2 = reach * reach * 1.002;
  var trans = 1.0;
  var light = vec3f(0.0);
  var t = t0 + dt * jitter(seed);
  var was = vec4f(0.0);  // a step ago: the light the gas gave; 1: it was fire
  var last = 1e3;  // the fuel past the front a step ago (over 100: no gas there)
  for (var i = 0u; i < steps; i++) {
    let q = (ray * t - centre) * inv;
    let qs = squeeze(q, axis, stretch);
    if (dot(qs, qs) >= reach2) {
      t += dt;
      continue;
    }
    let g = gas_at(b, q, axis, stretch, flow, side_a, side_b, true);
    // Alight, or burnt out: each parcel of the gas is one or the other, but at the front between.
    var burning = 0.0;
    var beside = 0.0;
    if (fire > 0.0) {
      let past = fuel_of(b, g, stretch) - front;
      // The front is thinner than a step, so it is read as wide as the fuel changed over the step:
      // the share of the step alight, not the luck of where the jitter put it.
      let soft = kFrontSoft + 1.0 * min(abs(past - last), 0.6) * step(last, 100.0);
      burning = smoothstep(-soft, soft, past);
      beside = smoothstep(-kFrontGlow, 0.0, past);
      last = past;
    }
    let density = clamp(g.shape * kEdge, 0.0, 1.0) * mix(0.7 * smoke, 1.0, burning);
    if (density > 0.0) {
      let sigma = density * kExtinction * inv;
      let a = 1.0 - exp(-sigma * dt);
      // Hottest deep inside, cooler at the front and toward the billows' tips; the noise cuts dark
      // lanes of soot through it.
      let heat = burning * clamp(0.3 + 0.5 * g.shape + 2.8 * (g.n - 0.5) + 2.8 * (g.m - 0.5),
                                 0.15, 1.0);
      let kelvin = kBlackbodyLoK + (core_k - kBlackbodyLoK) * heat;
      let smoky = 1.0 - burning * min(1.5 * heat, 1.0);
      var scatter = vec3f(0.0);
      if (smoky > 0.02) {
        // The smoke toward the key light: the ball's own chord that way (the big shade: the side
        // away from the light dark, the side toward it bright) and two reads of the billows at
        // 0.25 and 0.6 radii (the lobes' own shade on each other); toward the up sky the chord
        // alone, and so toward the fire at the centre.
        // No sun on it (a closed room, night): nothing to shade, so none of the key's reads.
        let thick = presence * kExtinction;
        var to_key = 0.0;
        if (sunlit) {
          let k1 = cover_at(b, q + key * 0.25, axis, stretch, flow, side_a, side_b);
          let k2 = cover_at(b, q + key * 0.6, axis, stretch, flow, side_a, side_b);
          to_key = thick * (0.3 * chord(q, key) + 0.2 * k1 + 0.25 * k2);
        }
        let to_sky = thick * 0.3 * chord(q, vec3f(0.0, 1.0, 0.0));
        // Beer's law for the first scattering, and a softer one for the light scattered on through
        // the rest (the later orders reach in further: the shade never goes black).
        let lit = 0.7 * exp(-to_key) + 0.3 * exp(-0.25 * to_key);
        let skylit = 0.6 * exp(-to_sky) + 0.4 * exp(-0.25 * to_sky);
        let glow = exp(-0.4 * thick * g.r);
        scatter = b.soot.rgb / PI * (sun_in * lit + sky_in * skylit) +
                  (b.soot.rgb + kFireDeep) * fire_in *
                      max(glow * clamp(1.2 - g.r, 0.0, 1.0) * fire, beside * beside);
      }
      var source = scatter * smoky;
      if (heat > 0.0) {  // smoke gone cold gives no light of its own
        let hot = fire_light(kelvin, in.fire_dimmed) * (b.more.z * heat);
        if (b.more.w > 0.0) {
          source += fire_dyed(hot, dye, heat);
        } else {
          // The flash is white all through; a flame's cool lanes are dark.
          let whites = mix(heat * heat, 1.0, 0.6 * shine * shine) * (0.6 + 3.0 * shine * shine);
          source += fire_shown(hot * kFireSalts, in.white * kFireWhites * whites);
        }
      }
      // The light between this read and the last, as half of each: a step's worth of flame, not a
      // point of it.
      let own = source;
      source = mix(source, was.rgb, 0.5 * was.w);
      was = vec4f(own, f32(fire > 0.0));
      light += trans * a * source;
      trans *= 1.0 - a;
      if (trans < 0.01) {
        break;
      }
    }
    t += dt;
  }
  let alpha = 1.0 - trans;
  if (alpha <= kClear) {
    return vec4f(0.0);
  }
  return vec4f(haze(light / alpha, uv, length(centre)) * alpha, alpha);
}

// How much of a pixel the fire is, 0..1: what it hides, or a flame's light against the white.
fn there(c: vec4f, white: f32) -> f32 {
  return max(c.a, min(max(c.r, max(c.g, c.b)) / white, 1.0) * step(c.a, 0.0));
}

// A pixel this faint is left alone.
const kClear = 0.002;

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let dz = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  let c = march(in, in.position.xy, in.position.xy, dz);
  let share = there(c, in.white);
  if (share <= kClear) {
    discard;
  }
  var out: FragmentOut;
  out.colour = c;
  out.motion = vec4f(0.0, 0.0, share, 0.0);
  return out;
}

// The nearest of the scene's depths under texel `h` of a march `n` times coarser (reversed-z: the
// largest), so the march stops at the nearest surface in the block and explosions.up can tell the
// blocks a pixel's own surface belongs to.
fn block_depth(h: vec2i, n: i32) -> f32 {
  let dims = vec2i(textureDimensions(scene_depth)) - 1;
  var most = 0.0;
  for (var y = 0; y < n; y++) {
    for (var x = 0; x < n; x++) {
      most = max(most, textureLoad(scene_depth, min(h * n + vec2i(x, y), dims), 0));
    }
  }
  return most;
}

struct CoarseOut {
  @location(0) fire: vec4f,
  @location(1) depth: f32,  // where the march stopped: explosions.up's key, no second look
}

// COARSE (ExplosionSettings::coarse_from): one ray a block of the render, through the block's
// centre; explosions_up.wgsl lays it over the picture.
@fragment
fn fs_coarse(in: VertexOut) -> CoarseOut {
  let h = vec2i(in.position.xy);
  let n = i32(xp.info.w);
  var o: CoarseOut;
  o.depth = block_depth(h, n);
  o.fire = march(in, in.position.xy * f32(n), in.position.xy, o.depth);
  return o;
}
