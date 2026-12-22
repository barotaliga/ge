// THE WAKES BAKED ("water.wakes", render/water_wakes.hpp): every ring of a body's wake summed once
// a frame into a map of three nested squares round the eye, kWakeTexels texels a side each, level
// 0's texels `wakes.z` m and each level's four times the last's, stacked down the texture; each
// texel keeps the waves at least two of its texels long and hands the rest's slope variance in a.
// Every pixel of every pass then reads the map (water_surface.wgsl's `wake_read`) instead of
// summing hundreds of rings: a swimmer sets off dozens a second. Each body has a map of its own,
// side by side in the texture, and only the texels over the body's own box are written, so two
// halves of a pool cost what the whole would.
//
// ge:summary A body's wake rings summed once a frame into its three-level map round the eye
// ge:keywords water wake rings bake map clipmap compute water-wakes
// ge:skill render water

#include "render/wgsl/frame_types.wgsl"

struct WakeBake {
  wake: vec4f,   // rings, their life (s), the shortest wave kept (m), the viscosity (m^2/s)
  wakes: vec4f,  // the map's centre x, z (world m), level 0's texel (m), its first column (texels)
  time: vec4f,   // the water's clock (s; the frame's), 0, 0, 0
  over: array<vec4f, 3>,  // each level's texels over the body's box: the first x, y, how many x, y
}

@group(0) @binding(0) var<uniform> body: WakeBake;
@group(0) @binding(1) var<storage, read> rings: array<Ring>;
@group(0) @binding(2) var wake_out: texture_storage_2d<rgba16float, write>;

#include "render/wgsl/water_rings.wgsl"

const kWakeTexels = 256u;

@compute @workgroup_size(8, 8, 1)
fn cs_main(@builtin(global_invocation_id) id: vec3u) {
  let over = vec4u(body.over[min(id.z, 2u)]);
  if (id.z >= 3u || id.x >= over.z || id.y >= over.w) {
    return;
  }
  let at = over.xy + id.xy;
  let s = body.wakes.z * exp2(2.0 * f32(id.z));
  let xz = body.wakes.xy + (vec2f(at) + 0.5 - 0.5 * f32(kWakeTexels)) * s;
  textureStore(wake_out, vec2u(at.x + u32(body.wakes.w), at.y + id.z * kWakeTexels),
               wake_at(xz, body.time.x, 2.0 * s));
}
