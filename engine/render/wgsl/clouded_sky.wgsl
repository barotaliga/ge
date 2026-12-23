// THE SKY AS A MIRROR SHOWS IT (water, from over it and from under it): the sky's own model with
// the lit cloud before it. The cloud is looked up in the small square render/clouds.hpp's
// `encode_clouds_seen` made this frame of every direction over the horizon, kept past the end of
// the sky's light buffer, so a shader needs no binding more than the frame's. While a game makes
// none, this is the sky's model alone. Requires frame.wgsl.
#include "render/wgsl/cloud_square.wgsl"

fn cloud_texel(p: vec2i, n: i32) -> vec4f {
  let q = clamp(p, vec2i(0), vec2i(n - 1));
  let t = sky_light.cloud[q.y * n + q.x];
  return vec4f(unpack2x16float(t.x), unpack2x16float(t.y));
}

// The cloud along `d` (unit, over the horizon): its light, and what it lets through in a.
fn cloud_seen(d: vec3f) -> vec4f {
  let n = i32(sky_light.cloud_side.x);
  if (n <= 0) {
    return vec4f(0.0, 0.0, 0.0, 1.0);
  }
  let p = dome_uv(d, 1.0) * f32(n) - 0.5;
  let i = vec2i(floor(p));
  let f = p - floor(p);
  return mix(mix(cloud_texel(i, n), cloud_texel(i + vec2i(1, 0), n), f.x),
             mix(cloud_texel(i + vec2i(0, 1), n), cloud_texel(i + vec2i(1, 1), n), f.x), f.y);
}

fn clouded_sky(d: vec3f) -> vec3f {
  let c = cloud_seen(d);
  return sky_luminance(d) * c.a + c.rgb;
}
