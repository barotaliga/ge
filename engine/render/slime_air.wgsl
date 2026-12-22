// THE ACID'S VAPOUR (render/slime.hpp; docs/liquids.md § The acid): the gas over a body of slime,
// one box over it, one fragment a pixel. Ten stretches of the ray through the gas: a layer that
// clings to the surface and rolls over it on the pool's own flow, torn into wisps by a noise that
// rises, thick and tall over a place that is eating something (the field's reaction), and a plume
// over every body that stirs it. Lit by the room, the lamps and the glow under it.
//
// ge:summary WGSL: the acid's vapour: a rolling layer, thick over what is being eaten, and plumes
// ge:keywords render slime acid vapour fumes gas wisps plume reaction march fs_air wgsl
// ge:skill render water
// ge:test tests/render_slime_field_test.cpp
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/liquid_body.wgsl"
#include "render/wgsl/liquid_light.wgsl"
#include "render/wgsl/slime_read.wgsl"

struct AirVertex {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) @interpolate(flat) hue: vec3f,
  @location(2) @interpolate(flat) white: f32,
}

@vertex
fn vs_air(@builtin(vertex_index) vid: u32) -> AirVertex {
  // Each face wound the same way seen from outside, so the pipeline draws only the far ones.
  let quads = array<vec4u, 6>(vec4u(0u, 4u, 6u, 2u), vec4u(1u, 3u, 7u, 5u), vec4u(0u, 1u, 5u, 4u),
                              vec4u(2u, 6u, 7u, 3u), vec4u(0u, 2u, 3u, 1u), vec4u(4u, 5u, 7u, 6u));
  let q = quads[vid / 6u];
  let k = array<u32, 6>(q.x, q.y, q.z, q.x, q.z, q.w)[vid % 6u];
  let bit = vec3f(f32(k & 1u), f32((k >> 1u) & 1u), f32((k >> 2u) & 1u));
  let w = vec3f(mix(body.box.x, body.box.z, bit.x), body.info.x + kShimmerHeight * bit.y,
                mix(body.box.y, body.box.w, bit.z));
  var out: AirVertex;
  out.rel = w - frame.eye.xyz;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.hue = slime_hue();
  out.white = white_luminance();
  return out;
}

// A layer's weight over a straight stretch `step_m` long whose ends stand `ha` and `hb` over the
// surface: the integral of exp(-h / scale), exact, so a long stretch shows no grain.
fn layer_over(ha: f32, hb: f32, scale: f32, step_m: f32) -> f32 {
  let d = (hb - ha) / scale;
  let e = exp(-ha / scale);
  if (abs(d) < 0.02) {
    return e * step_m * (1.0 - 0.5 * d);
  }
  return e * step_m * (1.0 - exp(-d)) / d;
}

// The pigment's curls with their edges gone, the mean of four cells by four: a thread is sharp, and
// read as it is the gas would draw it as a line on whatever wall stands in it.
fn soft_curl(p: vec2f) -> f32 {
  let e = slime.window.z;
  return 0.25 * (slime_curl(p + vec2f(e, e)) + slime_curl(p + vec2f(-e, e)) +
                 slime_curl(p + vec2f(e, -e)) + slime_curl(p - vec2f(e, e)));
}

// How many stretches a ray is cut in: over calm slime, and over any that reacts.
const kStretches = vec2i(5, 9);
const kPlumeScale = 0.7;   // m: how high a reaction's vapour stands
const kPlumeGas = 0.95;    // 1/m: its extinction at the surface at a reaction of 1
const kStirSmoke = 1.2;    // 1/m: a stir's plume at its axis, at full smoke

