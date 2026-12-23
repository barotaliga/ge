// THE CLOUD'S SHAPES, a 128^3 noise made on the GPU the first time a frame has cloud to draw
// (render/cloud_dome.cpp): what the march carves the lumps, the wisps and the detail of every
// layer from. It tiles, and carries mips so far cloud reads it no finer than it is seen:
//   r  BILLOWS: cellular noise at 4, 8 and 16 cells across the tile, 1 at each cell's middle and
//      falling to the seams between: the cauliflower.
//   g  and a: two fields of gradient noise at 4 .. 32 cells, 0..1 about a half: the ragged edge,
//      and as a pair the push that bends whatever is read after it.
//   b  STRANDS: gradient noise folded at its zero, sharp crests between broad hollows: ice's hairs.
// `shapes_main` makes the first mip, `shapes_mip` each next one from the one before.
@group(0) @binding(0) var shapes_out: texture_storage_3d<rgba8unorm, write>;
@group(0) @binding(1) var shapes_in: texture_3d<f32>;

// render/cloud_dome.cpp's kShapeSize.
const kShapeSize = 128.0;

// Three uniform numbers of a lattice point of a field `period` cells across, 0..1.
fn hash3(cell: vec3i, period: i32, seed: u32) -> vec3f {
  let w = vec3u(((cell % period) + period) % period);
  var v = w * vec3u(1664525u, 1013904223u, 2654435761u) + vec3u(seed * 977u + 11u, seed, seed * 31u);
  v.x += v.y * v.z;
  v.y += v.z * v.x;
  v.z += v.x * v.y;
  v ^= v >> vec3u(16u);
  v.x += v.y * v.z;
  v.y += v.z * v.x;
  v.z += v.x * v.y;
  return vec3f(v >> vec3u(8u)) / 16777216.0;
}

// Gradient noise of `period` cells across the tile at the tile point `u`, about -1..1.
fn gradient(u: vec3f, period: i32, seed: u32) -> f32 {
  let x = u * f32(period);
  let i = vec3i(floor(x));
  let f = fract(x);
  let w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  var sum = 0.0;
  for (var k = 0; k < 8; k++) {
    let o = vec3i(k & 1, (k >> 1) & 1, k >> 2);
    let g = normalize(hash3(i + o, period, seed) * 2.0 - 1.0 + vec3f(1e-4));
    let near = mix(1.0 - w, w, vec3f(o));
    sum += near.x * near.y * near.z * dot(g, f - vec3f(o));
  }
  return sum * 1.6;
}

// Cellular noise: one minus the distance to the nearest of the cells' points, 0..1.
fn cells(u: vec3f, period: i32, seed: u32) -> f32 {
  let x = u * f32(period);
  let i = vec3i(floor(x));
  let f = fract(x);
  var best = 9.0;
  for (var k = 0; k < 27; k++) {
    let o = vec3i(k % 3, (k / 3) % 3, k / 9) - 1;
    let q = vec3f(o) + hash3(i + o, period, seed) - f;
    best = min(best, dot(q, q));
  }
  return 1.0 - min(sqrt(best), 1.0);
}

fn field(u: vec3f, seed: u32) -> f32 {
  let n = gradient(u, 4, seed) + 0.5 * gradient(u, 8, seed + 1u) + 0.25 * gradient(u, 16, seed + 2u) +
          0.125 * gradient(u, 32, seed + 3u);
  return clamp(0.5 + 0.5 * n, 0.0, 1.0);
}

@compute @workgroup_size(4, 4, 4)
fn shapes_main(@builtin(global_invocation_id) id: vec3u) {
  let u = (vec3f(id) + 0.5) / kShapeSize;
  let billow = 0.6 * cells(u, 4, 5u) + 0.27 * cells(u, 8, 6u) + 0.13 * cells(u, 16, 7u);
  let strand = 0.55 * (1.0 - abs(gradient(u, 4, 21u))) + 0.3 * (1.0 - abs(gradient(u, 8, 22u))) +
               0.15 * (1.0 - abs(gradient(u, 16, 23u)));
  let v = vec4f(clamp((billow - 0.2) / 0.62, 0.0, 1.0), field(u, 31u),
                clamp((strand - 0.45) / 0.55, 0.0, 1.0), field(u, 41u));
  textureStore(shapes_out, id, v);
}

@compute @workgroup_size(4, 4, 4)
fn shapes_mip(@builtin(global_invocation_id) id: vec3u) {
  if (any(id >= textureDimensions(shapes_out))) {
    return;
  }
  var sum = vec4f(0.0);
  for (var k = 0u; k < 8u; k++) {
    sum += textureLoad(shapes_in, id * 2u + vec3u(k & 1u, (k >> 1u) & 1u, k >> 2u), 0);
  }
  textureStore(shapes_out, id, sum / 8.0);
}
