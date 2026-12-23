// THE AIR OVER A LAVA LAID ON THE PICTURE from its coarse march (render/lava_air.hpp): a pixel takes
// the four blocks round it alike, so their four rays make one, less those that stopped at another
// surface than its own: the smoke behind a post keeps the post's edge. Premultiplied over the
// picture; the motion target's reactive channel alone.
#include "render/wgsl/frame.wgsl"

@group(1) @binding(0) var coarse_gas: texture_2d<f32>;
@group(1) @binding(1) var coarse_depth: texture_2d<f32>;
@group(1) @binding(2) var scene_depth: texture_2d<f32>;

@vertex
fn vs_full(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let uv = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
}

struct UpOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_up(@builtin(position) at: vec4f) -> UpOut {
  let dims = vec2i(textureDimensions(coarse_gas));
  let q = at.xy * vec2f(dims) * frame.size.zw - 0.5;
  let b = vec2i(floor(q));
  let f = q - floor(q);
  // Two filtered reads cover the square the pixel takes: no smoke in either, none here.
  let texel = 1.0 / vec2f(dims);
  let mid = at.xy * frame.size.zw;
  if (textureSampleLevel(coarse_gas, linear_clamp, mid - 0.5 * texel, 0.0).a +
          textureSampleLevel(coarse_gas, linear_clamp, mid + 0.5 * texel, 0.0).a <= 0.001) {
    discard;
    return UpOut();
  }
  let own = textureLoad(scene_depth, vec2i(at.xy), 0).r;
  var sum = vec4f(0.0);
  var weights = 0.0;
  for (var y = -1; y <= 2; y++) {
    for (var x = -1; x <= 2; x++) {
      let c = clamp(b + vec2i(x, y), vec2i(0), dims - 1);
      // A square two blocks wide slid under the pixel: every place in it takes each of the four rays
      // for a quarter.
      let k = clamp(1.5 - abs(vec2f(f32(x), f32(y)) - f), vec2f(0.0), vec2f(1.0));
      let area = k.x * k.y;
      if (area <= 0.0) {
        continue;
      }
      let key = textureLoad(coarse_depth, c, 0).r;
      let like = max(1.0 - 10.0 * abs(key - own) / max(max(key, own), 1e-6), 1e-3);
      sum += textureLoad(coarse_gas, c, 0) * (area * like);
      weights += area * like;
    }
  }
  let c = sum / max(weights, 1e-6);
  if (c.a <= 0.001) {
    discard;
    return UpOut();
  }
  var out: UpOut;
  out.colour = c;
  out.motion = vec4f(0.0, 0.0, c.a, 0.0);
  return out;
}