@fragment
fn fs_air(in: AirVertex) -> FragmentOut {
  let pixel = vec2i(in.position.xy);
  let uv = in.position.xy * frame.size.zw;
  let dir = normalize(in.rel);
  let n = u32(body.fume.w);
  let base = body.fume.x * body.fume_light.w;
  let most = min(slime.info.w + 0.15, 1.6);  // the most any of it reacts, froth counted
  let plume = kPlumeScale * (0.5 + 0.5 * most);
  // Over this height the gas is too thin to see, and no ray looks for it.
  let top = min(select(max(body.fume.y * log(max(base * 1000.0, 1.0)),
                           plume * log(max(kPlumeGas * most * 400.0, 1.0))), kShimmerHeight, n > 0u),
                kShimmerHeight);
  let lo = vec3f(body.box.x, body.info.x, body.box.y) - frame.eye.xyz;
  let hi = vec3f(body.box.z, body.info.x + top, body.box.w) - frame.eye.xyz;
  let inv = 1.0 / select(dir, vec3f(1e-6), abs(dir) < vec3f(1e-6));
  let ta = lo * inv;
  let tb = hi * inv;
  let near = min(ta, tb);
  let far = max(ta, tb);
  let t0 = max(max(max(near.x, near.y), near.z), 0.0);
  let t1 = min(min(min(far.x, far.y), far.z), behind_distance(pixel, uv));
  if (t1 <= t0) {
    discard;
  }
  let t = frame.time.x;
  // Stretches that shrink toward the end nearer the surface: most of the gas lies on it.
  let ha = frame.eye.y + dir.y * t0 - body.info.x;
  let hb = frame.eye.y + dir.y * t1 - body.info.x;
  let down = hb < ha;
  var tau_all = 0.0;
  var clear = 1.0;
  var c = vec3f(0.0);
  let white = in.white;
  let rough_light = vec3f(white * (body.flow.w + 0.6 * body.flow.z));
  let hue = in.hue;
  let eye_h = frame.eye.y - body.info.x;
  let stretches = select(kStretches.x, kStretches.y, slime.info.w > 0.05);
  for (var k = 0; k < stretches; k++) {
    let u0 = f32(k) / f32(stretches);
    let u1 = f32(k + 1) / f32(stretches);
    let from_m = select(t0 + (t1 - t0) * u0 * u0, t1 - (t1 - t0) * (1.0 - u0) * (1.0 - u0), down);
    let to_m = select(t0 + (t1 - t0) * u1 * u1, t1 - (t1 - t0) * (1.0 - u1) * (1.0 - u1), down);
    let step_m = to_m - from_m;
    let h0 = max(eye_h + dir.y * from_m, 0.0);
    let h1 = max(eye_h + dir.y * to_m, 0.0);
    // Its middle, the same for every pixel: the stretches are exact and what they read is smooth, so
    // there is no joint to hide in grain.
    let um = 0.5 * (u0 + u1);
    let at = select(t0 + (t1 - t0) * um * um, t1 - (t1 - t0) * (1.0 - um) * (1.0 - um), down);
    let rel = dir * at;
    let w = rel + frame.eye.xyz;
    let h = max(w.y - body.info.x, 0.0);
    // The most there could be of it at this height: too little to see, and nothing is read for it.
    let thin = layer_over(h0, h1, body.fume.y, step_m);
    if (n == 0u && base * thin * 3.35 + kPlumeGas * most * 1.4 * layer_over(h0, h1, plume, step_m) < 0.003) {
      continue;
    }
    let share = cover_at(rel.xz);
    if (share <= 0.0) {
      continue;
    }
    let flow = slime_flow_at(w.xz);
    let ride = w.xz - flow.yz * 1.5;
    // Wisps: the marbling's own curls seen twice over, sliding over one another and drawn upward.
    let drift = body.fume.z * t;
    // A stretch longer than a curl is across would catch it by chance: it has the curls' mean.
    let k0 = 1.0 - smoothstep(0.8, 2.4, step_m);
    let k1 = 1.0 - smoothstep(0.12, 0.45, step_m);
    var w0 = 0.5;
    var w1 = 0.5;
    if (k0 > 0.0) {
      w0 = mix(0.5, soft_curl(ride * 0.55 + vec2f(drift, -h * 0.7 + 0.4 * drift)), k0);
    }
    if (k1 > 0.0) {
      w1 = mix(0.5, soft_curl(ride * 1.1 - vec2f(0.7 * drift, h * 1.5 + t * 0.2)), k1);
    }
    // What rises off a reaction leans and curls the more the higher it is.
    let lean = (vec2f(w0, w1) - 0.5) * (0.15 + 1.1 * h);
    var s = vec2f(0.0);
    if (step_m > 0.3) {
      // A long stretch crosses more than one place says: one in each half of it.
      let half_m = dir.xz * step_m * 0.25;
      s = 0.5 * (slime_stuff_at(w.xz - half_m + lean).rg + slime_stuff_at(w.xz + half_m - lean).rg);
    } else {
      s = slime_stuff_at(w.xz + lean).rg;
    }
    let eaten = min(s.r + 0.35 * s.g, 1.6);
    let wisp = smoothstep(0.3, 0.8, 0.6 * w0 + 0.4 * w1);
    var tau = base * thin * (0.15 + 3.2 * wisp);
    if (eaten > 0.01) {
      tau += kPlumeGas * eaten * (0.1 + 1.3 * wisp) * step(1e-4, body.fume_light.w) *
             layer_over(h0, h1, kPlumeScale * (0.5 + 0.5 * eaten), step_m);
    }
    for (var i = 0u; i < n; i++) {
      let st = body.stirs[i];
      let o = w.xz - st.xy + vec2f(w0 - 0.5, w1 - 0.5) * (0.3 + 0.5 * h);
      tau += step_m * kStirSmoke * body.stir_smoke[i].x * exp(-dot(o, o) / (st.z * st.z) - h / kStirScale) *
             (0.3 + 1.5 * wisp) * body.fume_light.w;
    }
    tau *= share;
    if (tau <= 0.0) {
      continue;
    }
    let through = exp(-tau);
    // Lit by the room; from below by the pool's own light and by what boils.
    let below = body.fume_light.rgb * (8.0 * body.fume_albedo.w * frame.world.y / kSunLuxCd) * exp(-h / 0.8) +
                slime_boil(hue, eaten) * white * 0.16 * min(eaten, 1.2) * exp(-h / 0.35);
    c += clear * (1.0 - through) * (body.fume_albedo.rgb * rough_light + below);
    clear *= through;
    tau_all += tau;
  }
  let alpha = 1.0 - clear;
  if (alpha < 1.0 / 512.0) {
    discard;
  }
  c += body.fume_albedo.rgb / PI * alpha *
       lamps_through(dir * mix(t0, t1, 0.4), dir, in.position.xyz, 0.3, 0.6);
  var out: FragmentOut;
  out.colour = vec4f(min(c, vec3f(60000.0)), alpha);
  out.motion = vec4f(0.0);
  return out;
}
