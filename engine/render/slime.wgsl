// SLIME (render/slime.hpp; docs/liquids.md § The acid): the surface of a thick, acid liquid, drawn
// over the opaque scene. What moves it is the field round the eye (slime_field.wgsl): one flow that
// turns the pool over, takes the wake of whatever wades in it and carries the marbling, the froth,
// the reaction and what it dissolved. On top of that, a pixel:
//
// - LOOKS INTO IT: the refracted ray goes down through three depths of the marbling, each further
//   along and dimmer, so the bright threads hang at different depths and slide past one another as
//   the eye moves. A clear gel still shows the scene through it.
// - MEETS THE GAS COMING UP: fat domes (`SlimeView::dome`) stand out of the surface as true
//   spheres, seen from the side as from above, their film thinning till it tears; small ones crowd
//   the froth and the boiling places.
// - SHOWS WHAT IT EATS: where a body is, the stuff boils (the reaction: brighter, paler, seething),
//   throws up froth and takes on the blood it dissolved, which is drawn out into threads and
//   browned away. Along every wall and everything standing in it runs a fine fizzing line.
// - IS WET: the room, the lamps and the scene mirrored in it, broken up by every ripple; an oily
//   film's colours where it has one; a scum and floating bits where it has those.
//
// ge:summary WGSL: the acid's surface: depth, domes, froth, reaction, stain, fizzing rim, gloss
// ge:keywords render slime acid surface parallax depth marbling veins bubble dome film froth foam
// ge:keywords fizz reaction boil blood stain shoreline meniscus scum debris gloss wgsl
// ge:skill render water
// ge:test tests/render_slime_field_test.cpp
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/liquid_body.wgsl"
#include "render/wgsl/liquid_light.wgsl"
#include "render/wgsl/slime_read.wgsl"

override kGrid: u32 = 96u;
const kNearCell = 0.09;  // m

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) xz: vec2f,
  @location(2) sun: vec3f,                      // the sun's light on a face toward it
  @location(3) @interpolate(flat) sky: vec4f,   // the sky's and the room's on a level face; a white face's luminance
  @location(4) @interpolate(flat) own: vec3f,   // slime_own
  @location(5) @interpolate(flat) hue: vec3f,   // slime_hue
}

fn ripple_height(xz: vec2f, t: f32) -> f32 {
  var h = 0.0;
  let n = u32(body.info.z);
  for (var i = 0u; i < n; i++) {
    let r = ripples[i];
    h += r.dir.z * sin(dot(r.dir.xy, xz) - r.dir.w * t + r.more.x);
  }
  return h;
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32) -> VertexOut {
  let n = kGrid + 1u;
  let g = vec2f(f32(vid % n), f32(vid / n)) / f32(kGrid);
  // The grid's cells crowd round the eye, kNearCell m there and wider toward the body's ends, so
  // what a thing does to the surface has a shape close by however wide the pool.
  let e = clamp(frame.eye.xz, body.box.xy, body.box.zw);
  let side = g * 2.0 - 1.0;
  let span = select(e - body.box.xy, body.box.zw - e, side > vec2f(0.0));
  let even = min(vec2f(1.0), kNearCell * 0.5 * f32(kGrid) / max(span, vec2f(1e-3)));
  let s = abs(side);
  let xz = e + sign(side) * span * s * (even + (1.0 - even) * s * s);
  // A hollow is drawn no deeper than a shallow pool holds: its slope, not its depth, says how deep
  // it is, and the floor never shows bare through the middle of a splash.
  let h = slime_height(xz).x;
  let y = body.info.x + ripple_height(xz, frame.time.x) +
          select(h, -kDeepest * (1.0 - exp(h / kDeepest)), h < 0.0);
  var out: VertexOut;
  out.rel = vec3f(xz.x, y, xz.y) - frame.eye.xyz;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.xz = xz;
  // THE LIGHT, once a vertex: it changes over metres (a cloud's shadow), and a pixel's march to
  // the clouds would cost more than the acid.
  let open_sky = body.flow.z;
  let day = select(0.0, 1.0, open_sky > 0.0 && frame.sun.y > 0.0);
  out.sun = vec3f(0.0);
  if (day > 0.0) {
    out.sun = sun_light(body.info.x, xz) * open_sky;
  }
  let white = white_luminance();
  out.sky = vec4f(sky_irradiance(vec3f(0.0, 1.0, 0.0)) * open_sky +
                      white * room_at(xz, body.flow.w) * PI,
                  white);
  out.own = slime_own();
  out.hue = slime_hue();
  return out;
}

