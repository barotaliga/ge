// THE LIVING FOG ALONG THE EYE'S RAYS (render/living_fog.hpp): for every slice's far edge, the mean
// light of the fog before it, each stretch counted by how much of the picture it takes (the law of
// FlatFog), and how much thicker than its mean that fog is. A pixel works the law out itself and
// reads only those two, which change slowly, so no slice shows. One slice more is the sky's: the fog's
// light before it, and its share there.
//
// ge:summary Sums the living fog's froxels along the eye's rays into the volume materials read
// ge:keywords living-fog gather integrate froxel mean-light law compute
// ge:skill render
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/living_fog_types.wgsl"
#include "render/wgsl/living_fog_shape.wgsl"

@group(1) @binding(0) var<uniform> fa: FogAir;
@group(1) @binding(1) var media: texture_3d<f32>;
@group(1) @binding(2) var spark: texture_3d<f32>;
@group(1) @binding(3) var linear: sampler;
@group(1) @binding(4) var volume_out: texture_storage_3d<rgba16float, write>;
@group(1) @binding(5) var lobes: texture_2d<f32>;

@compute @workgroup_size(8, 8, 1)
fn gather_main(@builtin(global_invocation_id) id: vec3u) {
  if (any(id.xy >= fa.volume.xy)) {
    return;
  }
  let slices = fa.grid.z;
  let uv = (vec2f(id.xy) + 0.5) / vec2f(fa.volume.xy);
  let d = view_ray(frame, uv);
  let sky = min(fog_sky(lobes, d) * fa.tint.rgb, vec3f(30000.0));
  var light = vec3f(0.0);
  var over = vec3f(0.0);  // the same for a ray that ends in the sky
  var out_there = 0.0;    // how far such a ray has come out under the sky,
  var above = 0.0;        // and past it
  var hidden = 0.0;
  var depth = 0.0;      // the law's exponent so far, thickness and all
  var plain = 0.0;      // the same of an even fog
  for (var z = 0u; z < slices; z++) {
    let at = vec3f(uv, (f32(z) + 0.5) / f32(slices));
    let m = textureSampleLevel(media, linear, at, 0.0);
    var lit = m.rgb;
    if (fa.grid.w != 0u) {
      lit += textureSampleLevel(spark, linear, at, 0.0).rgb;
    }
    let s = f32(z + 1u) / f32(slices);
    let t = max(fa.law.x * fa.look.x * s * s - fa.law.y, 0.0);
    let a = thickness(fa, frame.eye.xyz + d * (fa.look.x * at.z * at.z));
    // Where the fog has not begun the first of it stands for the rest: a sliver of weight.
    let grown = max(t * t - plain, 1e-6);
    plain += grown;
    let share = exp(-depth) * (1.0 - exp(-grown * a));
    depth += grown * a;
    light += lit * share;
    // A ray that has been under the sky and then meets rock, yet ends in the sky, has left the world
    // by its roof of sky: what lies on it from there is over the rooms the cells tell of.
    let open = smooth01(m.a * 8.0);
    out_there = max(out_there, open);
    above = max(above, out_there * (1.0 - open));
    over += mix(lit, sky, above * fa.look.w) * share;
    hidden += share;
    textureStore(volume_out, vec3u(id.xy, fa.volume.z + z),
                 vec4f(light / max(hidden, 1e-9), depth / plain));
  }
  // Over the sky the fog lies thick at the horizon and thin overhead, `FlatFog::sky` between.
  let up = max(d.y, 0.0);
  let clear = pow(1.0 - min(frame.flat_fog[1].x, 0.999), depth / plain / (0.2 + 2.2 * up));
  textureStore(volume_out, vec3u(id.xy, fa.volume.z + slices),
               vec4f(over / max(hidden, 1e-9) / sky_lift(), 1.0 - clear));
}
