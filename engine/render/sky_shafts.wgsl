// THE SHAFTS' VOLUME (render/sky.hpp; frame.wgsl's `shafts` reads it): for each of a grid of the
// screen's rays, the share of the sun's light the air along it gets out to each slice's distance,
// worked out once a frame where every pixel's haze and sky once marched it again.
//
// The share out to a distance R is the mean of the cloud's shadow over the ray's points at R a^2,
// a uniform over 0..1: the points bunched toward the eye, where the air the eye sees is nearest.
// Over the volume's reach (kShaftReach) a slice k ends at a = (k + 1) / slices, so the share at
// its end is the mean of the shadow at the points a = 0 .. (k + 1) / slices along the whole reach:
// each slice's points (kShaftSub of them) summed by its own thread, the sums before it added by a
// scan, and the mean written at each slice's end. A distance's slice is read at sqrt(distance / reach), as the aerial volume is.
//
// Its group 0 holds only what `cloud_shadow` reads (the frame block, the cloud's noise and its
// sampler), at the frame group's bindings, so the pass writes the volume the frame group samples.
#include "render/wgsl/frame.wgsl"

@group(1) @binding(1) var shafts_out: texture_storage_3d<rgba16float, write>;

// The points marched a slice.
const kShaftSub = 2u;

// One column of the volume a workgroup, one slice a thread: each thread sums the shadow at its
// own slice's points, then a scan across the workgroup adds the slices before it (5 rounds), so
// a frame waits on two shadow reads a thread, not a walk of 64 one after another; the running
// mean at a slice's end is that sum over the points out to it.
var<workgroup> slice_sum: array<f32, 32>;

@compute @workgroup_size(32)
fn shafts_main(@builtin(workgroup_id) column: vec3u, @builtin(local_invocation_id) slice: vec3u) {
  let k = slice.x;
  let lit = i32(frame.cloud_info.x) > 0 && frame.sun.y >= 0.02 && frame.weather.y <= 0.99;
  let uv = (vec2f(column.xy) + 0.5) / kShaftSize.xy;
  let d = view_ray(frame, uv);
  let n = u32(kShaftSize.z) * kShaftSub;
  var sum = 0.0;
  if (lit) {
    for (var m = 0u; m < kShaftSub; m++) {
      let a = (f32(k * kShaftSub + m) + 0.5) / f32(n);
      sum += cloud_shadow(frame.eye.xyz + d * (kShaftReach * a * a));
    }
  }
  slice_sum[k] = sum;
  workgroupBarrier();
  for (var gap = 1u; gap < 32u; gap = gap * 2u) {
    var total = slice_sum[k];
    if (k >= gap) {
      total += slice_sum[k - gap];
    }
    workgroupBarrier();
    slice_sum[k] = total;
    workgroupBarrier();
  }
  let share = select(1.0, slice_sum[k] / f32((k + 1u) * kShaftSub), lit);
  textureStore(shafts_out, vec3u(column.xy, k), vec4f(share, 0.0, 0.0, 1.0));
}
