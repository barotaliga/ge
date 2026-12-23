// BLOOM (render/bloom.hpp): the chain's three kernels. `first` and `down` read the level above
// (the post pass's input, or the last down level) and write the next; `up` reads the level below
// it (an up level, or the smallest down level) and the down level it sits on. Alpha carries
// the number of levels a texel sums: 1 on a down level, one more on each up level.
//
// Most of the pass is its reads, so each kernel reads as little as gives its sum: `first_halves`
// and `down_halves`, for a level exactly half its source, share the boxes neighbouring texels have
// in common across a workgroup (181 reads for 64 texels, where a texel on its own takes 13), and
// `up` takes the tent's nine reads as four.

@group(0) @binding(0) var src: texture_2d<f32>;
@group(0) @binding(1) var lin: sampler;
@group(0) @binding(2) var dst: texture_storage_2d<rgba16float, write>;
@group(0) @binding(3) var base: texture_2d<f32>;  // up: the down level this one adds to

fn tap(uv: vec2f) -> vec3f {
  return textureSampleLevel(src, lin, uv, 0.0).rgb;
}

fn tap4(uv: vec2f) -> vec4f {
  return textureSampleLevel(src, lin, uv, 0.0);
}

fn luma(c: vec3f) -> f32 {
  return dot(c, vec3f(0.2126, 0.7152, 0.0722));
}

// Whether every channel is a finite number: tested on the bits (an exponent of all ones is an
// infinity or a NaN), which no compiler may fold away as it may `x != x`.
fn finite3(c: vec3f) -> bool {
  let e = vec3u(0x7f800000u);
  return all((bitcast<vec3u>(c) & e) != e);
}

// The 13-tap downsample's five boxes, the centre one first, put together: the centre 2x2 box at half
// the weight and the four corner boxes at an eighth each. `karis`: each box weighed by 1 / (1 +
// its brightness), so one bright texel cannot dominate.
fn weigh_boxes(centre: vec3f, c0: vec3f, c1: vec3f, c2: vec3f, c3: vec3f, karis: bool) -> vec3f {
  var boxes = array<vec3f, 5>(centre, c0, c1, c2, c3);
  let weights = array<f32, 5>(0.5, 0.125, 0.125, 0.125, 0.125);
  var sum = vec3f(0.0);
  var total = 0.0;
  for (var n = 0; n < 5; n++) {
    var w = weights[n];
    if (karis) {
      // A box with a texel that is not a number (an infinity, a NaN) is left out: the blur
      // would smear it over a block of the picture, which the post pass shows black.
      if (!finite3(boxes[n])) {
        continue;
      }
      w /= 1.0 + luma(boxes[n]);
    }
    sum += boxes[n] * w;
    total += w;
  }
  return select(vec3f(0.0), sum / total, total > 0.0);
}

// The 13 taps at `uv` (a texel of the source is `t`), for a level of any size.
fn down13(uv: vec2f, t: vec2f, karis: bool) -> vec3f {
  let a = tap(uv + t * vec2f(-2.0, -2.0));
  let b = tap(uv + t * vec2f(0.0, -2.0));
  let c = tap(uv + t * vec2f(2.0, -2.0));
  let d = tap(uv + t * vec2f(-2.0, 0.0));
  let e = tap(uv);
  let f = tap(uv + t * vec2f(2.0, 0.0));
  let g = tap(uv + t * vec2f(-2.0, 2.0));
  let h = tap(uv + t * vec2f(0.0, 2.0));
  let i = tap(uv + t * vec2f(2.0, 2.0));
  let j = tap(uv + t * vec2f(-1.0, -1.0));
  let k = tap(uv + t * vec2f(1.0, -1.0));
  let l = tap(uv + t * vec2f(-1.0, 1.0));
  let m = tap(uv + t * vec2f(1.0, 1.0));
  return weigh_boxes((j + k + l + m) * 0.25, (a + b + d + e) * 0.25, (b + c + e + f) * 0.25,
                     (d + e + g + h) * 0.25, (e + f + h + i) * 0.25, karis);
}

fn downsample(id: vec2u, karis: bool) {
  let size = textureDimensions(dst);
  if (id.x >= size.x || id.y >= size.y) {
    return;
  }
  let uv = (vec2f(id) + 0.5) / vec2f(size);
  let t = 1.0 / vec2f(textureDimensions(src));
  textureStore(dst, id, vec4f(down13(uv, t, karis), 1.0));
}

