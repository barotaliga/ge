// SLIME, AND THE AIR OVER ANY LIQUID (render/liquid.hpp; docs/liquids.md § Drawn): a slime's flat
// surface drawn over the opaque scene by its look, a grid of quads over its box at its level (its
// ripples lifting its vertices). A lava's surface is render/lava.wgsl.
//
// SLIME: a turbid volume; its own colour the Kubelka-Munk reflectance of a thick layer from K
// and S, the scene behind seen through exp(-(K + S) d), a scum over it, ripples, bubbles that
// swell and burst into rings, an oily film's interference colours on its reflection, its gloss
// and its own glow; the scene mirrored in it (`scene_mirror`).
//
// THE AIR (`fs_air`): a box over the body, its gas, and over a lava what is seen across the lake
// drawn again through the rays its hot air bends.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/liquid_body.wgsl"
#include "render/wgsl/liquid_light.wgsl"
#include "render/wgsl/liquid_heat.wgsl"
#include "render/wgsl/liquid_wade.wgsl"

override kGrid: u32 = 96u;

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) xz: vec2f,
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
  let xz = mix(body.box.xy, body.box.zw, g);
  let y = body.info.x + ripple_height(xz, frame.time.x) + wade_at(xz, frame.time.x, 0.0, false).x;
  var out: VertexOut;
  out.rel = vec3f(xz.x, y, xz.y) - frame.eye.xyz;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.xz = xz;
  return out;
}

// A grimy pool's dirt: silt and rot, a dark brown.
const kGrimeAlbedo = vec3f(0.05, 0.04, 0.025);

