// AMBIENT OCCLUSION BY RAYS (render/ao.hpp § Traced, M104c): the "ao" pass's search done by
// tracing instead of searching the depth. Each half-size texel rebuilds its surface from the depth
// as the search does, then sends `kRays` short rays over the hemisphere round its normal (cosine
// weighted) into the world's tree and its bodies (render/trace.hpp); a ray that meets something
// within the radius closes that share of the sky, fading out over the radius's outer part. Seen
// from the world itself, a crease is shaded whether or not its blocker is on the screen, and
// nothing halos at a depth edge. The directions turn with the texel and the frame so any 3 x 3
// texels hold their turns evenly, which the smoothing that follows ("ao.blur") averages.
//
// Writes what the search writes: r the occlusion times the strength, g the depth worked at.

#include "render/wgsl/frame_types.wgsl"
#include "render/wgsl/trace.wgsl"

override kRays: u32 = 4u;

@group(0) @binding(0) var<uniform> frame: Frame;
struct Params {
  look: vec4f,  // the radius (m), the strength (0..1)
}
@group(0) @binding(1) var<uniform> params: Params;
@group(0) @binding(2) var depth: texture_depth_2d;  // reversed-z: 0 where nothing was drawn
@group(0) @binding(3) var dst: texture_storage_2d<rgba16float, write>;

const kFalloff = 0.6;  // the outer share of the radius over which a blocker fades out

fn point_at(p: vec2f, z: f32) -> vec3f {
  let uv = p * frame.size.zw;
  let c = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
  return c.xyz / c.w;
}

fn depth_at(p: vec2i) -> f32 {
  return textureLoad(depth, clamp(p, vec2i(0), vec2i(frame.size.xy) - 1), 0);
}

// The difference across a point from the nearer neighbour of a pair that something was drawn at
// (`za`, `zb` their depths), so an edge takes the side it belongs to. Neither (a thing one pixel
// wide before the sky): none, since a place no surface is at is not a number to work with.
fn nearer(c: vec3f, a: vec3f, za: f32, b: vec3f, zb: f32) -> vec3f {
  if (za <= 0.0 && zb <= 0.0) {
    return vec3f(0.0);
  }
  let da = c - a;
  let db = b - c;
  return select(db, da, zb <= 0.0 || (za > 0.0 && dot(da, da) < dot(db, db)));
}

fn noise(p: vec2f) -> f32 {
  return fract(52.9829189 * fract(dot(p, vec2f(0.06711056, 0.00583715))));
}

@compute @workgroup_size(8, 8)
fn main(@builtin(global_invocation_id) id: vec3u) {
  let half = textureDimensions(dst);
  if (any(id.xy >= half)) {
    return;
  }
  let t = vec2i(id.xy);
  let n_frame = u32(frame.time.y);
  let sub = vec2i(i32(n_frame & 1u), i32((n_frame >> 1u) & 1u));
  let px = t * 2 + sub;
  let z = depth_at(px);
  if (z <= 0.0) {
    textureStore(dst, t, vec4f(0.0, 0.0, 0.0, 1.0));
    return;
  }
  let pc = vec2f(px) + 0.5;
  let p = point_at(pc, z);
  let v = normalize(-p);
  // Beside it left, right, up and down.
  let zs = vec4f(depth_at(px - vec2i(1, 0)), depth_at(px + vec2i(1, 0)), depth_at(px - vec2i(0, 1)),
                 depth_at(px + vec2i(0, 1)));
  let l = point_at(pc - vec2f(1.0, 0.0), zs.x);
  let r = point_at(pc + vec2f(1.0, 0.0), zs.y);
  let u = point_at(pc - vec2f(0.0, 1.0), zs.z);
  let d = point_at(pc + vec2f(0.0, 1.0), zs.w);
  let face = cross(nearer(p, l, zs.x, r, zs.y), nearer(p, u, zs.z, d, zs.w));
  if (dot(face, face) <= 0.0) {
    textureStore(dst, t, vec4f(0.0, z, 0.0, 1.0));  // no surface to shade
    return;
  }
  var n = normalize(face);
  if (dot(n, v) < 0.0) {
    n = -n;
  }
  // A basis round the normal.
  let up = select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(n.y) > 0.9);
  let tx = normalize(cross(up, n));
  let ty = cross(n, tx);
  let radius = params.look.x;
  let dist = length(p);
  // Off the surface by a little more far away, where the depth's own steps are coarser.
  let o = p + frame.eye.xyz + n * (0.004 + 0.002 * dist);
  // The 3 x 3 interleave: each texel of a 3 x 3 block a ninth of the turn and of the rings.
  let cell = u32(((t.x % 3) + 3) % 3 + (((t.y % 3) + 3) % 3) * 3);
  let shift = f32(n_frame % 64u) * 0.618034;
  let turn = fract((f32(cell) + 0.5) / 9.0 + shift + noise(vec2f(t)) * 0.11);
  let ring = fract(noise(vec2f(f32(t.y), f32(t.x)) + 17.0 + f32(n_frame % 64u)) + f32(cell) / 9.0);
  var shut = 0.0;
  for (var k = 0u; k < kRays; k++) {
    // Cosine weighted: a point on the disc lifted onto the hemisphere.
    let a = (f32(k) + turn) * (2.0 * PI / f32(kRays));
    let s = sqrt(fract(ring + f32(k) * 0.381966));
    let disc = vec2f(cos(a), sin(a)) * s;
    let dir = tx * disc.x + ty * disc.y + n * sqrt(max(1.0 - s * s, 0.0));
    let hit = trace_nearest(o, dir, 0.0, radius);
    if (hit.t < kTraceMiss) {
      shut += clamp((radius - hit.t) / (radius * kFalloff), 0.0, 1.0);
    }
  }
  shut /= f32(kRays);
  textureStore(dst, t, vec4f(shut * params.look.y, z, 0.0, 1.0));
}
