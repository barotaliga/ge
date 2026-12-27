// THE CLOUD LAID OVER THE FRAME (render/cloud_dome.cpp): each pixel reads its direction off every
// layer's dome, nearest layer first, in the two keys the frame lies between, each moved to where the
// wind and the eye have brought its cloud since, and lights what it finds by this frame's sun, moon and
// sky: the key light through the air to the cloud's own height and place (so high cloud burns pink
// when the low cloud under it is already in the Earth's shadow, and the far west is still gold
// when overhead is grey), the sky over it, the ground under it. Then the glow round the disc, the
// lightning in it, and the air before it.
//
// A layer the eye is IN has no dome to be seen in: `fs_inside` marches its rays itself.
#include "render/wgsl/frame.wgsl"

struct DomeLayer {
  // two keys (the older, the newer): this eye less the key's, less the wind's carry since (m);
  // w: the key's slice of the domes
  older: vec4f,
  newer: vec4f,
  // how far from the older to the newer (0..1), the keys' lights (1 the moon, 0 the sun), and -1
  // for a layer under the eye
  mix: vec4f,
  // the lumps' tile as MarchLayer's `carry`, for this frame's eye and wind
  carry: vec4f,
}

struct Domes {
  // the layers drawn, the domes' texels a side, the layer the eye is in (-1 none), how far the
  // nearest layer is (m): the scene nearer than that has no cloud before it
  info: vec4f,
  // the layers, nearest first; w: the layer's index
  order: vec4f,
  layers: array<DomeLayer, 4>,
  inside: MarchLayer,
}

@group(1) @binding(0) var<uniform> domes_in: Domes;
@group(1) @binding(1) var scene_depth: texture_depth_2d;
@group(1) @binding(2) var shapes: texture_3d<f32>;
@group(1) @binding(3) var columns: texture_2d_array<f32>;
@group(1) @binding(4) var domes: texture_2d_array<f32>;
#include "render/wgsl/cloud_shape.wgsl"
#include "render/wgsl/cloud_square.wgsl"
#include "render/wgsl/cloud_march.wgsl"
#include "render/wgsl/cloud_glow.wgsl"
#include "render/wgsl/high_air.wgsl"

// Where far cloud starts and ends melting into the sky (m).
const kFadeNear = 45000.0;
const kFadeFar = 105000.0;
// The sky's distance: a ray that meets nothing.
const kSky = 1e9;

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) uv: vec2f,
  // The sky's light over the cloud and what the ground sends up under it, the same all over.
  @location(1) @interpolate(flat) sky: vec3f,
  @location(2) @interpolate(flat) ground: vec3f,
}

var<private> sky_over: vec3f;
var<private> ground_under: vec3f;
// How many pixels a dome's texel is across, about (`magnified`).
var<private> zoomed: f32;

fn magnified() -> f32 {
  let across = length(view_ray(frame, vec2f(1.0, 0.5)) - view_ray(frame, vec2f(0.0, 0.5)));
  return frame.size.x * 2.2 / (across * f32(textureDimensions(domes).x));
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VertexOut {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u)) * 2.0 - 1.0;
  var out: VertexOut;
  out.position = vec4f(p, 0.0, 1.0);
  out.uv = vec2f(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
  out.sky = (clear_sky_up() + dark_light()) * mix(1.0, deck_zenith_share(), frame.weather.y);
  out.ground = kGroundAlbedo * (sun_light_open(0.0) * max(frame.sun.y, 0.0) * 0.6 + out.sky);
  return out;
}

// How far the ray at `uv` goes before the scene at depth `z` (reversed-z: 0 is the sky).
fn scene_dist(uv: vec2f, z: f32) -> f32 {
  if (z <= 0.0) {
    return kSky;
  }
  let ndc = vec2f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
  let q = frame.inv_view_proj * vec4f(ndc, z, 1.0);
  return length(q.xyz / q.w);
}