const kDeepest = 0.17;  // m

// SMALL BUBBLES crowded on the surface at `p` in cells of `cell` m, `share` of the cells alive, each
// popping and coming again every second or so (`quick` times faster): xy the slope of the dome the
// point is on, z 1 on one, w how near its rim (1 at it).
fn foam_at(p: vec2f, cell: f32, share: f32, quick: f32, t: f32) -> vec4f {
  let q = p / cell;
  // A bubble reaches under a cell from its cell's middle: the four nearest middles hold them all.
  let i = vec2i(floor(q - 0.5));
  var out = vec4f(0.0);
  var best = 0.0;
  for (var y = 0; y <= 1; y++) {
    for (var x = 0; x <= 1; x++) {
      let c = i + vec2i(x, y);
      let h = hash2(c);
      let s = t * quick * (0.5 + h.y) + h.x * 7.0;
      let k = hash2(c + vec2i(i32(floor(s)) * 13, 71));
      if (k.x > share) {
        continue;
      }
      // It swells over its life; its place is its own each time.
      let r = (0.30 + 0.42 * k.y) * sqrt(0.25 + 0.75 * fract(s));
      let d = q - (vec2f(c) + 0.5 + 0.55 * (hash2(c + vec2i(i32(floor(s)), 31)) - 0.5));
      let m = 1.0 - dot(d, d) / (r * r);
      if (m > 0.0 && m * r > best) {
        best = m * r;
        let up = sqrt(m);
        out = vec4f(-d / r / max(up, 0.25), 1.0, 1.0 - up);
      }
    }
  }
  return out;
}

// The room round a surface under a roof, off which nothing on the screen is: its walls take in most
// of the light that falls on them, so the liquid mirrors the dark, but for the soft patches a lit
// ceiling shows a wet floor.
fn room_mirror(r: vec3f, room: vec3f) -> vec3f {
  let up = clamp(r.y, 0.0, 1.0);
  let q = r.xz / (0.35 + up);
  let soft = smoothstep(0.45, 0.95, value_noise(q * 0.9 + frame.eye.xz * 0.05));
  return room * (0.07 + 0.13 * up + 0.8 * soft * soft * smoothstep(0.05, 0.6, up));
}

// A lamp's glint held to `most`, its colour kept: on still slime it is a mirror's image of the lamp.
fn held(c: vec3f, most: f32) -> vec3f {
  return c * min(1.0, most / max(slime_luma(c), 1e-6));
}

struct Dome {
  hit: f32,     // m along the ray (0: none)
  n: vec3f,
  cover: f32,   // the share of the pixel it covers
  thin: f32,    // its film's thinness
  torn: f32,    // s since it burst (< 0: whole)
  id: f32,
}

