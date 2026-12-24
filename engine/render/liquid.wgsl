// THE AIR OVER A LAVA (render/liquid.hpp; docs/liquids.md § Drawn): a box over the body, its gas,
// and what is seen across the lake drawn again through the rays its hot air bends. Its surface is
// render/lava.wgsl; a slime and its vapour are render/slime.wgsl and render/slime_air.wgsl.
//
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/liquid_body.wgsl"
#include "render/wgsl/liquid_light.wgsl"
#include "render/wgsl/liquid_heat.wgsl"
#include "render/wgsl/liquid_wade.wgsl"

// THE AIR'S BOX: the layer over the body, 36 corners of its six faces.
struct ShimmerOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) @interpolate(flat) white: f32,  // the frame's white_luminance()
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
  out.white = white_luminance();
  return out;
}

// Whether the camera-relative ray `dir` meets the surface at `level` inside `box` before `d`.
fn meets_surface(dir: vec3f, level: f32, box: vec4f, d: f32) -> bool {
  if (dir.y == 0.0) {
    return false;
  }
  let tl = (level - frame.eye.y) / dir.y;
  let q = dir.xz * tl;
  return tl > 0.0 && tl < d && all(q > box.xy - frame.eye.xz) && all(q < box.zw - frame.eye.xz);
}

// Whether it meets this melt or another body's. The scene's copy holds no liquid, only the ground
// under it, so no pixel that shows one is drawn again from it, nor from one that does.
fn meets_melt(dir: vec3f, d: f32) -> bool {
  if (meets_surface(dir, body.info.x, body.box, d)) {
    return true;
  }
  for (var i = 0u; i < u32(body.lava_tile.z); i++) {
    if (meets_surface(dir, body.other_levels[i / 4u][i % 4u], body.others[i], d)) {
      return true;
    }
  }
  return false;
}

// THE AIR OVER IT, one fragment a pixel. The gas along the ray, from where it enters the box to
// the scene or the surface: its wisps a slow noise drifting over the surface read once at the
// ray's lowest stretch, the plumes of the stirs adding their own; lit by the room and the open sky
// as a face of its albedo is, and from below by the body's own glow. Then, over lava, what is seen
// across the lake again through the ray bent by the hot air it crossed, the gas over it, opaque. A
// pixel where the ray meets a melt is that surface's own (it bends its own ray) and takes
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
    return AirOut();
  }
  let t = frame.time.x;
  let low = mix(t0, t1, select(0.3, 0.7, dir.y < 0.0));
  let w = frame.eye.xyz + dir * low;
  // What bends: not a pixel of this melt, which takes the gas alone and asks for no heat.
  let bending = body.fx.y > 0.0 && body.info.y == 0.0 &&
                !meets_surface(dir, body.info.x, body.box, d);
  let gassy = body.fume.x > 0.0;
  let stirs = u32(body.fume.w);
  if (!bending && !gassy && stirs == 0u) {
    discard;
    return AirOut();  // a discarded pixel still runs on where it is not told to stop
  }
  var layer = 0.0;
  if (gassy) {
    layer = covered_layer(dir, t0, t1, body.fume.y);
  }
  var heat = 0.0;
  if (bending) {
    heat = heat_layer(dir, t0, t1);
  }
  var tau_stirs = 0.0;
  for (var k = 0u; k < stirs; k++) {
    let plume = air_plume(dir, t0, t1, k);
    heat += kStirHeat * body.stirs[k].w * plume;
    tau_stirs += kStirSmoke * body.stir_smoke[k].x * plume;
  }
  var alpha = 0.0;
  var c = vec3f(0.0);
  // The gas's most along the ray (its wisps at their thickest): under a 512th of cover it is not
  // lit or drawn.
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
    let room = in.white * (room_at(w.xz, body.flow.w) + 0.6 * body.flow.z);
    let light = room + body.fume_light.rgb * (body.fume_albedo.w * exp(-over / 1.5));
    c = min(body.fume_albedo.rgb * light, vec3f(60000.0));
  }
  var out: AirOut;
  out.motion = vec4f(0.0);
  // A bend under a third of a pixel moves nothing: such a pixel (the air thin, high over the melt)
  // reads no noise and no scene. The cells push at most 1 rad per rad of bend.
  let px_per_rad = length(vec3f(frame.view_proj[0].y, frame.view_proj[1].y, frame.view_proj[2].y)) *
                   0.5 * frame.size.y;
  if (bending && heat * body.fx.y * px_per_rad > 0.33 && !meets_melt(dir, d)) {
    let dir2 = bent(dir, shimmer_cell(w, t) * heat * body.fx.y);
    let clip = frame.view_proj * vec4f(dir2 * min(d, 1e4), 1.0);
    var pick = pixel;
    if (clip.w > 1e-4) {
      let uv2 = vec2f(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5);
      if (all(uv2 >= vec2f(0.0)) && all(uv2 < vec2f(1.0))) {
        let p2 = vec2i(uv2 * frame.size.xy);
        let d2 = behind_distance(p2, uv2);
        if (d2 > t0 && !meets_melt(dir2, d2)) {
          pick = p2;
        }
      }
    }
    out.colour = vec4f(textureLoad(scene_colour, pick, 0).rgb * (1.0 - alpha) + c * alpha, 1.0);
    return out;
  }
  if (alpha < 1.0 / 512.0) {
    discard;
    return AirOut();
  }
  out.colour = vec4f(c * alpha, alpha);
  return out;
}
