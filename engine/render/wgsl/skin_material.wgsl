// A SKIN'S MATERIAL READ AND LIT (render/material_maps.hpp): what the passes that draw a skinned
// model (the held weapon, the models of a scene) share when the skin has more than a colour.
//
// - `skin_normal`: the picture's tangent-space normal turned into the surface's frame. The frame
//   is worked out at the pixel from how the point and its texture coordinates change across the
//   screen, so no tangents are stored, a morph frame needs none, and it is right however the
//   coordinates or the whole picture are flipped (a gun in the left hand).
// - `skin_rough`: the roughness widened by how fast the normal turns from one pixel to the next,
//   so a sharp edge's highlight neither crawls nor sparkles. (What a mip hides of the normal
//   picture is already in its roughness: the pictures' mips are made so.)
// - `skin_seen`: how much of the room a reflection gets past the occlusion and the surface's horizon.
// - `room_along`: the room round the eye (render/room_probe.hpp's cube) along a reflected ray, at the
//   softened level as wide as the lobe of the surface's roughness (a cube without them: its sharp
//   one); `other` where the cube is the blank or shows sky.
//
// ge:summary WGSL library: a skin's normal, roughness and reflection of the room, per pixel
// ge:keywords skin material normal-map tangent-frame cotangent derivatives specular-antialiasing
// ge:keywords specular-occlusion horizon room-reflection cube-probe lobe wgsl library
// ge:skill render
// ge:test tests/render_viewmodel_test.cpp

const kSkinRoughLeast = 0.08;  // viewmodel/material.cpp's

// A normal picture's two bytes (0..1 as read; 128 of 255 is flat) as the normal's x, y and z.
fn skin_unpack(rg: vec2f) -> vec3f {
  let xy = (rg * 255.0 - 128.0) / 127.0;
  return vec3f(xy, sqrt(max(1.0 - dot(xy, xy), 0.0)));
}

// `t` (tangent space) about the unit normal `n`; `px`, `py` and `ux`, `uy`: the point's and the
// coordinates' change to the next pixel across and down.
fn skin_normal(t: vec3f, n: vec3f, px: vec3f, py: vec3f, ux: vec2f, uy: vec2f) -> vec3f {
  let a = cross(py, n);
  let b = cross(n, px);
  let side = select(1.0, -1.0, dot(px, a) < 0.0);
  let along_u = (a * ux.x + b * uy.x) * side;
  let along_v = (a * ux.y + b * uy.y) * side;
  let most = max(dot(along_u, along_u), dot(along_v, along_v));
  if (most <= 0.0) {
    return n;  // no coordinates to speak of
  }
  let k = inverseSqrt(most);
  return normalize(along_u * (k * t.x) - along_v * (k * t.y) + n * t.z);
}

// The roughness of a surface whose normal changes by `nx` and `ny` to the next pixels.
fn skin_rough(rough: f32, nx: vec3f, ny: vec3f) -> f32 {
  let r = max(rough, kSkinRoughLeast);
  let spread = min(0.5 * (dot(nx, nx) + dot(ny, ny)), 0.18);
  return sqrt(sqrt(min(r * r * r * r + spread, 1.0)));
}

fn skin_seen(occ: f32, rough: f32, nv: f32, r: vec3f, face: vec3f) -> f32 {
  let past = clamp(pow(nv + occ, exp2(-16.0 * rough - 1.0)) - 1.0 + occ, 0.0, 1.0);
  let over = clamp(1.0 + 2.0 * dot(r, face), 0.0, 1.0);
  return past * over * over;
}

// The share of a room's even light that comes along a ray `y` up: brighter overhead and darker
// under, as a lit room is, so polished metal has a form where nothing better is known. A rough
// surface takes it as evenly as the diffuse light.
fn room_shape(y: f32, rough: f32) -> f32 {
  return mix(0.5 + 0.9 * smoothstep(-0.7, 0.9, y), 0.8 + 0.2 * y, rough);
}

// `q`: the point from the eye, `r`: the way of the reflection, both along the world's axes; `most`
// the brightest the room may count.
fn room_along(cube: texture_cube<f32>, s: sampler, q: vec3f, r: vec3f, rough: f32, other: vec3f,
              most: f32) -> vec3f {
  let even = smoothstep(0.65, 0.95, rough);
  if (textureDimensions(cube).x < 2u || even >= 1.0) {
    return other;
  }
  // Where the ray meets the room, from the eye: the wall's distance along the ray itself is near
  // enough for a point this close to the eye.
  let wall = textureSampleLevel(cube, s, r, 0.0).a;
  let way = select(r, normalize(r * max(wall, 0.5) + q), wall > 0.0);
  // The level whose texels are as wide as the lobe: a texel of level 0 is (pi / 2) / size, and a
  // look at a softened level spreads about 0.8 of its texel.
  let deepest = f32(textureNumLevels(cube)) - 1.0;
  let level = log2(max(0.7 * rough * rough * f32(textureDimensions(cube).x), 1.0));
  var c = vec4f(0.0);
  if (level < 1.0 || deepest < 1.0) {
    let sharp = textureSampleLevel(cube, s, way, 0.0);
    c = select(vec4f(0.0), vec4f(sharp.rgb, 1.0), sharp.a > 0.0);
  }
  if (level > 0.0 && deepest >= 1.0) {
    let soft = textureSampleLevel(cube, s, way, clamp(level, 1.0, deepest));
    c = mix(c, soft, min(level, 1.0));
  }
  return mix(min(c.rgb, vec3f(most * c.a)) + other * (1.0 - c.a), other, even);
}
