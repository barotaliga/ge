// RAYS ON THE GPU (docs/rendering.md § Ray tracing, M104a): a world's still triangles in a bounding
// volume hierarchy the GPU walks, and the moving bodies round them as capsules, so a pass can ask
// what a ray meets. The trace runs in plain compute (`wgsl/trace.wgsl`), so it works on every
// adapter Dawn has, the software one included; a hardware ray query can take its place later
// behind a feature tier without the passes that call it changing (M104f).
//
// THE TREE is the light bake's (`bake::build_bvh`: binned surface-area splits, one fixed order),
// built once when a world loads and packed as it is: a node is two vec4s (its box's low corner
// and its first child or triangle; its high corner and its triangle count, 0 for an inner node),
// a triangle three (its first corner and its two edges). Its two children sit side by side, the
// left at `first`. Every position is the world's, m, the frame's own (`FrameUniforms::eye` is the
// eye in the same space).
//
// THE BODIES are what moves (players, monsters, a ragdoll's limbs, items): up to `kTraceBodies`
// capsules (two ends and a radius) a frame, set whole by `set_trace_bodies` and tested one by one
// after the tree. A capsule is the shape a figure's shadow needs and costs a ray a few
// multiplies.
//
// THE GROUP: a pass that traces binds `TraceScene::group` as its group 1 (compute or fragment)
// and includes `render/wgsl/trace.wgsl`, which declares group 1's bindings and the two questions:
// `trace_any` (a shadow ray: does anything lie between two points) and `trace_nearest` (the
// nearest hit, its distance and the face's normal). A world with no triangles gets a one-node
// tree that every ray misses, so the passes need no second path.
//
// ge:summary Rays on the GPU: the still world's BVH and the moving bodies' capsules, in compute
// ge:keywords ray-tracing raytrace r_raytrace bvh trace_any trace_nearest capsule shadow-ray
// ge:keywords compute-trace trace-scene trace-bodies acceleration-structure
// ge:skill render gpu
// ge:test tests/render_trace_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "bake/trace.hpp"
#include "gpu/device.hpp"

namespace ge::render {

// Capsules a frame at most; the rest are dropped (wgsl/trace.wgsl kTraceBodyRoom).
inline constexpr uint32_t kTraceBodies = 64;

struct TraceBody {
  float a[3] = {0, 0, 0};  // one end, world m
  float b[3] = {0, 0, 0};  // the other (a sphere when it is `a`)
  float radius = 0;        // m
};

// The tree packed for the GPU: what `create_trace_scene` uploads. CPU only, so a test can hold
// the packing against the tree it came from.
struct TracePack {
  std::vector<float> nodes;  // 8 a node: lo xyz, first (its bits); hi xyz, count (its bits)
  // 12 a triangle: v0, e1, e2, each with a fourth, v0's naming the triangle's holes; then the
  // records of the faces with holes and of their pictures (wgsl/trace.wgsl's TraceTri).
  std::vector<float> tris;
  uint32_t node_count = 0, tri_count = 0;
};

TracePack pack_trace(const bake::Bvh& bvh);
// The tree over a world's triangles: `positions` three floats a vertex (world m), `indices` three
// a triangle. Built on the CPU in the bake's fixed order.
TracePack build_trace(std::span<const float> positions, std::span<const uint32_t> indices);

struct TraceScene {
  wgpu::Buffer nodes, tris, bodies, info;
  wgpu::BindGroupLayout layout;  // group 1 of a tracing pass, its stages compute and fragment
  wgpu::BindGroup group;
  uint32_t node_count = 0, tri_count = 0, body_count = 0;
};

// The buffers, the layout and the group, made once at the world's load (nothing is made after).
void create_trace_scene(gpu::Device& device, TraceScene& scene, const TracePack& pack);
// This frame's bodies (the first `kTraceBodies`; a capsule with a radius of 0 is left out).
void set_trace_bodies(gpu::Device& device, TraceScene& scene, std::span<const TraceBody> bodies);

// LABS AND TESTS: rays asked one by one (`trace_probe.wgsl`), what the GPU's walk answers for
// each. Makes its pipeline and buffers on every call and waits for the answer, so never in a frame.
struct TraceProbeRay {
  float o[3] = {0, 0, 0};
  float d[3] = {0, 0, 1};
  float t_min = 1e-4f, t_max = 1e30f;
};
struct TraceProbeHit {
  float t = 0;  // kTraceMissT for none; with `any`, 0 for a hit
  float normal[3] = {0, 0, 0};
  bool body = false;
  uint32_t visits = 0;  // the tree's nodes it looked into
  bool hit() const;
};
inline constexpr float kTraceMissT = 3.0e38f;  // wgsl/trace.wgsl's kTraceMiss
std::vector<TraceProbeHit> probe_trace(gpu::Device& device, const TraceScene& scene,
                                       std::span<const TraceProbeRay> rays, bool any);

}  // namespace ge::render
