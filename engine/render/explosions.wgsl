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
  look: vec4f,    // the noise's offset; a flame's bound's radius, m
  more: vec4f,    // 1 when the eye is inside the bound; the prongs' depth; the glow;
                  // the fire's own colour, seven bits each (0: the heat's)
  shape: vec4f,   // the look's billows; fray; the noise's tiles per radius; 0
  soot: vec4f,    // the smoke's single-scattering albedo times its tint; 1: a thin flame, no smoke
  axis: vec4f,    // the stretch's axis (unit); the stretch (1: a ball)
  side: vec4f,    // the first prong's way (unit, square to the axis); the prongs (0: none)
  light: vec4f,   // the local light on it, whites; the share of the sun and the sky reaching it
  // A blast's rows from a step off its centre, m, into the unit ball its gas is made in (pressed
  // among its walls, turned); each with a part of the way its fire burns hottest.
  ball: array<vec4f, 3>,
  body: vec4f,    // the way to a body in it (unit, in the ball); how far, radii
  edge: vec4f,    // the body's size, radii; how much it holds the gas off; the quad's half sizes, m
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
// The volume's radius over the ball's (render/explosions.hpp's kBlastBound).
const kBound = 1.3;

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
  out.fire_in = fire_dyed(fire_light(mix(kBlackbodyLoK, b.state.x, 0.85), out.fire_dimmed),
                          dye_of(b), 0.5) * b.state.y * 0.8;
  let c = kCorners[vid];
  if (b.more.x > 0.5) {
    out.position = vec4f(c, 0.5, 1.0);
    return out;
  }
  let centre = b.centre.xyz;
  let to_eye = -normalize(centre);
  var side = cross(vec3f(0.0, 1.0, 0.0), to_eye);
  if (dot(side, side) < 1e-6) {
    side = cross(vec3f(1.0, 0.0, 0.0), to_eye);
  }
  side = normalize(side);
  let up = cross(to_eye, side);
  // The cone from the eye that just holds the ball, cut at its centre.
  out.position =
      frame.view_proj * vec4f(centre + side * (c.x * b.edge.z) + up * (c.y * b.edge.w), 1.0);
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

// A step `v` off a blast's centre, m, in its unit ball.
fn in_ball(b: Blast, v: vec3f) -> vec3f {
  return vec3f(dot(b.ball[0].xyz, v), dot(b.ball[1].xyz, v), dot(b.ball[2].xyz, v));
}

// A BLAST'S GAS at `q` (in its unit ball): the ball's edge carved into billows (the cells' tops
// bulge, the fbm frays them), thinned behind a body that stands in it. `fine` adds the fray's finer
// read; a shadow's reads take the billows alone.
struct Billow {
  shape: f32,  // over 0 inside the gas
  r: f32,      // the distance from the centre
  n: f32,      // the billows' noise
  m: f32,      // the fray's noise
}
fn billow_at(b: Blast, q: vec3f, fine: bool) -> Billow {
  var g: Billow;
  g.r = length(q);
  let at = q * b.shape.z;
  let n = textureSampleLevel(cloud_noise, linear_repeat, at + b.look.xyz, 0.0).rg;
  g.n = n.r;
  g.m = 0.5;
  var ball = 1.0 - g.r + b.shape.x * (n.g - 0.5);
  if (b.edge.y > 0.0) {
    let past = dot(q, b.body.xyz);
    let wide = b.edge.x * max(past / b.body.w, 0.5);
    let off = length(q - b.body.xyz * past);
    ball -= b.edge.y * smoothstep(b.body.w - 1.3 * b.edge.x, b.body.w, past) *
            (1.0 - smoothstep(0.7 * wide, 1.5 * wide, off));
  }
  g.shape = ball + b.shape.y * (1.4 * (n.r - 0.5) + 0.5);
  // The fray at its strongest leaves no gas here: its read is not worth making.
  if (!fine || g.shape <= 0.0) {
    return g;
  }
  g.m = textureSampleLevel(cloud_noise, linear_repeat, at.zxy * kFine - b.look.xyz * 1.7, 0.0).r;
  g.shape = ball + b.shape.y * (1.4 * (n.r - 0.5) + (g.m - 0.5));
  return g;
}

// A FLAME'S GAS at `q` (radii from the centre): the ball's edge carved into billows (the cells' tops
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

