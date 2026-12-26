// RAYS AGAINST THE WORLD (render/trace.hpp, M104a): group 1 of a tracing pass, and the two
// questions a pass asks of it. Positions and directions are the world's (m), as the tree was
// built; a camera-relative point is `p + frame.eye.xyz`.
//
// The walk is the CPU tracer's (bake/trace.cpp) on the GPU: a short stack, the nearer child first
// so a nearest-hit search shrinks its reach early, a shadow ray stopping at the first thing it
// meets. Triangles count from either side (a shadow is cast by a face seen from behind too); a
// hit nearer than `t_min` is ignored, so a ray leaving a surface is moved off it by the caller.

struct TraceNode {
  lo: vec4f,  // xyz the box's low corner; w (its bits) the first child or triangle
  hi: vec4f,  // xyz the high corner; w (its bits) the triangle count, 0 for an inner node
}

// A still triangle: xyz of its first corner and its two edges. One with holes names, in v0.w, the
// record past the triangles that says where it is in its picture (0: it is solid):
// - v0 the first corner's place and the way to the second's; e1.xy the way to the third's, e1.zw
//   the picture's texels across and down; e2.x the first record of its picture;
// - a picture's records hold its texels row by row, sixteen to a number, 1 where light stops.
// They lie in the triangles' own array, so a tracing pass binds nothing more.
struct TraceTri {
  v0: vec4f,
  e1: vec4f,
  e2: vec4f,
}

struct TraceBodyGpu {
  a: vec4f,  // xyz one end; w the radius
  b: vec4f,  // xyz the other end
}

struct TraceInfo {
  bodies: u32,
  nodes: u32,
  tris: u32,
  spare: u32,
}

@group(1) @binding(0) var<storage, read> trace_nodes: array<TraceNode>;
@group(1) @binding(1) var<storage, read> trace_tris: array<TraceTri>;
// The bodies are a uniform of the most a frame holds (render/trace.hpp's kTraceBodies), not a
// storage buffer: a third storage binding read in a loop the count bounds crashed the software
// adapter's shader compiler in a full map's passes, and a uniform this small costs nothing.
const kTraceBodyRoom = 64u;
@group(1) @binding(2) var<uniform> trace_bodies: array<TraceBodyGpu, kTraceBodyRoom>;
@group(1) @binding(3) var<uniform> trace_info: TraceInfo;

const kTraceStack = 32u;
const kTraceMiss = 3.0e38;

struct TraceHit {
  t: f32,        // the distance along the ray (in the direction's lengths); kTraceMiss for none
  normal: vec3f, // the face's (unit, facing the way its winding does; a body's out from its axis)
  body: bool,    // a moving body's capsule, not the still world
}

// Where the ray enters the box within (t_min, t_max), or kTraceMiss.
fn trace_enter(n: TraceNode, o: vec3f, inv: vec3f, t_min: f32, t_max: f32) -> f32 {
  let a = (n.lo.xyz - o) * inv;
  let b = (n.hi.xyz - o) * inv;
  let near = max(max(min(a.x, b.x), min(a.y, b.y)), max(min(a.z, b.z), t_min));
  let far = min(min(max(a.x, b.x), max(a.y, b.y)), min(max(a.z, b.z), t_max));
  return select(kTraceMiss, near, near <= far);
}

// A triangle's distance along the ray within (t_min, t_max), or kTraceMiss (Möller–Trumbore).
fn trace_triangle(tri: TraceTri, o: vec3f, d: vec3f, t_min: f32, t_max: f32) -> f32 {
  let p = cross(d, tri.e2.xyz);
  let det = dot(tri.e1.xyz, p);
  if (abs(det) < 1e-12) {
    return kTraceMiss;
  }
  let inv = 1.0 / det;
  let s = o - tri.v0.xyz;
  let u = dot(s, p) * inv;
  if (u < 0.0 || u > 1.0) {
    return kTraceMiss;
  }
  let q = cross(s, tri.e1.xyz);
  let v = dot(d, q) * inv;
  if (v < 0.0 || u + v > 1.0) {
    return kTraceMiss;
  }
  let t = dot(tri.e2.xyz, q) * inv;
  return select(kTraceMiss, t, t > t_min && t < t_max);
}

