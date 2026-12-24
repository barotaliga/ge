// THE WATER'S SURFACE FROM ABOVE (render/water.hpp; docs/water.md § Drawn): `fs_main`, each pixel's
// light over the shared half (render/wgsl/water_surface.wgsl: the geometry, the waves off the
// living sheet, the gusts, the planar mirror's read), and the net of light on the bed seen through
// it (render/wgsl/water_sheet_read.wgsl's `net_under`).
#include "render/wgsl/water_surface.wgsl"
#include "render/wgsl/room_probe.wgsl"

// The churn's code built in (off for a quiet body no one went into: render/water.cpp's `churns`).
override kChurn: bool = true;
const kWaterProbeReach = 30.0;  // m: a classic room's reach, as the shiny floors march it
const kFoamTaps = 10;     // moments looked back at
const kFoamStep = 0.3;    // s between them
const kFoamLife = 2.0;    // s: a patch's share falls by e in this
const kFoamEdge = 0.6;    // the Jacobian's span either side of the fold's threshold, in its spreads
const kSurfFrom = 0.15;     // m: the least Hs that surfs white (render/water.cpp's kSurfFrom)
const kWetDark = 0.3;       // the share of its light wet ground loses (render/water_shore.wgsl's)
const kFoamShortest = 1.5;  // m: the shortest wave that folds (render/water.hpp's kFoamShortest)

// The waves' fold and height at `xz` at `t`: the Jacobian of the surface's horizontal motion (the
// choppy displacement x' = x + (k / |k|) a cos(phi) of the laid components and the detail band's
// down to kFoamShortest m), J = 1 where the water
// neither gathers nor spreads, under 0 where the surface folds over itself; and the height.
fn fold_at(xz: vec2f, t: f32) -> vec2f {
  var jxx = 0.0;
  var jxz = 0.0;
  var jzz = 0.0;
  var h = 0.0;
  let n = u32(body.info.z + body.info.w);
  for (var i = 0u; i < n; i++) {
    let w = waves[i];
    let k = w.more.y;
    let keep = smoothstep(kFoamShortest, 2.0 * kFoamShortest, 6.2831853 / k);
    if (keep <= 0.0) {
      continue;
    }
    let a = keep * w.dir.z * body.info.y;
    let phi = dot(w.dir.xy, xz) - w.dir.w * t + w.more.x;
    let s = sin(phi);
    let c = cos(phi);
    let q = a * s / k;
    jxx += w.dir.x * w.dir.x * q;
    jxz += w.dir.x * w.dir.y * q;
    jzz += w.dir.y * w.dir.y * q;
    h += a * s - 0.5 * k * a * a * (c * c - s * s);
  }
  return vec2f((1.0 - jxx) * (1.0 - jzz) - jxz * jxz, h);
}

// The surf's share where a wave `h` m high stands over `depth` m of water (water/waves.cpp's
// `breaking_at`: past 0.78 of the depth, eased in from 0.6 of that).
fn surf_share(h: f32, depth: f32) -> f32 {
  if (h <= 0.0) {
    return 0.0;
  }
  return smoothstep(0.0, 1.0, 2.0 * h / (0.78 * max(depth, 1e-3)) - 0.6);
}

// THE FOAM's share at a pixel's point, 0..1 (render/water.hpp's `foam_of`): the whitecaps where
// the surface folds and the surf where a wave stands too high for the depth, each kept as it
// fades over the last few seconds while it drifts downwind: the waves' own past worked out again
// at the places the drift brought the water from, so a crest leaves a trail, the same on its first
// frame as on its thousandth. `depth` is the water's under the point (m; huge where unknown); a
// pixel wider than a sixteenth of the folds' wavelength takes the cover's mean, and the surf now.
fn foam_at(xz: vec2f, t: f32, foot: f32, depth: f32) -> f32 {
  let hs = body.surf.x;
  let caps = body.foam.y > 0.0;
  // Wavelets under kSurfFrom m lap a shore without breaking white.
  let surfs = hs > kSurfFrom && depth < 4.0 * hs;
  if (!caps && !surfs) {
    return 0.0;
  }
  let drift = body.foam.zw;
  let far = foot * 16.0 > body.surf.z;
  var f = select(0.0, body.foam.y, far);
  let taps = select(kFoamTaps, 1, far);
  for (var j = 0; j < taps; j++) {
    let tau = f32(j) * kFoamStep;
    let fh = fold_at(xz - drift * tau, t - tau);
    var share = 0.0;
    if (caps && !far) {
      let edge = kFoamEdge * body.surf.w;
      share = smoothstep(body.foam.x + edge, body.foam.x - edge, fh.x);
    }
    if (surfs) {
      share = max(share, surf_share(fh.y, depth) * smoothstep(kSurfFrom, 2.5 * kSurfFrom, hs));
    }
    f = max(f, share * exp(-tau / kFoamLife));
  }
  return f;
}