// One layer of bubbles at plan `p` in cells of `cell` m: the dome's height and slope (xyz: h,
// dh/dx, dh/dz) and how near its rim the point is (w, 1 at the rim); the rings of burst bubbles
// add their slope to yz. Each cell blows one bubble every 1 / (rate cell^2) s, at a point of its
// own each time, which swells over the first part of its period and bursts into a ring.
fn bubbles_at(p: vec2f, t: f32, cell: f32, size: f32, rate: f32) -> vec4f {
  let q = p / cell;
  let i = vec2i(floor(q));
  var out = vec4f(0.0);
  for (var y = -1; y <= 1; y++) {
    for (var x = -1; x <= 1; x++) {
      let c = i + vec2i(x, y);
      let h = hash2(c);
      let h2 = hash2(c + vec2i(57, 113));
      let period = 1.0 / max(rate * cell * cell, 1e-4);
      let s = t / period + h.x;
      let k = floor(s);
      let ph = fract(s);
      let at = (vec2f(c) + 0.2 + 0.6 * hash2(c + vec2i(i32(k), 7))) * cell;
      let d = p - at;
      let dist = max(length(d), 1e-5);
      let life = 0.25 + 0.5 * h2.x;
      if (ph < life) {
        let r = size * (0.4 + 0.6 * h2.y) * sqrt(ph / life);
        if (dist < r) {
          let hh = sqrt(r * r - dist * dist);
          let lift = 0.7;
          out.x = max(out.x, lift * hh);
          out.y += -lift * d.x / max(hh, 0.08 * r);
          out.z += -lift * d.y / max(hh, 0.08 * r);
          out.w = max(out.w, smoothstep(0.6 * r, r, dist));
        }
      } else {
        // The ring: a raised crest running out from the burst and dying away.
        let since = (ph - life) * period;
        let radius = size * (1.0 + 6.0 * since);
        let width = 0.35 * size;
        let u = (dist - radius) / width;
        let a = 0.25 * size * exp(-since * 2.5);
        let slope = a * exp(-u * u) * (-2.0 * u / width);
        out.y += slope * d.x / dist;
        out.z += slope * d.y / dist;
      }
    }
  }
  return out;
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let foot = max(length(dpdx(in.xz)), length(dpdy(in.xz)));
  if (any(in.xz < body.box.xy) || any(in.xz > body.box.zw)) {
    discard;
  }
  let t = frame.time.x;
  let dist = length(in.rel);
  let v = -in.rel / dist;
  let world_y = in.rel.y + frame.eye.y;
  // A body under a roof sees the sky through `open` of its dome and the room's light, a share of
  // a white face's, over the rest (flow.z, flow.w).
  let open_sky = body.flow.z;
  let room = vec3f(white_luminance() * body.flow.w);
  let sun = sun_light(world_y, in.xz) * step(0.0, frame.sun.y) * open_sky;
  let pixel = vec2i(in.position.xy);
  let uv = in.position.xy * frame.size.zw;
  let depth_view = max(behind_distance(pixel, uv) - dist, 0.0);
  let feather = smoothstep(0.0, 0.04, depth_view);

  var slope = vec2f(0.0);
  let nr = u32(body.info.z);
  for (var i = 0u; i < nr; i++) {
    let w = ripples[i];
    let k = w.more.y;
    let keep = smoothstep(2.0 * foot, 4.0 * foot, 6.2831853 / k);
    let phi = dot(w.dir.xy, in.xz) - w.dir.w * t + w.more.x;
    slope += keep * w.dir.z * cos(phi) * w.dir.xy;
  }
  // The bubbles: two sizes, faded where they are under a few pixels.
  let size = body.slime1.x;
  let rate = body.slime0.w;
  var dome = 0.0;
  var rim = 0.0;
  if (rate > 0.0) {
    let b1 = bubbles_at(in.xz, t, size * 6.0, size, rate * 0.5);
    let b2 = bubbles_at(in.xz + vec2f(3.7, 1.9), t * 1.13, size * 3.5, size * 0.45, rate * 0.5);
    let seen1 = smoothstep(2.0 * foot, 4.0 * foot, size);
    let seen2 = smoothstep(2.0 * foot, 4.0 * foot, 0.45 * size);
    slope += b1.yz * seen1 + b2.yz * seen2;
    dome = max(step(1e-6, b1.x) * seen1, step(1e-6, b2.x) * seen2);
    rim = max(b1.w * seen1, b2.w * seen2);
  }
  // The waders' furrows, bows and rings: their slope from the height's change across the pixel's
  // quad (as lava's), never steeper than a footprint's relief allows.
  let wade = wade_at(in.xz, t, foot, true);
  var wade_slope = vec2f(0.0);
  let ax = dpdx(in.xz);
  let ay = dpdy(in.xz);
  let hx = dpdx(wade.x);
  let hy = dpdy(wade.x);
  let det = ax.x * ay.y - ax.y * ay.x;
  if (abs(det) > 1e-12) {
    let g = vec2f(hx * ay.y - hy * ax.y, hy * ax.x - hx * ay.x) / det;
    wade_slope = g * min(1.0, 2.0 / max(length(g), 1e-6));
    slope += wade_slope;
  }
  // What floats is pushed off the furrow.
  let parted = 1.0 - 0.9 * wade.z;
  let n0 = vec3f(0.0, 1.0, 0.0);
  let n = normalize(vec3f(-slope.x, 1.0, -slope.y));
  let cos_v = max(dot(n, v), 1e-3);
  // The marbling: the stuff's strength varies in slow swirls carried on the flow.
  let drift = in.xz - body.flow.xy * t;
  let swirl = fbm(drift * 0.15 + vec2f(0.0, t * 0.004));
  let marble = 0.7 + 0.6 * fbm(drift * 0.45 + 2.5 * vec2f(swirl, -swirl));
  // The volume's own colour (Kubelka-Munk) and what is seen through it.
  let K = body.absorb.rgb * marble;
  let S = max(body.scatter.rgb, vec3f(1e-4));
  let ks = K / S;
  let own = 1.0 + ks - sqrt(ks * ks + 2.0 * ks);
  let through = exp(-(K + S) * depth_view);
  let seen = textureLoad(scene_colour, pixel, 0).rgb;
  let light = sun * max(frame.sun.y, 0.0) + sky_irradiance(vec3f(0.0, 1.0, 0.0)) * open_sky +
              room * PI;
  let body_colour = own * (1.0 - through) * light / PI;
  var into = seen * through + body_colour;
  // A wader's furrow and its lips shaded as a room's light from overhead sees them (the turbid
  // stuff scatters what the tilt sends it), the trough darker where the layer is churned.
  if (body.wade0.x >= 0.5) {
    let up = normalize(vec3f(0.35, 1.0, 0.25));
    let tilt = dot(normalize(vec3f(-wade_slope.x, 1.0, -wade_slope.y)), up) / dot(n0, up);
    into *= clamp(1.0 + 4.0 * (tilt - 1.0), 0.35, 1.8) * (1.0 - 0.45 * wade.z);
  }
  // A bubble's skin is thinner than the pool, so its dome is a little lighter, and darker where
  // it meets the surface.
  into *= 1.0 + dome * (0.5 - 1.1 * rim);
  // The scum: patches drifting with the surface's flow.
  let scum_field = fbm(drift * 0.9) * 0.7 + fbm(drift * 4.0) * 0.3;
  let scum = body.slime0.z * smoothstep(1.0 - body.slime0.z - 0.05, 1.0 - body.slime0.z + 0.1,
                                        scum_field) / max(body.slime0.z, 1e-3);
  let scum_share = clamp(scum, 0.0, 1.0) * step(1e-3, body.slime0.z) * parted;
  let scum_lit = body.scum.rgb *
                 (sun * max(dot(n0, frame.sun.xyz), 0.0) + sky_irradiance(n0) * open_sky + room * PI) /
                 PI;
  into = mix(into, scum_lit, scum_share);
  // The grime: silt and rot mottled over the whole pool, darker than the scum and matte.
  var cover = scum_share;
  let light_flat = (sun * max(dot(n0, frame.sun.xyz), 0.0) + sky_irradiance(n0) * open_sky +
                    room * PI) / PI;
  let grime = body.slime1.y;
  if (grime > 0.0) {
    let g = fbm(drift * 2.3 + vec2f(5.1, 7.7)) * 0.6 + fbm(drift * 11.0) * 0.4;
    let dirt = grime * smoothstep(0.55 - 0.5 * grime, 0.85 - 0.3 * grime, g) * parted;
    let grime_albedo = mix(kGrimeAlbedo, body.scum.rgb, 0.3 * g);
    into = mix(into, grime_albedo * light_flat, dirt * 0.95);
    cover = max(cover, dirt * 0.8);
  }
  // The debris: twigs, leaves and clumps afloat, drifting with the surface; `slime1.z` a square
  // metre's, each in its own cell, turned and stretched by its hash, faded under a pixel.
  let debris = body.slime1.z;
  if (debris > 0.0) {
    let cell = inverseSqrt(debris);
    let q = drift / cell;
    let k = vec2i(floor(q));
    var fleck = 0.0;
    var fleck_shade = 0.0;
    for (var dy = -1; dy <= 1; dy++) {
      for (var dx = -1; dx <= 1; dx++) {
        let kk = k + vec2i(dx, dy);
        let h = hash2(kk);
        let h2 = hash2(kk + vec2i(71, 13));
        let centre = (vec2f(kk) + h) * cell;
        let ang = h2.x * 6.2831853;
        let axis = vec2f(cos(ang), sin(ang));
        let rel = drift - centre;
        let size = cell * (0.05 + 0.12 * h2.y);
        let along = dot(rel, axis) / size;
        let across = dot(rel, vec2f(-axis.y, axis.x)) / (size * (0.18 + 0.6 * h.y));
        let r2 = along * along + across * across;
        let inside = 1.0 - smoothstep(0.7, 1.0, r2);
        if (inside > fleck) {
          fleck = inside;
          fleck_shade = h2.y;
        }
      }
    }
    let debris_albedo = mix(vec3f(0.035, 0.03, 0.02), vec3f(0.16, 0.12, 0.06), fleck_shade);
    fleck *= parted;
    into = mix(into, debris_albedo * light_flat, fleck);
    cover = max(cover, fleck);
  }
  // The glow: its own light, pulsing slowly, brighter in the bubbles.
  // Stirred by a wader, it glows brighter along the furrow.
  let pulse = (1.0 + body.glow.w * (sin(t * 0.7 + fbm(in.xz * 0.3) * 6.0) * 0.5 + 0.6 * dome)) *
              (1.0 + 0.5 * wade.z);
  into += body.glow.rgb * pulse * (1.0 - cover) * frame.world.y / kSunLuxCd;
  // The reflection: the sky's, tinted by the film's interference where an oily film lies.
  let rough = mix(body.slime0.x, 0.8, cover);
  let r = reflect(-v, n);
  var mirror = mix(room, sky_luminance(normalize(vec3f(r.x, max(r.y, 0.01), r.z))), open_sky);
  let seen_in = scene_mirror(in.rel, r);
  mirror = mix(mirror, seen_in.rgb, seen_in.a * (1.0 - smoothstep(0.1, 0.3, rough)));
  var tint = vec3f(1.0);
  var tint_spec = vec3f(1.0);
  if (body.slime0.y > 0.0) {
    // The oil lies in patches, a few hundred nm thick, its colours a sheen over the reflection.
    let d = body.slime0.y * (0.6 + 0.8 * fbm(drift * 0.35 + vec2f(t * 0.01, 0.0)));
    let oily = smoothstep(0.42, 0.62, fbm(drift * 0.12 + vec2f(9.1, 3.3))) * (1.0 - cover);
    let film = film_tint(d, cos_v);
    tint = mix(vec3f(1.0), film, 0.55 * oily);
    tint_spec = mix(vec3f(1.0), film, 0.3 * oily);
  }
  let f = fresnel(cos_v, 0.03) * (1.0 - 0.8 * rough);
  let spec = sun * ggx(n, v, frame.sun.xyz, max(rough, 0.03), 0.03) * (1.0 - cover);
  // A bubble's wet skin is smoother than the pool's surface: a small sharp highlight.
  let sparkle = sun * ggx(n, v, frame.sun.xyz, 0.05, 0.03) * dome * (1.0 - cover);
  var c = mix(into, mirror * tint, f * (1.0 - cover)) + (spec + sparkle) * tint_spec;
  c = mix(textureLoad(scene_colour, pixel, 0).rgb, c, feather);
  var out: FragmentOut;
  out.colour = vec4f(haze(c, uv, dist), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.rel, 1.0), in.position.xy), 0.0, 0.0);
  return out;
}