// The nearest dome the ray meets before `far`, standing out of the surface at `level` (relative
// to the eye).
fn dome_at(dir: vec3f, far: f32, level: f32, px: f32) -> Dome {
  var out = Dome(0.0, vec3f(0.0, 1.0, 0.0), 0.0, 0.0, -1.0, 0.0);
  if (body.slime1.w < 0.5) {
    return out;
  }
  var near = far;
  let n = i32(slime.info.x);
  for (var i = 0; i < n; i++) {
    let b = slime.dome[i];
    let s = slime.skin[i];
    let r = b.z;
    if (r < 0.012) {
      continue;
    }
    let c = vec3f(b.x - frame.eye.x, level - 0.32 * r, b.y - frame.eye.z);
    let along = dot(dir, c);
    let off = c - dir * along;
    let d2 = dot(off, off);
    if (d2 > r * r || along < 0.0) {
      continue;
    }
    let hit = along - sqrt(r * r - d2);
    let p = dir * hit;
    if (hit <= 0.02 || hit >= near || p.y < level - 0.01) {
      continue;
    }
    let nrm = (p - c) / r;
    if (s.y >= 0.0) {
      // Torn open: holes running down from its top.
      let holes = value_noise(nrm.xz * 4.0 + s.z * 17.0) * 0.7 + 0.3 * (1.0 - nrm.y);
      if (holes < s.y * 7.0) {
        continue;
      }
    }
    near = hit;
    let edge = (r - sqrt(d2)) / max(px * hit, 1e-4);
    out = Dome(hit, nrm, clamp(edge, 0.0, 1.0), s.x, s.y, s.z);
  }
  return out;
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let foot = max(length(dpdx(in.xz)), length(dpdy(in.xz)));
  if (any(in.xz < body.box.xy) || any(in.xz > body.box.zw)) {
    discard;
    return FragmentOut();
  }
  let t = frame.time.x;
  let dist = length(in.rel);
  let dir = in.rel / dist;
  let v = -dir;
  let p = in.xz;
  let open_sky = body.flow.z;
  let white = in.sky.w;
  let room = white * room_at(p, body.flow.w);
  let sun = in.sun;
  let pixel = vec2i(in.position.xy);
  let uv = in.position.xy * frame.size.zw;
  let behind = textureLoad(scene_colour, pixel, 0).rgb;
  let depth_view = max(behind_distance(pixel, uv) - dist, 0.0);

  // WHAT THE FIELD HOLDS HERE.
  let near = slime_near(p);
  let hs = slime_height(p);
  let flow = slime_flow_at(p);
  let s0 = slime_stuff_at(p);
  let e = max(slime.window.z * 0.7, 0.5 * foot);
  let sx = slime_stuff_at(p + vec2f(e, 0.0));
  let sz = slime_stuff_at(p + vec2f(0.0, e));
  let react = s0.r;
  let fine = 1.0 - smoothstep(0.012, 0.05, foot);  // what is a couple of centimetres across shows
  // The rim: how far in front of what stands in it, or of its bank, the surface is here.
  let gap = depth_view * mix(1.0, abs(dir.y) * 2.0, 0.5);
  let lap = 0.5 + 0.5 * sin(t * 1.3 + 6.0 * value_noise(p * 1.1 + vec2f(0.0, t * 0.13)));
  let rim = exp(-gap / (0.045 + 0.04 * lap)) * (1.0 - smoothstep(0.03, 0.2, foot));

  // THE SLOPE: what the flow does, the wind's ripples, the marbling's own relief (a thread stands
  // up a little, a skin wrinkles where the stuff is squeezed together), the froth's edge.
  var slope = hs.yz * 1.6;
  let nr = u32(body.info.z);
  for (var i = 0u; i < nr; i++) {
    let w = ripples[i];
    let k = w.more.y;
    let keep = smoothstep(2.0 * foot, 4.0 * foot, 6.2831853 / k);
    slope += keep * w.dir.z * cos(dot(w.dir.xy, p) - w.dir.w * t + w.more.x) * w.dir.xy;
  }
  let relief = vec3f(0.0, 0.035, 0.03);
  slope += vec2f(dot(sx.rgb - s0.rgb, relief), dot(sz.rgb - s0.rgb, relief)) / e *
           (1.0 - smoothstep(0.1, 0.5, foot));
  // Boiling: the whole surface seethes where it is eating.
  if (react > 0.02) {
    let q = p * 9.0;
    let b0 = value_noise2(q + vec2f(0.0, t * 3.1));
    let b1 = value_noise2(q * 1.9 - vec2f(t * 4.3, 0.0));
    slope += (b0 + b1 - 1.0) * min(react, 1.4) * 0.3;
  }

  // SMALL BUBBLES: the froth, thick where it was thrown up, a line along the rim, a few lazy ones
  // over the open pool by its own rate.
  let own_rate = clamp(body.slime0.w * 0.035, 0.0, 0.16);
  let raft = smoothstep(0.55, 0.95, s0.b) * own_rate * 1.6;
  let froth = clamp(s0.g * (0.75 + 0.5 * s0.b), 0.0, 1.0);
  let crowd = clamp(froth * 1.25 + raft + rim * (0.35 + 0.4 * lap) * step(0.01, own_rate) +
                    0.5 * min(react, 1.0), 0.0, 0.97);
  let small = clamp(body.slime1.x * 0.35, 0.012, 0.03);
  var foam = vec4f(0.0);
  if (crowd > 0.004 && fine > 0.0) {
    let carried = p - flow.yz * 0.25;
    // The fat ones over the middling over the tiny: the first the point is on is the one seen.
    let quick = min(react, 1.0);
    foam = foam_at(carried + 1.3, small * 5.0, own_rate * 1.7 + 0.22 * quick, 0.5 + 2.5 * quick, t);
    if (foam.z < 0.5) {
      foam = foam_at(carried, small * 2.2, crowd * 0.6, 0.8 + 5.0 * quick, t);
    }
    if (foam.z < 0.5 && 2.0 * foot < small) {
      foam = foam_at(carried + 3.7, small * 1.15, crowd, 0.9 + 6.0 * quick, t);
    }
    foam = vec4f(foam.xy * fine, foam.zw);
  }
  let bubbled = foam.z * fine;
  slope = mix(slope, slope * 0.4 + foam.xy * 0.75, bubbled);
  let n = normalize(vec3f(-slope.x, 1.0, -slope.y));
  let cos_v = clamp(dot(n, v), 1e-3, 1.0);

  // THE LIGHT IN IT.
  let light = sun * max(frame.sun.y, 0.0) + in.sky.rgb;
  let glows = slime_glows(slime_luma(light) / (PI * white));
  let own = in.own;
  let hue = in.hue;
  let K = body.absorb.rgb;
  let S = max(body.scatter.rgb, vec3f(1e-4));
  // DOWN INTO IT: three depths of the marbling along the refracted ray, the bright threads
  // hanging in the dark.
  let wave = normalize(vec3f(-slope.x * 0.5, 1.0, -slope.y * 0.5));
  let into_dir = refract(dir, wave, 0.72);
  let shift = into_dir.xz / max(-into_dir.y, 0.25);
  let flat_seen = 1.0 - smoothstep(0.06, 0.3, foot);
  let marble = slime_marble(p, foot);
  let vein_hue = slime_boil(hue, 1.1);
  let own_luma = slime_luma(own);
  // One that bites is black between its threads; a milky one that does not stays milky.
  let bites = smoothstep(0.0, 0.05, own_rate);
  let deep = mix(vec3f(0.5, 0.52, 0.5), vec3f(0.16, 0.28, 0.32), bites);
  var threads = 0.0;
  var tone = vec3f(0.0);
  var left = 1.0;
  for (var j = 0; j < 3; j++) {
    var m = marble;
    if (j > 0) {
      let a = f32(j) * 2.1;
      let turn = mat2x2f(cos(a), sin(a), -sin(a), cos(a));
      let q = p + shift * (0.035 * f32(j * j) + 0.02);
      m = slime_marble_deep(turn * q * (1.0 + 0.17 * f32(j)) + f32(j) * 3.1, foot * 1.5);
    }
    let bright = smoothstep(0.12, 0.88, m.x);
    let there = clamp(0.06 + 0.66 * bright + 0.5 * m.y, 0.0, 0.95);
    // The deep is a dark cold green, a thread its own colour, a seam pale and hot.
    let c = own * mix(deep, vec3f(1.3, 1.3, 0.95), bright) + vein_hue * own_luma * 0.9 * m.y;
    let dim = 1.0 / (1.0 + 0.9 * f32(j));
    tone += left * there * dim * c;
    threads += left * there * dim * (0.45 * bright + 0.9 * m.y);
    left *= 1.0 - there * 0.8;
  }
  tone += left * own * mix(vec3f(0.4), vec3f(0.03, 0.06, 0.08), bites);
  let depths = clamp(slime_luma(tone) / max(own_luma, 1e-4), 0.1, 2.0);
  var inside = tone * light / PI * 1.25;
  // A crest is thin, and light comes through it; a trough looks down into the dark.
  inside *= clamp(1.0 + 5.0 * hs.x + 0.6 * dot(hs.yz, vec2f(0.35, 0.25)), 0.4, 2.2);
  // Its own light hangs in the threads and breathes.
  let breath = 1.0 + body.glow.w * sin(t * 0.7 + value_noise(p * 0.3) * 6.0);
  inside += body.glow.rgb * glows * frame.world.y / kSunLuxCd * breath * (0.18 + 2.6 * threads * threads + 0.5 * threads);
  // A slime that bites glows where it is densest, however little it was given: it answers the
  // room's light in its own colour, so its threads burn in a lit hall and glimmer in a dark one.
  inside += mix(hue, vein_hue, marble.y) * white * glows * bites * breath * 0.24 * threads * threads;

  // WHAT IT DISSOLVED: threads of blood, browning as they are eaten.
  let bled = smoothstep(0.03, 0.5, s0.a * (0.55 + 0.9 * s0.b));
  let stain = mix(kStainEaten, kStainFresh, smoothstep(0.1, 0.55, s0.a));
  inside = mix(inside, stain * light / PI * (0.7 + 0.8 * threads), bled * 0.92);

  // IT EATS: brighter, paler, seething, lit from inside.
  let seethe = 0.55 + 0.9 * value_noise(p * 13.0 + vec2f(t * 2.0, -t * 2.7)) * mix(0.6, 1.0, fine);
  let boil = clamp(react, 0.0, 1.6) * seethe;
  let burn_light = slime_boil(hue, 0.35 + 0.7 * boil) * (white * glows * 0.16 + slime_luma(inside) * 0.6) * boil *
                   (0.45 + 2.2 * foam.w * bubbled + 1.1 * marble.y);

  // The froth's own whiteness, and what a bubble's skin shows: lighter at the top, dark at its foot.
  let pale = mix(vec3f(0.42, 0.72, 0.12), min(own * 3.0, vec3f(0.8)), 0.5);
  let foam_far = crowd * (1.0 - fine);  // too fine to see: its mean
  let foam_share = clamp(froth * (0.08 + 0.6 * bubbled) + (0.15 + 0.8 * foam.w * foam.w) * bubbled + 0.5 * foam_far, 0.0, 0.92);
  // A bubble: its rim a bright ring, its crown thin, the slime showing through.
  let ring = foam.w * foam.w * bubbled;
  let foam_lit = mix(inside * 1.15, pale * light / PI * (0.7 + 0.5 * n.y), 0.2 + 0.8 * max(ring, 0.4 * froth));
  inside = mix(inside, foam_lit, foam_share);
  inside += burn_light;

  // A clear one shows what lies in it.
  let through = exp(-(K + S) * depth_view);
  var into = behind * through + inside * (1.0 - through * (1.0 - foam_share));

  // THE SCUM, riding the marbling: it gathers where the threads do and parts where a body went.
  let light_flat = light / PI;
  let parted = clamp(1.0 - 1.5 * react - 6.0 * abs(hs.x), 0.0, 1.0);
  var cover = 0.0;
  if (body.slime0.z > 0.0) {
    let lumps = fbm(p * 4.0);
    let field = s0.b * 0.42 + lumps * 0.34 + fbm(p * 1.3 + 4.7) * 0.24;
    let edge = 0.86 - body.slime0.z * 0.85;
    cover = smoothstep(edge, edge + 0.1, field) * parted;
    // A skin of its own: clotted, wrinkled along the threads, thin and wet at its edge.
    let clot = 0.5 + 0.55 * lumps + 0.3 * value_noise(p * 23.0) * fine - 0.35 * marble.y;
    let thick = smoothstep(edge + 0.02, edge + 0.3, field);
    into = mix(into, body.scum.rgb * mix(0.45, 1.05, thick) * clot * light_flat, cover * mix(0.75, 1.0, thick));
  }
  let grime = body.slime1.y;
  if (grime > 0.0) {
    // Oil and rust in shreds, drawn out by the flow: the dark between them stays dark.
    let g = fbm(p * 9.0 + 2.3) * 0.55 + (1.0 - s0.b) * 0.25 + value_noise(p * 31.0) * 0.2 * fine;
    let edge = 0.74 - 0.22 * grime;
    let dirt = grime * smoothstep(edge, edge + 0.12, g) * parted;
    into = mix(into, mix(vec3f(0.02, 0.016, 0.01), body.scum.rgb, 0.45 * g) * light_flat, dirt * 0.75);
    cover = max(cover, dirt * 0.4);
  }
  // Floating bits, each in its own cell, bobbing with the flow and gone where it boils.
  let debris = body.slime1.z;
  if (debris > 0.0) {
    let cell = inverseSqrt(debris);
    let rides = p - body.flow.xy * t - flow.yz * 0.6;
    let q = rides / cell;
    // One reaches 0.23 of a cell at the most: only the cells that near can hold it.
    let k0 = vec2i(floor(q - 0.23));
    let k1 = vec2i(floor(q + 0.23));
    var fleck = 0.0;
    var shade = 0.0;
    for (var ky = k0.y; ky <= k1.y; ky++) {
      for (var kx = k0.x; kx <= k1.x; kx++) {
        let kk = vec2i(kx, ky);
        let h = hash2(kk);
        let h2 = hash2(kk + vec2i(71, 13));
        let ang = h2.x * 6.2831853 + 0.15 * sin(t * 0.4 + h.x * 9.0);
        let axis = vec2f(cos(ang), sin(ang));
        let rel = rides - (vec2f(kk) + h) * cell;
        let size = cell * (0.05 + 0.12 * h2.y);
        let along = dot(rel, axis) / size;
        let across = dot(rel, vec2f(-axis.y, axis.x)) / (size * (0.15 + 0.4 * h.y));
        let round = along * along + across * across;
        if (round > 1.7) {
          continue;
        }
        // Gnawed: no two alike, and none whole.
        let gnawed = value_noise(vec2f(along, across) * 1.7 + h * 57.0) * 1.1 +
                     value_noise(vec2f(along, across) * 5.0 + h2 * 31.0) * 0.5;
        let inside_it = 1.0 - smoothstep(0.55, 0.95, round + gnawed - 0.35);
        if (inside_it > fleck) {
          fleck = inside_it;
          shade = h2.y;
        }
      }
    }
    fleck *= parted;
    into = mix(into, mix(vec3f(0.02, 0.018, 0.01), vec3f(0.09, 0.07, 0.03), shade) * light_flat, fleck);
    // Its edge is being eaten.
    into += slime_boil(hue, 0.4) * slime_luma(inside) * 5.0 * fleck * (1.0 - fleck) * step(0.01, own_rate);
    cover = max(cover, fleck);
  }
  // Where it touches a wall or a thing standing in it: a bright fizzing line over a dark wet one.
  into *= mix(0.55, 1.0, smoothstep(0.0, 0.02, gap));
  into += slime_boil(hue, 0.5) * (slime_luma(inside) * 0.7 + white * glows * 0.015) * rim * (0.3 + 0.9 * bubbled) *
          step(0.01, own_rate);

  // THE GLOSS.
  let rough = clamp(mix(body.slime0.x, 0.75, max(cover, 0.55 * foam_share)), 0.03, 1.0);
  let r = reflect(dir, n);
  let r_up = normalize(vec3f(r.x, max(r.y, 0.01), r.z));
  var mirror = mix(room_mirror(r_up, room), sky_luminance(r_up), open_sky);
  let fr = fresnel(cos_v, 0.045) * (1.0 - 0.8 * rough);
  // Looked down on it mirrors next to nothing, and the room's own light stands for it.
  let mirrors = (1.0 - smoothstep(0.2, 0.4, rough)) * smoothstep(0.048, 0.075, fr);
  if (mirrors > 0.0) {
    let seen_in = scene_mirror(in.rel, r);
    mirror = mix(mirror, seen_in.rgb, seen_in.a * mirrors);
  }
  var tint = vec3f(1.0);
  if (body.slime0.y > 0.0) {
    let d = body.slime0.y * (0.75 + 0.5 * s0.b);
    let oily = smoothstep(0.3, 0.7, value_noise(p * 0.5 + 9.1) * 0.5 + 0.5 * s0.b) * (1.0 - cover);
    // Its bands are finer than a far pixel, which shows their mean: no colour.
    tint = mix(vec3f(1.0), film_tint(d, cos_v), 0.4 * oily * (1.0 - smoothstep(0.01, 0.06, foot)));
  }
  let sunny = sun.y > 0.0;
  var spec = vec3f(0.0);
  if (sunny) {
    spec = sun * ggx(n, v, frame.sun.xyz, max(rough, 0.05), 0.045);
  }
  let wet = Surface(min(own * depths * min(depths, 1.0), vec3f(0.9)), max(rough, 0.09), 0.0, 0.6, 0.0, 0.0);
  let lamps = held(local_lights(wet, in.rel, n, v, in.position.xyz), white * 5.0);
  var c = mix(into, mirror * tint, fr * (1.0 - cover) * (1.0 - 0.7 * bubbled)) + spec * tint + lamps;

  // THE DOMES, true spheres out of the surface.
  let px = foot / dist * max(abs(dir.y), 0.05);
  let dome = dome_at(dir, dist, in.rel.y, max(px, frame.size.w * 1.2));
  if (dome.hit > 0.0) {
    let m = dome.n;
    let cs = clamp(dot(m, v), 0.02, 1.0);
    // THE FILM. Seen through its crown it is thin and the dark hollow shows; toward its outline
    // the ray runs along it, and it is a bright ring of the stuff, lit through from behind. It
    // drains as it stands, so the crown clears first, takes an oil's colours and goes.
    let streak = value_noise(vec2f(atan2(m.z, m.x) * 3.0, m.y * 5.0 - t * 0.6) + dome.id * 31.0);
    let film = mix(0.62, 0.10, dome.thin * smoothstep(0.0, 0.9, m.y)) * (0.7 + 0.6 * streak);
    let dense = clamp(1.0 - pow(1.0 - film, 0.8 / max(cs, 0.1)), 0.0, 0.97);
    let around = (1.0 - cs) * (1.0 - cs);
    let skin = (own * mix(0.7, 2.6, around) + vein_hue * own_luma * 2.2 * around) * light / PI *
                   (0.7 + 0.5 * m.y) +
               body.glow.rgb * glows * frame.world.y / kSunLuxCd * (1.0 + 5.0 * around);
    let hollow = c * mix(0.16, 0.5, dome.thin);
    let rm = reflect(dir, m);
    let rmu = normalize(vec3f(rm.x, max(rm.y, 0.02), rm.z));
    var shine = mix(room_mirror(rmu, room), sky_luminance(rmu), open_sky);
    // The room's bright side in its shoulder, a window's shape.
    shine += light / PI * 1.4 * smoothstep(0.86, 0.93, dot(m, normalize(vec3f(0.45, 0.8, -0.35))));
    let colours = mix(vec3f(1.0), film_tint(180.0 + 420.0 * (1.0 - dome.thin) + 120.0 * streak, cs),
                      0.7 * dome.thin);
    let ff = fresnel(cs, 0.08);
    let glint = Surface(own * 0.5, 0.09, 0.0, 0.8, 0.0, 0.0);
    let lit = held(local_lights(glint, dir * dome.hit, m, v, in.position.xyz), white * 5.0);
    var over = mix(hollow, skin, dense) * (1.0 - ff) + shine * colours * ff * 1.6 + lit;
    if (sunny) {
      over += sun * ggx(m, v, frame.sun.xyz, 0.06, 0.05);
    }
    c = mix(c, over, dome.cover);
  }

  let feather = smoothstep(0.0, 0.012, depth_view);
  c = mix(behind, c, feather);
  var out: FragmentOut;
  out.colour = vec4f(haze(min(c, vec3f(60000.0)), uv, dist), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.rel, 1.0), in.position.xy), 0.0, 0.0);
  return out;
}