// A raft of bubbles, one a unit across: 1 on the film between two of them, falling to 0 `wide` into
// each. The bubbles stir slowly with `t`.
fn bubble_film(p: vec2f, t: f32, wide: f32) -> f32 {
  let i = vec2i(floor(p));
  let f = fract(p);
  var near = vec2f(8.0);  // to the nearest bubble's middle and the next one's
  for (var y = -1; y <= 1; y++) {
    for (var x = -1; x <= 1; x++) {
      let c = i + vec2i(x, y);
      let a = 6.2831853 * vec2f(lattice(vec3i(c, 11)), lattice(vec3i(c, 12)));
      let d = length(vec2f(f32(x), f32(y)) + 0.5 + 0.4 * sin(a + 0.7 * t) - f);
      near = select(vec2f(near.x, min(near.y, d)), vec2f(d, near.x), d < near.x);
    }
  }
  return 1.0 - smoothstep(0.0, wide, near.y - near.x);
}

// THE CHURN where a body went in (water/entry.hpp): the crater's water beaten white with air, a
// patch a third again as wide as the crater (drawn out along a running jump's lean) that opens
// wider as it fades over a few seconds, the bubbles rising and bursting. Drawn as its own fine
// froth (rafts of bubbles a few centimetres across), never a white sheet: at most kChurnMost.
const kChurnLife = 1.1;  // s: its e-folding fade
const kChurnMost = 0.26;
fn churn_at(xz: vec2f, t: f32, foot: f32) -> f32 {
  var f = 0.0;
  // The rings with a churn come first, their count in the first one (set_water_wakes).
  let n = select(0u, u32(rings[0].shape.w), body.wake.x > 0.0);
  for (var i = 0u; i < n; i++) {
    let r = rings[i];
    let crater = r.more.z;
    let tau = t - r.at.z;
    if (crater <= 0.0 || tau <= 0.0 || tau > 4.0 * kChurnLife) {
      continue;
    }
    let fr = lean_frame(r, xz - r.at.xy);
    let q = length(vec2f(fr.x / (crater + 0.5 * r.lean.z), fr.y / crater));
    let wide = 1.3 * (1.0 + 0.5 * (1.0 - exp(-tau)));
    f = max(f, (1.0 - smoothstep(0.3 * wide, wide, q)) * smoothstep(0.0, 0.12, tau) *
                   exp(-tau / kChurnLife));
  }
  if (f <= 0.0) {
    return 0.0;
  }
  // The froth: drifts of it torn at a hand's width, each a raft of bubbles, whose films are thick
  // where it is dense and drain to threads round open holes as it fades.
  let turned = vec2f(0.8 * xz.x - 0.6 * xz.y, 0.6 * xz.x + 0.8 * xz.y);
  let torn = 0.6 * value_noise(vec3f(turned * 4.3, t * 0.5)).x +
             0.4 * value_noise(vec3f(xz.yx * 9.7 + 3.7, t * 0.8)).x;
  let dense = f * smoothstep(0.25, 0.75, torn + 0.35 * f - 0.1);
  let films = 0.6 * bubble_film(turned * 17.0 + torn, t, 0.3 + 0.6 * dense) +
              0.4 * bubble_film(xz * 41.0 + torn, t, 0.3 + 0.7 * dense);
  return kChurnMost * dense * mix(films, 0.5, smoothstep(0.012, 0.05, foot));
}