// A key's texel along `d` for cloud `t` m off: where that key saw it.
fn key_at(d: vec3f, t: f32, shift: vec4f, down: f32) -> vec4f {
  let uv = dome_uv(normalize(d * t + shift.xyz), down);
  let k = i32(shift.w);
  if (zoomed <= 4.0) {
    return textureSampleLevel(domes, linear_clamp, uv, k, 0.0);
  }
  // THROUGH A SCOPE a texel is many pixels: read by a cubic spline (four reads between texels), so
  // the cloud is soft and never shows the dome's squares.
  let size = vec2f(textureDimensions(domes).xy);
  let p = uv * size - 0.5;
  let f = fract(p);
  let g = 1.0 - f;
  let w0 = g * g * g / 6.0;
  let w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
  let w3 = f * f * f / 6.0;
  let w2 = 1.0 - w0 - w1 - w3;
  let lo = (floor(p) - 0.5 + w1 / (w0 + w1)) / size;
  let hi = (floor(p) + 1.5 + w3 / (w2 + w3)) / size;
  let share = w2 + w3;
  let a = mix(textureSampleLevel(domes, linear_clamp, lo, k, 0.0),
              textureSampleLevel(domes, linear_clamp, vec2f(hi.x, lo.y), k, 0.0), share.x);
  let b = mix(textureSampleLevel(domes, linear_clamp, vec2f(lo.x, hi.y), k, 0.0),
              textureSampleLevel(domes, linear_clamp, hi, k, 0.0), share.x);
  return mix(a, b, share.y);
}

// THROUGH A SCOPE a dome's texel is many pixels and holds no lump under it, so the cloud would go
// soft. `v`, a texel read soft, gets back what it lost: the cloud's own lumps, finer than the march
// reads them, off the same noise at the same place (they stand still in the cloud, and the wind
// carries them with it). They thicken and thin what the ray crosses, which tears an edge and leaves
// the deep of it whole, and they stand toward the light or away from it.
// The pixels a dome's texel covers where the lumps start and where they are whole.
const kTornFrom = 3.0;
const kTornWhole = 9.0;

fn torn(v: vec4f, i: i32, d: vec3f, moon: bool) -> vec4f {
  let share = smoothstep(kTornFrom, kTornWhole, zoomed);
  if (share <= 0.0 || v.b > 0.999) {
    return v;
  }
  let l = cloud_layer(i);
  let c = domes_in.layers[i].carry;
  let dist = v.a * 1000.0;
  let across = vec3f(l.wind.x, 0.0, -l.wind.y);
  let along = vec3f(l.wind.y, 0.0, l.wind.x) * l.look.x;
  let to = vec3f(dot(d, across), d.y, dot(d, along)) * c.z;
  let laid = vec3f(c.x, -c.y, c.w);
  // The noise's texels a pixel spans, at the lumps' own size.
  let foot = dist * 2.9 / (f32(textureDimensions(domes).x) * zoomed) * c.z * kShapeTexels;
  if (l.form.z > 0.0) {
    // Ice: finer hairs, along the strands.
    let q = to * dist + laid;
    let comb = l.form.z;
    let hair = textureSampleLevel(shapes, linear_repeat,
                                  vec3f(q.x * 43.0, 0.37, q.z * mix(27.0, 4.0, comb)), log2(max(foot * 43.0, 1.0))).g;
    let thin = exp((hair - 0.5) * 2.4 * share);
    let through = pow(max(v.b, 1e-6), thin);
    return vec4f(v.rg * (1.0 - through) / max(1.0 - v.b, 1e-4), through, v.a);
  }
  let key = select(frame.night_sun.xyz, frame.moon.xyz, moon);
  let L = vec3f(dot(key, across), key.y, dot(key, along));
  // The dome knows one smooth distance, and noise read on that surface is drawn out into streaks
  // where the ray grazes it. A lump is as deep as it is wide, so it is read on a ball round the
  // eye: the two nearest of the balls each twice the last, one fading into the other.
  let ball = log2(max(dist, 1.0));
  var n = 0.0;
  var lean = 0.0;
  for (var b = 0; b < 2; b++) {
    let q = to * exp2(floor(ball) + f32(b)) + laid;
    var weight = abs(f32(1 - b) - fract(ball));
    var scale = 11.0;
    for (var k = 0; k < 3; k++) {
      let lod = log2(max(foot * scale, 1.0));
      let at = q * scale + f32(k) * vec3f(0.37, 0.71, 0.13);
      let here = textureSampleLevel(shapes, linear_repeat, at, lod);
      let lit_side = textureSampleLevel(shapes, linear_repeat, at + L * 0.035, lod);
      let h = 0.6 * here.r + 0.4 * here.g;
      n += weight * (h - 0.5);
      lean += weight * (h - (0.6 * lit_side.r + 0.4 * lit_side.g));
      weight *= 0.62;
      scale *= 2.7;
    }
  }
  let bite = share * mix(0.5, 1.0, l.form.y);
  let through = select(pow(v.b, exp(2.6 * n * bite)), 0.0, v.b <= 0.0);
  let kept = (1.0 - through) / max(1.0 - v.b, 1e-4);
  return vec4f(v.r * kept * exp(clamp(2.2 * lean * bite, -1.0, 0.7)), v.g * kept * exp(0.5 * n * bite), through, v.a);
}