// Whether light goes through the triangle where the ray meets it, `t` along (bake::passes).
fn trace_passes(tri: TraceTri, o: vec3f, d: vec3f, t: f32) -> bool {
  if (tri.v0.w == 0.0) {
    return false;
  }
  let p = o + d * t - tri.v0.xyz;
  let aa = dot(tri.e1.xyz, tri.e1.xyz);
  let ab = dot(tri.e1.xyz, tri.e2.xyz);
  let bb = dot(tri.e2.xyz, tri.e2.xyz);
  let pa = dot(p, tri.e1.xyz);
  let pb = dot(p, tri.e2.xyz);
  let inv = 1.0 / max(aa * bb - ab * ab, 1e-20);
  let b1 = (bb * pa - ab * pb) * inv;
  let b2 = (aa * pb - ab * pa) * inv;
  let cut = trace_tris[u32(tri.v0.w)];
  let uv = fract(cut.v0.xy + cut.v0.zw * b1 + cut.e1.xy * b2);
  let at = min(vec2u(uv * cut.e1.zw), vec2u(cut.e1.zw) - 1u);
  let texel = at.y * u32(cut.e1.z) + at.x;
  let word = texel / 16u;
  let rec = trace_tris[u32(cut.e2.x) + word / 12u];
  let k = word % 12u;
  let row = select(select(rec.e2, rec.e1, k < 8u), rec.v0, k < 4u);
  return ((u32(row[k % 4u]) >> (texel % 16u)) & 1u) == 0u;
}

// A capsule's distance along the ray within (t_min, t_max), or kTraceMiss: the nearer of the
// cylinder between its ends and the spheres at them.
fn trace_capsule(c: TraceBodyGpu, o: vec3f, d: vec3f, t_min: f32, t_max: f32) -> f32 {
  let r = c.a.w;
  let ba = c.b.xyz - c.a.xyz;
  let oa = o - c.a.xyz;
  let dd = dot(d, d);
  let baba = dot(ba, ba);
  let bard = dot(ba, d);
  let baoa = dot(ba, oa);
  let rdoa = dot(d, oa);
  let oaoa = dot(oa, oa);
  let a = baba * dd - bard * bard;
  let b = baba * rdoa - baoa * bard;
  let k = baba * oaoa - baoa * baoa - r * r * baba;
  var best = kTraceMiss;
  if (a > 1e-12) {
    let h = b * b - a * k;
    if (h >= 0.0) {
      let t = (-b - sqrt(h)) / a;
      let y = baoa + t * bard;
      if (y > 0.0 && y < baba && t > t_min && t < t_max) {
        best = t;
      }
    }
  }
  // The end spheres (both, when the axis is a point or the side missed).
  for (var e = 0u; e < 2u; e++) {
    let centre = select(c.a.xyz, c.b.xyz, e == 1u);
    let oc = o - centre;
    let sb = dot(oc, d);
    let sc = dot(oc, oc) - r * r;
    let sh = sb * sb - dd * sc;
    if (sh >= 0.0) {
      let t = (-sb - sqrt(sh)) / dd;
      if (t > t_min && t < min(t_max, best)) {
        best = t;
      }
    }
  }
  return best;
}

fn trace_inverse(d: vec3f) -> vec3f {
  let e = 1e-20;
  return 1.0 / select(d, vec3f(e), abs(d) < vec3f(e));
}

// Whether a ray is no ray: a number of it infinite or not a number. Every box test then passes, and
// the walk would visit the whole tree. Read off the bits, since a compiler may take it that no
// number is ever such a one and drop the plain comparison.
fn trace_lost(o: vec3f, d: vec3f) -> bool {
  let top = vec3u(0x7f800000u);
  return any((bitcast<vec3u>(o) & top) == top) || any((bitcast<vec3u>(d) & top) == top);
}

// Whether anything (the world or a body) lies along the ray within (t_min, t_max).
fn trace_any(o: vec3f, d: vec3f, t_min: f32, t_max: f32) -> bool {
  if (trace_lost(o, d)) {
    return false;
  }
  // Guarded by a test every ray passes: the software adapter (lavapipe) otherwise runs this loop
  // with no lanes active (all of them left the shader early) and its read of the bodies
  // follows a null buffer pointer.
  if (t_max > t_min) {
    for (var i = 0u; i < trace_info.bodies; i++) {
      if (trace_capsule(trace_bodies[i], o, d, t_min, t_max) < kTraceMiss) {
        return true;
      }
    }
  }
  let inv = trace_inverse(d);
  var stack: array<u32, kTraceStack>;
  var top = 1u;
  stack[0] = 0u;
  while (top > 0u) {
    top -= 1u;
    let n = trace_nodes[stack[top]];
    if (trace_enter(n, o, inv, t_min, t_max) >= kTraceMiss) {
      continue;
    }
    let first = bitcast<u32>(n.lo.w);
    let count = bitcast<u32>(n.hi.w);
    if (count > 0u) {
      for (var i = first; i < first + count; i++) {
        let tri = trace_tris[i];
        let t = trace_triangle(tri, o, d, t_min, t_max);
        if (t < kTraceMiss && !trace_passes(tri, o, d, t)) {
          return true;
        }
      }
      continue;
    }
    if (top + 2u <= kTraceStack) {
      stack[top] = first + 1u;
      stack[top + 1u] = first;
      top += 2u;
    }
  }
  return false;
}