// The foam's LACE: its share `f` cut into a pattern carried with the drift, so a patch is threads
// and holes that open as it fades, never a white sheet; a pixel too wide for the threads takes
// the share's mean.
fn foam_lace(xz: vec2f, t: f32, f: f32, foot: f32) -> f32 {
  if (f <= 0.0) {
    return 0.0;
  }
  // Ridges of noise at two sizes: threads that meet round holes, as the bubbles' film drains.
  let p = xz - body.foam.zw * t;
  let r1 = 1.0 - abs(2.0 * value_noise(vec3f(p * 0.9, t * 0.05)).x - 1.0);
  let r2 = 1.0 - abs(2.0 * value_noise(vec3f(p * 3.1 + 7.1, t * 0.09)).x - 1.0);
  let n = 0.6 * r1 * r1 + 0.4 * r2;
  let lace = smoothstep(1.0 - f, 1.0 - f + 0.15, n);
  return mix(lace, f, smoothstep(0.08, 0.5, foot));
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  // The pixel's footprint on the water, m (before anything can discard).
  let px = dpdx(in.xz);
  let py = dpdy(in.xz);
  let foot = max(length(px), length(py));
  if (any(in.xz < body.box.xy) || any(in.xz > body.box.zw)) {
    discard;
    return FragmentOut();
  }
  // Inside the shore's mask (water.hpp's `shore_mask`): a lake's box beyond its shore is dry.
  let cells = vec2f(textureDimensions(shore));
  let on_box = (in.xz - body.box.xy) / max(body.box.zw - body.box.xy, vec2f(1e-3));
  if (textureLoad(shore, vec2i(clamp(on_box * cells, vec2f(0.0), cells - 1.0)), 0).r < 0.5) {
    discard;
    return FragmentOut();
  }
  let t = frame.time.x;
  let sl = surface_slope(in.xz, t, px, py);
  let lost = sl.z;
  let n = normalize(vec3f(-sl.x, 1.0, -sl.y));
  let dist = length(in.rel);
  let uv = in.position.xy * frame.size.zw;
  // The planar mirror where the game drew one: the reflected ray read where its image lands, the
  // sky's model where the mirror shows the sky, and the sun's glitter only there.
  var seen = vec4f(0.0);
  var sun_seen = 1.0;
  if (body.view.x > 0.5 && body.view.x < 1.5) {
    let v = -in.rel / dist;
    let r0 = reflect(-v, n);
    let r = normalize(vec3f(r0.x, max(r0.y, 0.01), r0.z));
    var leg = 0.0;
    let m = mirror_along(in.rel, r, uv, dist, &leg);
    if (m.a >= 0.0) {
      seen = vec4f(mix(clouded_sky(r), m.rgb, m.a), 1.0);
      sun_seen = 1.0 - m.a;
    } else {
      // Off the mirror's picture (the view tilted down at the water: the reflected rays climb out
      // of the mirror's top): the map along the mirror's edge row, what lies just past it, else
      // a glance at the scene; no sun. Where the room round the eye is drawn
      // (r_reflections_probe), the ray marched on through it instead.
      var room = m.rgb;
      if (m.a <= -1.5) {
        room = glance_room(in.rel, r, dot(n, v),
                           white_luminance() * room_at(in.xz, body.emission.w) * kRoomAlbedo);
      }
      let cube = probe_along(room_probe, linear_clamp, in.rel, r, kWaterProbeReach);
      seen = vec4f(mix(room, cube.rgb, cube.a), 1.0);
      sun_seen = 0.0;
    }
  } else if (body.view.x < -0.5) {
    // No mirror and no fine march (render/water.hpp's WaterQuality::reflect off): a glance at the
    // scene, and where it finds only sky the room's walls, lit as the room is. Not the sky's model
    // over the open share: a pool among a courtyard's walls mirrors mostly the walls, and the
    // sky's model unveiled is far brighter.
    let v = -in.rel / dist;
    let r0 = reflect(-v, n);
    let walls = white_luminance() * room_at(in.xz, body.emission.w) * kRoomAlbedo;
    let r = normalize(vec3f(r0.x, max(r0.y, 0.01), r0.z));
    seen = vec4f(glance_room(in.rel, r, dot(n, v), walls), 1.0);
    sun_seen = 0.0;
  }
  // A body under a roof (a cave's pool) sees the sky through `open` of its dome (rough.w) and the
  // room's own light, a share of a white face's (emission.w), over the rest; the day lights the
  // water itself by its own share (air.x).
  // THE NET OF LIGHT on what is seen under the surface (its bed, a rock): the key light's part of
  // its light, gathered and spread by the living surface over it.
  var bed_light = 1.0;
  let behind = scene_rel(vec2i(in.position.xy), uv);
  let bed_depth = body.info.x - (behind.y + frame.eye.y);
  if (behind.w > 0.5 && bed_depth > 0.0 && body.wind.w != 0.0) {
    let at = behind.xz + frame.eye.xz;
    // The pixel's footprint on the bed: the surface's, grown over the way on down to the bed.
    let bed_foot = min(length(px), length(py)) * length(behind.xyz) / max(dist, 0.1);
    bed_light = 1.0 + (net_under(at, bed_depth, bed_foot, 0.0) - 1.0) *
                          net_share(in.xz, bed_depth) * light_reaches(at, bed_depth, 5);
  }
  // The bed is as wet as the shore's band where the water shoals out onto it, so the waterline
  // shows no dry seam between the band and the water (the copy was taken before the band darkened
  // it).
  if (behind.w > 0.5 && body.surf.y >= 0.0) {
    bed_light *= 1.0 - kWetDark * (1.0 - smoothstep(0.05, 0.3, bed_depth));
  }
  // THE FOAM: the whitecaps and the surf (their trails with them), and a line of it where the water
  // laps the shore, drawn as lace.
  var foam = 0.0;
  if (!kQuiet) {
    let depth = select(1e6, bed_depth, behind.w > 0.5);
    foam = foam_at(in.xz, t, foot, depth);
    let hs = body.surf.x;
    if (hs > kSurfFrom && behind.w > 0.5) {
      foam = max(foam, (1.0 - smoothstep(0.0, 0.02 + 0.3 * hs, bed_depth)) *
                           smoothstep(kSurfFrom, 2.5 * kSurfFrom, hs));
    }
    foam = foam_lace(in.xz, t, foam, foot);
  }
  if (kChurn) {
    foam = max(foam, churn_at(in.xz, t, foot));
  }
  let c = shade_water_lit(n, in.rel, in.xz, in.position.xyz, body.info.x, lost, body.rough.z,
                          Optics(body.c.rgb, body.kd.rgb, body.deep.rgb, body.emission.rgb), foam,
                          body.rough.w, room_at(in.xz, body.emission.w), body.air.x, seen, sun_seen,
                          bed_light);
  var out: FragmentOut;
  out.colour = vec4f(haze(c, uv, dist), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.rel, 1.0), in.position.xy), 0.0, 0.0);
  return out;
}