// THE AIR'S BOX: the layer over the body, 36 corners of its six faces.
struct ShimmerOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
}

@vertex
fn vs_shimmer(@builtin(vertex_index) vid: u32) -> ShimmerOut {
  // Each face wound the same way seen from outside, so the pipeline draws only the far ones: one
  // fragment a pixel, from outside the box or in it.
  let quads = array<vec4u, 6>(vec4u(0u, 4u, 6u, 2u), vec4u(1u, 3u, 7u, 5u), vec4u(0u, 1u, 5u, 4u),
                              vec4u(2u, 6u, 7u, 3u), vec4u(0u, 2u, 3u, 1u), vec4u(4u, 5u, 7u, 6u));
  let q = quads[vid / 6u];
  let k = array<u32, 6>(q.x, q.y, q.z, q.x, q.z, q.w)[vid % 6u];
  let bit = vec3f(f32(k & 1u), f32((k >> 1u) & 1u), f32((k >> 2u) & 1u));
  let w = vec3f(mix(body.box.x, body.box.z, bit.x), body.info.x + kShimmerHeight * bit.y,
                mix(body.box.y, body.box.w, bit.z));
  var out: ShimmerOut;
  out.rel = w - frame.eye.xyz;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  return out;
}

// Whether the camera-relative ray `dir` meets the melt's surface inside the box before `d`.
fn meets_melt(dir: vec3f, lo: vec3f, hi: vec3f, d: f32) -> bool {
  if (dir.y >= 0.0) {
    return false;
  }
  let tl = lo.y / dir.y;
  let q = dir * tl;
  return tl < d && q.x > lo.x && q.x < hi.x && q.z > lo.z && q.z < hi.z;
}

