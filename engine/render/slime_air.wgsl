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
  return out;
}

const kStretches = 14;
const kPlumeScale = 0.7;   // m: how high a reaction's vapour stands
const kPlumeGas = 0.95;    // 1/m: its extinction at the surface at a reaction of 1
const kStirSmoke = 1.2;    // 1/m: a stir's plume at its axis, at full smoke

@fragment
fn fs_air(in: AirVertex) -> FragmentOut {
  let pixel = vec2i(in.position.xy);
  let uv = in.position.xy * frame.size.zw;
  let dir = normalize(in.rel);
  let top = select(1.6, 2.6, body.fume.w > 0.5);  // no gas reaches the box's lid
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
  let n = u32(body.fume.w);
  let base = body.fume.x * body.fume_light.w;
  // Stretches that shrink toward the end nearer the surface: most of the gas lies on it.
  let ha = frame.eye.y + dir.y * t0 - body.info.x;
  let hb = frame.eye.y + dir.y * t1 - body.info.x;
  let down = hb < ha;
  let turn = fract(52.9829189 * fract(dot(in.position.xy, vec2f(0.06711056, 0.00583715))));
  var tau_all = 0.0;
  var clear = 1.0;
  var c = vec3f(0.0);
  let rough_light = vec3f(white_luminance() * (body.flow.w + 0.6 * body.flow.z));
  let hue = slime_hue();
  for (var k = 0; k < kStretches; k++) {
    let u0 = f32(k) / f32(kStretches);
    let u1 = f32(k + 1) / f32(kStretches);
    let step_m = (t1 - t0) * (select(u1, 1.0 - u0, down) - select(u0, 1.0 - u1, down)) *
                 select(u0 + u1, 2.0 - u0 - u1, down);
    let um = mix(u0, u1, turn);
    let at = select(t0 + (t1 - t0) * um * um, t1 - (t1 - t0) * (1.0 - um) * (1.0 - um), down);
    let rel = dir * at;
    let w = rel + frame.eye.xyz;
    let h = max(w.y - body.info.x, 0.0);
    let share = cover_at(rel.xz);
    if (share <= 0.0) {
      continue;
    }
    let s = slime_stuff_at(w.xz);
    let flow = slime_flow_at(w.xz);
    let ride = w.xz - flow.yz * 1.5;
    // Wisps: two noises sliding over one another, drawn upward, the higher the thinner.
    let drift = body.fume.z * t;
    let w0 = value_noise(ride * 0.9 + vec2f(drift, -h * 1.1 + 0.4 * drift));
    let w1 = value_noise(ride * 2.7 - vec2f(0.7 * drift, h * 2.6 + t * 0.35));
    let wisp = smoothstep(0.36, 0.8, 0.5 * w0 + 0.5 * w1);
    var gas = base * exp(-h / body.fume.y) * (0.15 + 3.2 * wisp);
    let eaten = min(s.r + 0.35 * s.g, 1.6);
    gas += kPlumeGas * eaten * exp(-h / (kPlumeScale * (0.5 + 0.5 * eaten))) * (0.1 + 1.3 * wisp) *
           step(1e-4, body.fume_light.w);
    for (var i = 0u; i < n; i++) {
      let st = body.stirs[i];
      let o = w.xz - st.xy + vec2f(w0 - 0.5, w1 - 0.5) * (0.3 + 0.5 * h);
      gas += kStirSmoke * body.stir_smoke[i].x * exp(-dot(o, o) / (st.z * st.z) - h / kStirScale) *
             (0.3 + 1.5 * wisp) * body.fume_light.w;
    }
    let tau = gas * share * step_m;
    if (tau <= 0.0) {
      continue;
    }
    let through = exp(-tau);
    // Lit by the room; from below by the pool's own light and by what boils.
    let below = body.fume_light.rgb * (8.0 * body.fume_albedo.w * frame.world.y / kSunLuxCd) * exp(-h / 0.8) +
                slime_boil(eaten) * white_luminance() * 0.16 * min(eaten, 1.2) * exp(-h / 0.35);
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
