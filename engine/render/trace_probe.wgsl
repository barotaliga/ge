// RAYS ASKED ONE BY ONE (render/trace.hpp's `probe_trace`, labs and tests): each invocation takes
// one ray from the list and writes what the world's tree and bodies answer, so the GPU's walk can
// be held against the CPU tracer's (bake/trace.hpp) ray for ray.

#include "render/wgsl/trace.wgsl"

struct ProbeRay {
  o: vec4f,  // xyz the origin; w t_min
  d: vec4f,  // xyz the direction; w t_max
}

struct ProbeParams {
  count: u32,
  any: u32,  // 1: `trace_any` (t 0 for a hit); 0: `trace_nearest`
  spare0: u32,
  spare1: u32,
}

@group(0) @binding(0) var<storage, read> rays: array<ProbeRay>;
@group(0) @binding(1) var<storage, read_write> hits: array<vec4f>;  // t, normal xyz; 1 a body, visits
@group(0) @binding(2) var<uniform> probe: ProbeParams;

// The nodes the ray looked into: probe_trace puts the counting line where the walk marks a visit
// ("probe: a node visited"), so no other shader carries it.
var<private> trace_visits: u32;

@compute @workgroup_size(64)
fn probe_main(@builtin(global_invocation_id) id: vec3u) {
  let i = id.x;
  if (i >= probe.count) {
    return;
  }
  let r = rays[i];
  if (probe.any == 1u) {
    let blocked = trace_any(r.o.xyz, r.d.xyz, r.o.w, r.d.w);
    hits[i * 2u] = vec4f(select(kTraceMiss, 0.0, blocked), 0.0, 0.0, 0.0);
    hits[i * 2u + 1u] = vec4f(0.0, f32(trace_visits), 0.0, 0.0);
    return;
  }
  let h = trace_nearest(r.o.xyz, r.d.xyz, r.o.w, r.d.w);
  hits[i * 2u] = vec4f(h.t, h.normal);
  hits[i * 2u + 1u] = vec4f(select(0.0, 1.0, h.body), f32(trace_visits), 0.0, 0.0);
}