// THE AIR OVER IT, one fragment a pixel. The gas along the ray, from where it enters the box to
// the scene or the surface: its wisps a slow noise drifting over the surface read once at the
// ray's lowest stretch, the plumes of the stirs adding their own; lit by the room and the open sky
// as a face of its albedo is, and from below by the body's own glow. Then, over lava, what is seen
// across the lake again through the ray bent by the hot air it crossed, the gas over it, opaque. A
// pixel where the ray meets the melt is the surface's own (fs_main bends its own ray) and takes
// the gas alone; a bent ray that lands on the melt or on something nearer than the layer keeps the
// pixel as it was.
struct AirOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_air(in: ShimmerOut) -> AirOut {
  let pixel = vec2i(in.position.xy);
  let uv = in.position.xy * frame.size.zw;
  let dir = normalize(in.rel);
  let lo = vec3f(body.box.x, body.info.x, body.box.y) - frame.eye.xyz;
  let hi = vec3f(body.box.z, body.info.x + kShimmerHeight, body.box.w) - frame.eye.xyz;
  let inv = 1.0 / select(dir, vec3f(1e-6), abs(dir) < vec3f(1e-6));
  let ta = lo * inv;
  let tb = hi * inv;
  let near = min(ta, tb);
  let far = max(ta, tb);
  let t0 = max(max(max(near.x, near.y), near.z), 0.0);
  let d = behind_distance(pixel, uv);
  let t1 = min(min(min(far.x, far.y), far.z), d);
  if (t1 <= t0) {
    discard;
  }
  let t = frame.time.x;
  let low = mix(t0, t1, select(0.3, 0.7, dir.y < 0.0));
  let w = frame.eye.xyz + dir * low;
  // The plumes once: their heat for the haze, their smoke for the gas.
  var heat = covered_layer(dir, t0, t1, kHeatScale);
  var tau_stirs = 0.0;
  let stirs = u32(body.fume.w);
  for (var k = 0u; k < stirs; k++) {
    let plume = air_plume(dir, t0, t1, k);
    heat += kStirHeat * body.stirs[k].w * plume;
    tau_stirs += kStirSmoke * body.stir_smoke[k].x * plume;
  }
  var alpha = 0.0;
  var c = vec3f(0.0);
  // The gas's most along the ray (its wisps at their thickest): under a 512th of cover it is not
  // lit or drawn.
  let layer = covered_layer(dir, t0, t1, body.fume.y);
  let thick = body.fume.x * layer * 2.4 +
              body.fume_light.w * tau_stirs * 1.55;
  if (thick > 1.0 / 512.0) {
    let drift = body.fume.z * t;
    let n = value_noise(w.xz * 0.7 + vec2f(drift, 0.31 * drift)) *
            (0.5 + value_noise(w.xz * 1.9 - vec2f(0.6 * drift, drift) + w.y * 0.8));
    let tau = body.fume.x * layer * (0.2 + 2.2 * n) +
              body.fume_light.w * tau_stirs * (0.55 + n);
    alpha = 1.0 - exp(-tau);
    let over = max(w.y - body.info.x, 0.0);
    let room = white_luminance() * (body.flow.w + 0.6 * body.flow.z);
    let light = vec3f(room) + body.fume_light.rgb * (body.fume_albedo.w * exp(-over / 1.5));
    c = min(body.fume_albedo.rgb * light, vec3f(60000.0));
  }
  var out: AirOut;
  out.motion = vec4f(0.0);
  // A bend under a third of a pixel moves nothing: such a pixel (the air thin, high over the melt)
  // reads no noise and no scene. The cells push at most 1 rad per rad of bend.
  let px_per_rad = length(vec3f(frame.view_proj[0].y, frame.view_proj[1].y, frame.view_proj[2].y)) *
                   0.5 * frame.size.y;
  let bends = heat * body.fx.y * px_per_rad > 0.33;
  if (bends && body.fx.y > 0.0 && body.info.y == 0.0 && !meets_melt(dir, lo, hi, d)) {
    let dir2 = bent(dir, shimmer_cell(w, t) * heat * body.fx.y);
    let clip = frame.view_proj * vec4f(dir2 * min(d, 1e4), 1.0);
    var pick = pixel;
    if (clip.w > 1e-4) {
      let uv2 = vec2f(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5);
      if (all(uv2 >= vec2f(0.0)) && all(uv2 < vec2f(1.0))) {
        let p2 = vec2i(uv2 * frame.size.xy);
        let d2 = behind_distance(p2, uv2);
        if (d2 > t0 && !meets_melt(dir2, lo, hi, d2)) {
          pick = p2;
        }
      }
    }
    out.colour = vec4f(textureLoad(scene_colour, pick, 0).rgb * (1.0 - alpha) + c * alpha, 1.0);
    return out;
  }
  if (alpha < 1.0 / 512.0) {
    discard;
  }
  out.colour = vec4f(c * alpha, alpha);
  return out;
}