struct Lit {
  light: vec3f,
  through: f32,
}

// What a ray's cloud sends the eye: `v` a key's texel (key, sky, through, distance in km).
fn lit_by(v: vec4f, i: i32, d: vec3f, moon: bool) -> vec3f {
  let dist = v.a * 1000.0;
  let y = shell_height(frame.eye.y, d.y, dist);
  let key = light_there(moon, y, d, dist);
  let cover = 1.0 - v.b;
  let low = max(cover - v.g, 0.0);
  var light = key * v.r + (sky_over * v.g * 0.62 + ground_under * low * 0.34) / PI;
  // THE LIGHTNING inside it, scattered on and on: what makes a flash deep in a tower light it whole.
  light += flash_light(frame.eye.xyz + d * dist, 0.02) * (cover / (4.0 * PI));
  return light + glow_round(key, v.b, i, d, moon);
}

// Layer `i` along `d`, its light premultiplied and what it lets through.
fn layer_seen(i: i32, d: vec3f, scene: f32) -> Lit {
  var out: Lit;
  out.light = vec3f(0.0);
  out.through = 1.0;
  let k = domes_in.layers[i];
  let down = k.mix.w;
  if (d.y * down < -kDomeDip) {
    return out;
  }
  let l = cloud_layer(i);
  let t = shell_distance(frame.eye.y, d.y, mix(l.shape.x, l.shape.y, select(0.3, 0.7, down < 0.0)));
  if (t <= 0.0 || t > kFadeFar) {
    return out;
  }
  // Found where the layer's middle would be, then where its cloud is.
  var b = key_at(d, t, k.newer, down);
  let at = max(b.a * 1000.0, 1.0);
  let a = key_at(d, at, k.older, down);
  if (min(a.b, b.b) > 0.99999) {
    return out;
  }
  b = key_at(d, at, k.newer, down);
  if (mix(a.b, b.b, k.mix.x) > 0.99999) {
    return out;
  }
  let dist = mix(a.a, b.a, k.mix.x) * 1000.0;
  // The scene before it hides it, softly over the depth a cloud has.
  let seen = smoothstep(0.85, 1.1, scene / max(dist, 1.0)) * (1.0 - smoothstep(kFadeNear, kFadeFar, dist));
  if (seen <= 0.0) {
    return out;
  }
  var light = vec3f(0.0);
  var through = 1.0;
  if (k.mix.y == k.mix.z) {
    let v = torn(mix(a, b, k.mix.x), i, d, k.mix.z > 0.5);
    light = lit_by(v, i, d, k.mix.z > 0.5);
    through = v.b;
  } else {
    let older = torn(a, i, d, k.mix.y > 0.5);
    let newer = torn(b, i, d, k.mix.z > 0.5);
    light = mix(lit_by(older, i, d, k.mix.y > 0.5), lit_by(newer, i, d, k.mix.z > 0.5), k.mix.x);
    through = mix(older.b, newer.b, k.mix.x);
  }
  // Under a deck a sheet is the deck: what the ground is lit by, so the two agree.
  let cover = 1.0 - through;
  light = mix(light, deck_luminance(d) * cover, 0.5 * frame.weather.y * (1.0 - l.look.y));
  out.light = through_air(light, cover, d, dist) * seen;
  out.through = 1.0 - seen * cover;
  return out;
}

fn finish(light: vec3f, through: f32, d: vec3f, uv: vec2f) -> vec4f {
  // Over the moon's disc the post pass leaves the picture to the cones (frame.wgsl's
  // night_vision), for the disc's own light: the cloud's in front of it is the rods' as anywhere.
  let c = vec4f(mix(light, rods(light), on_moon(d)), 1.0 - through);
  return local_fog_over(valley_fog_over(c, uv, 1e30), uv, 1e30);
}

// Every layer but `inside` along `d` before the scene `scene` m off, nearest first, behind `front`.
fn layers_over(d: vec3f, scene: f32, inside: i32, front: Lit) -> Lit {
  var out = front;
  for (var n = 0; n < i32(domes_in.info.x); n++) {
    let i = i32(domes_in.order[n]);
    if (i == inside) {
      continue;
    }
    let s = layer_seen(i, d, scene);
    out.light += out.through * s.light;
    out.through *= s.through;
    if (out.through < 1e-6) {
      break;
    }
  }
  return out;
}