fn gas_at(b: Blast, q: vec3f, axis: vec3f, stretch: f32, flow: vec3f, side_a: vec3f,
          side_b: vec3f, fine: bool) -> Gas {
  var g: Gas;
  g.along = dot(q, axis);
  let across = q - g.along * axis;
  let qs = across + axis * (g.along / stretch);
  g.r = length(qs);
  let n = textureSampleLevel(cloud_noise, linear_repeat, qs * b.shape.z + flow, 0.0).rg;
  g.n = n.r;
  g.m = 0.5;
  g.shape = 1.0 - g.r + b.shape.x * (n.g - 0.5) + b.shape.y * (1.4 * (n.r - 0.5) + 0.5);
  // The fray at its strongest leaves no gas here: its read is not worth making.
  if (fine && g.shape <= 0.0) {
    return g;
  }
  if (fine) {
    g.m = textureSampleLevel(cloud_noise, linear_repeat, qs.zxy * (b.shape.z * kFine) - flow * 1.7,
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

// The gas's cover at `q` for a shadow's read, 0..1: `billow_at`'s shape without the fray, through
// kEdge. Where the billows at their extremes could change nothing (well inside, or past them) the
// noise is not read.
fn cover_at(b: Blast, q: vec3f) -> f32 {
  let deep = 1.0 - length(q);
  let most = 0.5 * abs(b.shape.x) + 0.7 * abs(b.shape.y) + 1e-3;
  if (deep + most <= 0.0) {
    return 0.0;
  }
  if ((deep - most) * kEdge >= 1.0) {
    return 1.0;
  }
  return clamp(billow_at(b, q, false).shape * kEdge, 0.0, 1.0);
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
  // The ray in the unit ball (a flame's is squeezed along the barrel by its stretch), so the march
  // spends its steps on the gas, not the air beside it.
  let thin = b.soot.w > 0.5;
  var o2: vec3f;
  var d2: vec3f;
  if (thin) {
    let stretch = max(b.axis.w, 1.0);
    o2 = squeeze(-centre, b.axis.xyz, stretch) / b.centre.w;
    d2 = squeeze(ray, b.axis.xyz, stretch) / b.centre.w;
  } else {
    o2 = in_ball(b, -centre);
    d2 = in_ball(b, ray);
  }
  let held = kBound;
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

  if (thin) {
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
  let presence = fire + 0.7 * smoke;
  let hot = vec3f(b.ball[0].w, b.ball[1].w, b.ball[2].w);
  // A burning ball a quarter more steps than smoke: its parcels differ far more in light.
  let steps = select(kSteps, kSteps + kSteps / 4u, fire > 0.02);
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

  // A radius toward the key light and one up, in the ball, and how much of the ball's own length a
  // pressed one's is.
  let to_light = in_ball(b, key) * radius;
  let to_up = in_ball(b, vec3f(0.0, 1.0, 0.0)) * radius;
  let light_len = length(to_light);
  let up_len = length(to_up);

  // The farthest the billows and the fray push the gas's edge out past the ball (gas_at's shape
  // with every noise read at its extreme): a step beyond it finds no gas, so it skips the reads.
  // Squared, and a hair over, so the test needs no root and rounding never skips a step with gas.
  let reach = 1.0 + 0.5 * abs(b.shape.x) + 1.2 * abs(b.shape.y);
  let reach2 = reach * reach * 1.002;
  var trans = 1.0;
  var light = vec3f(0.0);
  // The light the step before gave (w: 1 once there was one). Half of it is blended in, so what a
  // pixel shows is less the luck of where the jitter put its steps: no stipple as the fire cools.
  var was = vec4f(0.0);
  var t = t0 + dt * jitter(seed);
  for (var i = 0u; i < steps; i++) {
    let q = o2 + d2 * t;
    if (dot(q, q) >= reach2) {
      t += dt;
      continue;
    }
    let g = billow_at(b, q, true);
    let density = clamp(g.shape * kEdge, 0.0, 1.0) * presence;
    if (density > 0.0) {
      let sigma = density * kExtinction * inv;
      let a = 1.0 - exp(-sigma * dt);
      // Hot deep inside and while it burns, cooler toward the billows' tips; the noise cuts dark
      // lanes of soot through it; one side of it hotter than the other.
      let heat = clamp(g.shape * 2.0 + 1.4 * (g.n - 0.5) + 0.9 * (g.m - 0.5) + dot(q, hot), 0.0,
                       1.0) * fire;
      let kelvin = kBlackbodyLoK + (core_k - kBlackbodyLoK) * heat;
      let burning = fire / max(presence, 1e-4);
      let smoky = 1.0 - burning * heat;
      var scatter = vec3f(0.0);
      if (smoky > 0.02) {
        // The smoke toward the key light: the ball's own chord that way (the big shade: the side
        // away from the light dark, the side toward it bright) and two reads of the billows at
        // 0.25 and 0.6 radii (the lobes' own shade on each other); toward the up sky the chord
        // alone; toward the fire at the centre one read half way in.
        // No sun on it (a closed room, night): nothing to shade, so none of the key's reads.
        let thick = presence * kExtinction;
        var to_key = 0.0;
        if (sunlit) {
          let k1 = cover_at(b, q + to_light * 0.25);
          let k2 = cover_at(b, q + to_light * 0.6);
          to_key = thick * (0.3 * chord(q, to_light / light_len) / light_len + 0.2 * k1 +
                            0.25 * k2);
        }
        let to_sky = thick * 0.3 * chord(q, to_up / up_len) / up_len;
        var to_core = 0.0;
        if (fire > 0.01) {
          let c1 = cover_at(b, q * 0.5);
          to_core = c1 * thick * 0.5 * g.r;
        }
        // Beer's law for the first scattering, and a softer one for the light scattered on through
        // the rest (the later orders reach in further: the shade never goes black).
        let lit = 0.7 * exp(-to_key) + 0.3 * exp(-0.25 * to_key);
        let skylit = 0.6 * exp(-to_sky) + 0.4 * exp(-0.25 * to_sky);
        let glow = exp(-to_core);
        scatter = b.soot.rgb / PI * (sun_in * lit + sky_in * skylit) +
                  b.soot.rgb * fire_in * glow * clamp(1.2 - g.r, 0.0, 1.0);
      }
      var source = scatter * smoky;
      if (heat > 0.0) {  // smoke gone cold gives no light of its own
        source += fire_dyed(fire_light(kelvin, in.fire_dimmed), dye, heat) *
                  (b.more.z * burning * heat);
      }
      let own = source;
      source = mix(source, was.rgb, 0.5 * was.w);
      was = vec4f(own, 1.0);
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