@compute @workgroup_size(8, 8)
fn first(@builtin(global_invocation_id) id: vec3u) {
  downsample(id.xy, true);
}

@compute @workgroup_size(8, 8)
fn down(@builtin(global_invocation_id) id: vec3u) {
  downsample(id.xy, false);
}

// THE SAME FOR A LEVEL HALF ITS SOURCE. A texel's nine even taps are then its neighbours' middle
// taps, and its four odd ones the corners it shares with them, so the workgroup reads each once:
// `middles` a 10 x 10 grid (its 8 x 8 texels and a ring round them), `corners` 9 x 9 (each texel's
// upper left).
const kMiddles = 100u;
const kReads = 181u;
var<workgroup> middles: array<vec3f, 100>;
var<workgroup> corners: array<vec3f, 81>;

fn read_shared(group: vec3u, index: u32) {
  let t = 1.0 / vec2f(textureDimensions(src));
  let origin = vec2i(group.xy * 8u);
  for (var n = index; n < kReads; n += 64u) {
    if (n < kMiddles) {
      let at = origin + vec2i(vec2u(n % 10u, n / 10u)) - 1;
      middles[n] = tap((vec2f(at) * 2.0 + 1.0) * t);
    } else {
      let m = n - kMiddles;
      let at = origin + vec2i(vec2u(m % 9u, m / 9u));
      corners[m] = tap(vec2f(at) * 2.0 * t);
    }
  }
}

fn downsample_shared(id: vec2u, local: vec2u, karis: bool) {
  let size = textureDimensions(dst);
  if (id.x >= size.x || id.y >= size.y) {
    return;
  }
  let m = (local.y + 1u) * 10u + local.x + 1u;
  let c = local.y * 9u + local.x;
  let e = middles[m];
  let b = middles[m - 10u];
  let d = middles[m - 1u];
  let f = middles[m + 1u];
  let h = middles[m + 10u];
  let sum = weigh_boxes(
      (corners[c] + corners[c + 1u] + corners[c + 9u] + corners[c + 10u]) * 0.25,
      (middles[m - 11u] + b + d + e) * 0.25, (b + middles[m - 9u] + e + f) * 0.25,
      (d + e + middles[m + 9u] + h) * 0.25, (e + f + h + middles[m + 11u]) * 0.25, karis);
  textureStore(dst, id, vec4f(sum, 1.0));
}

@compute @workgroup_size(8, 8)
fn first_halves(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_index) index: u32,
                @builtin(global_invocation_id) id: vec3u,
                @builtin(local_invocation_id) local: vec3u) {
  read_shared(group, index);
  workgroupBarrier();
  downsample_shared(id.xy, local.xy, true);
}

@compute @workgroup_size(8, 8)
fn down_halves(@builtin(workgroup_id) group: vec3u, @builtin(local_invocation_index) index: u32,
               @builtin(global_invocation_id) id: vec3u,
               @builtin(local_invocation_id) local: vec3u) {
  read_shared(group, index);
  workgroupBarrier();
  downsample_shared(id.xy, local.xy, false);
}

// The level below through a 3x3 tent (one of its texels apart), plus the down level here. Along an
// axis the tent's three bilinear reads (1, 2, 1) at `f` of the way from texel i to the next weigh
// texels i-1 .. i+2 by 1-f, 2-f, 1+f and f; one bilinear read gives each pair, so two an axis.
@compute @workgroup_size(8, 8)
fn up(@builtin(global_invocation_id) id: vec3u) {
  let size = textureDimensions(dst);
  if (id.x >= size.x || id.y >= size.y) {
    return;
  }
  let below = vec2f(textureDimensions(src));
  let p = (vec2f(id.xy) + 0.5) / vec2f(size) * below - 0.5;
  let i = floor(p);
  let f = p - i;
  let near = 3.0 - 2.0 * f;
  let far = 1.0 + 2.0 * f;
  let lo = (i - 0.5 + (2.0 - f) / near) / below;
  let hi = (i + 1.5 + f / far) / below;
  let sum = (tap4(lo) * near.x + tap4(vec2f(hi.x, lo.y)) * far.x) * near.y +
            (tap4(vec2f(lo.x, hi.y)) * near.x + tap4(hi) * far.x) * far.y;
  // Alpha counts the levels summed (each down level writes 1), so the post pass can average.
  let here = textureLoad(base, vec2i(id.xy), 0);
  textureStore(dst, id.xy, here + sum / 16.0);
}
