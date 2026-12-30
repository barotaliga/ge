// A CLOUD LAYER MARCHED INTO ITS DOME (render/cloud_dome.cpp): every direction the layer is seen
// in from one eye at one moment, a band of its rows a frame. What is kept has no colour of light
// in it: r the key light's radiance toward the eye per unit of its illuminance, g the sky's share
// sent on, b the TRANSMITTANCE (not one minus it: the sun behind is tens of thousands of times
// the white, and a half float holds only small numbers finely), a the distance (km).
#include "render/wgsl/frame.wgsl"

@group(1) @binding(0) var<uniform> march_in: array<MarchLayer, 4>;
@group(1) @binding(1) var dome_out: texture_storage_2d_array<rgba16float, write>;
@group(1) @binding(2) var shapes: texture_3d<f32>;
@group(1) @binding(3) var columns: texture_2d_array<f32>;
#include "render/wgsl/cloud_shape.wgsl"
#include "render/wgsl/cloud_square.wgsl"
#include "render/wgsl/cloud_march.wgsl"

@compute @workgroup_size(8, 8)
fn dome_main(@builtin(local_invocation_id) local: vec3u, @builtin(workgroup_id) group: vec3u) {
  march = march_in[group.z];
  let size = u32(march.light.w);
  // The rows' groups in an order that spreads each frame's over the whole dome, so no frame
  // gets all of the horizon and the next all of the zenith.
  let row = ((march.tile.y + group.y) * march.tile.w) % march.tile.z;
  let at = vec2u(group.x, row) * 8u + local.xy;
  if (at.x >= size || at.y >= size) {
    return;
  }
  let l = march_rows();
  let down = select(1.0, -1.0, march.eye.y > l.shape.y);
  let d = dome_dir((vec2f(at) + 0.5) / f32(size), down);
  let texel = 2.9 / f32(size);
  var ray = march_ray(d, 1e9, texel, 0.5);
  if (ray.through < 1.0) {
    // The higher layers' shadow where this cloud stands.
    let p = march.eye.xyz + d * ray.dist;
    ray.key *= shade_of_higher(i32(march.eye.w), p, march.light.xyz);
  }
  textureStore(dome_out, at, i32(march.tile.x), vec4f(ray.key, ray.sky, ray.through, ray.dist * 1e-3));
}

// The other layers' shadow at `p` toward the light `L`: those whose middle is over it.
fn shade_of_higher(own: i32, p: vec3f, L: vec3f) -> f32 {
  if (L.y < 0.03) {
    return 1.0;
  }
  var tau = 0.0;
  for (var i = 0; i < i32(frame.cloud_info.x); i++) {
    let o = cloud_layer(i);
    let mid = 0.5 * (o.shape.x + o.shape.y);
    if (i != own && mid > 0.5 * (march.rows[0].x + march.rows[0].y)) {
      tau += cloud_cast(o, p.xz + L.xz * ((mid - p.y) / L.y)) * o.look.w;
    }
  }
  return exp(-tau);
}