// The cloud on the ray at `uv` before the scene `scene` m off; `inside` the layer the eye is in
// (-1 none), whose march starts `jitter` of a step in.
fn cloud_over(uv: vec2f, scene: f32, inside: i32, jitter: f32) -> vec4f {
  let d = view_ray(frame, uv);
  var light = vec3f(0.0);
  var through = 1.0;
  if (inside >= 0) {
    march = domes_in.inside;
    let ray = march_ray(d, scene, 0.0015, jitter);
    if (ray.through < 1.0) {
      let moon = domes_in.layers[inside].mix.z > 0.5;
      let own = lit_by(vec4f(ray.key, ray.sky, ray.through, ray.dist * 1e-3), inside, d, moon);
      light = through_air(own, 1.0 - ray.through, d, ray.dist);
      through = ray.through;
    }
  }
  let c = layers_over(d, scene, inside, Lit(light, through));
  return finish(c.light, c.through, d, uv);
}

// THE CLOUD FOR WHAT MIRRORS THE SKY (render/wgsl/clouded_sky.wgsl reads it): the lit cloud in every
// direction over the horizon, on a small square of its own, its transmittance in alpha. Each texel
// the mean of four rays; a layer the eye is in is left out.
@fragment
fn fs_seen(in: VertexOut) -> @location(0) vec4f {
  sky_over = in.sky;
  ground_under = in.ground;
  zoomed = 1.0;
  let texel = vec2f(dpdx(in.uv.x), dpdy(in.uv.y));
  var sum = vec4f(0.0);
  for (var k = 0; k < 4; k++) {
    let at = in.uv + (vec2f(f32(k & 1), f32(k >> 1)) - 0.5) * 0.5 * texel;
    let c = layers_over(dome_dir(at, 1.0), kSky, i32(domes_in.info.z), Lit(vec3f(0.0), 1.0));
    sum += vec4f(c.light, c.through);
  }
  return 0.25 * sum;
}

// THE CLOUD OVER THE OPEN SKY at half the frame's size, its transmittance in alpha: a dome's texel
// spans several pixels, so nothing is lost by it. Rays whose ground is nearer than any cloud are
// left out.
@fragment
fn fs_lit(in: VertexOut) -> @location(0) vec4f {
  let top = vec2i(textureDimensions(scene_depth)) - 1;
  let q = vec2i(in.position.xy) * 2;
  // The farthest of the pixels round it that the picture may read it for.
  var z = 1.0;
  for (var k = 0; k < 4; k++) {
    z = min(z, textureLoad(scene_depth, clamp(q + vec2i(k & 1, k >> 1) * 3 - 1, vec2i(0), top), 0));
  }
  if (z > 0.0 && scene_dist(in.uv, z) < domes_in.info.w) {
    return vec4f(0.0, 0.0, 0.0, 1.0);
  }
  sky_over = in.sky;
  ground_under = in.ground;
  zoomed = magnified();
  let c = cloud_over(in.uv, kSky, -1, 0.5);
  return vec4f(c.rgb, 1.0 - c.a);
}

// Laid over the frame: over the open sky as it was lit, over ground nearer than any cloud not at
// all, and where a summit stands among them worked out for the pixel.
@group(1) @binding(5) var lit_sky: texture_2d<f32>;

@fragment
fn fs_main(in: VertexOut) -> @location(0) vec4f {
  let z = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  if (z > 0.0) {
    let scene = scene_dist(in.uv, z);
    if (scene < domes_in.info.w) {
      return vec4f(0.0);
    }
    sky_over = in.sky;
    ground_under = in.ground;
    zoomed = magnified();
    return cloud_over(in.uv, scene, -1, 0.5);
  }
  let c = textureSampleLevel(lit_sky, linear_clamp, in.uv, 0.0);
  return vec4f(c.rgb, 1.0 - c.a);
}

@fragment
fn fs_inside(in: VertexOut) -> @location(0) vec4f {
  sky_over = in.sky;
  ground_under = in.ground;
  zoomed = magnified();
  let z = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  let jitter = fract(52.9829189 * fract(dot(in.position.xy + 5.588238 * f32(u32(frame.time.y) % 64u),
                                            vec2f(0.06711056, 0.00583715))));
  return cloud_over(in.uv, scene_dist(in.uv, z), i32(domes_in.info.z), jitter);
}