// The nearest thing along the ray within (t_min, t_max): its distance and normal (t kTraceMiss
// for none).
fn trace_nearest(o: vec3f, d: vec3f, t_min: f32, t_max_in: f32) -> TraceHit {
  var hit = TraceHit(kTraceMiss, vec3f(0.0, 1.0, 0.0), false);
  var t_max = t_max_in;
  var best_tri = 0xffffffffu;
  if (trace_lost(o, d)) {
    return hit;
  }
  // Guarded by a test every ray passes: the software adapter (lavapipe) otherwise runs this loop
  // with no lanes active (all of them left the shader early) and its read of the bodies
  // follows a null buffer pointer.
  if (t_max > t_min) {
    for (var i = 0u; i < trace_info.bodies; i++) {
      let t = trace_capsule(trace_bodies[i], o, d, t_min, t_max);
      if (t < t_max) {
        t_max = t;
        let c = trace_bodies[i];
        let ba = c.b.xyz - c.a.xyz;
        let p = o + d * t - c.a.xyz;
        let h = clamp(dot(p, ba) / max(dot(ba, ba), 1e-12), 0.0, 1.0);
        hit = TraceHit(t, normalize(p - ba * h), true);
      }
    }
  }
  let inv = trace_inverse(d);
  var stack: array<u32, kTraceStack>;
  var top = 0u;
  if (trace_enter(trace_nodes[0], o, inv, t_min, t_max) < kTraceMiss) {
    stack[0] = 0u;
    top = 1u;
  }
  while (top > 0u) {
    top -= 1u;
    let n = trace_nodes[stack[top]];
    let first = bitcast<u32>(n.lo.w);
    let count = bitcast<u32>(n.hi.w);
    if (count > 0u) {
      for (var i = first; i < first + count; i++) {
        let tri = trace_tris[i];
        let t = trace_triangle(tri, o, d, t_min, t_max);
        if (t < t_max && !trace_passes(tri, o, d, t)) {
          t_max = t;
          best_tri = i;
        }
      }
      continue;
    }
    let a = trace_enter(trace_nodes[first], o, inv, t_min, t_max);
    let c = trace_enter(trace_nodes[first + 1u], o, inv, t_min, t_max);
    let a_first = a <= c;
    let near = select(first + 1u, first, a_first);
    let far = select(first, first + 1u, a_first);
    let tn = min(a, c);
    let tf = max(a, c);
    if (tf < kTraceMiss && top < kTraceStack) {
      stack[top] = far;
      top += 1u;
    }
    if (tn < kTraceMiss && top < kTraceStack) {
      stack[top] = near;
      top += 1u;
    }
  }
  if (best_tri != 0xffffffffu) {
    let tri = trace_tris[best_tri];
    hit = TraceHit(t_max, normalize(cross(tri.e1.xyz, tri.e2.xyz)), false);
  }
  return hit;
}

// A pixel's and a frame's turn in 0..1 (interleaved gradient noise moved along by the frame), so
// neighbouring pixels sample a soft shadow's light at different points and the frames between
// them fill in what one pixel misses.
fn trace_turn(px: vec2f, frame_index: u32) -> f32 {
  let q = px + 5.588238 * f32(frame_index % 64u);
  return fract(52.9829189 * fract(dot(q, vec2f(0.06711056, 0.00583715))));
}

// The share of a round light (centre `c`, radius `r`, world m) that a point `p` (already moved off
// its surface) sees, by `rays` shadow rays to points spread over the light's disc as `p` sees it,
// the spread turned by `turn`; a light with no radius is one ray to its centre. A ray stops short
// of the light by its radius, so the light's own fitting never shadows it.
fn trace_light_seen(p: vec3f, c: vec3f, r: f32, turn: f32, rays: u32) -> f32 {
  let to = c - p;
  let dist = length(to);
  if (dist <= r + 1e-3) {
    return 1.0;
  }
  let w = to / dist;
  let up = select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(w.y) > 0.9);
  let ax = normalize(cross(up, w));
  let ay = cross(w, ax);
  let n = max(rays, 1u);
  var seen = 0.0;
  for (var k = 0u; k < n; k++) {
    // A golden-angle spiral over the disc, turned by the pixel's noise.
    let f = (f32(k) + 0.5 + turn) / f32(n);
    let s = sqrt(fract(f)) * r;
    let a = (f32(k) * 2.39996323 + turn * 6.28318531);
    let target_pt = c + (ax * cos(a) + ay * sin(a)) * s;
    let d = target_pt - p;
    let len = length(d);
    if (!trace_any(p, d / len, 0.0, max(len - r, 0.0))) {
      seen += 1.0;
    }
  }
  return seen / f32(n);
}
