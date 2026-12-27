// Rays on the GPU, defined: the bake's tree packed for the walk, the trace group's buffers and
// layout, the frame's bodies, and the probe the tests ask.
//
// ge:summary Rays on the GPU defined: the packed tree, the trace group, the bodies, the probe
// ge:keywords ray-tracing bvh pack_trace build_trace trace-scene trace-bodies probe_trace
// ge:skill render gpu
// ge:test tests/render_trace_test.cpp
#include "render/trace.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <string>
#include <string_view>

#include "bake/scene.hpp"
#include "core/size.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/trace_probe.wgsl.hpp"

namespace ge::render {

namespace {

float bits(uint32_t u) { return std::bit_cast<float>(u); }

// The tree every ray misses: one leaf with no triangles, its box inside out.
TracePack empty_pack() {
  TracePack p;
  p.nodes = {1, 1, 1, bits(0), -1, -1, -1, bits(0)};
  p.tris.assign(12, 0.0f);
  p.node_count = 1;
  return p;
}

constexpr size_t kRecord = 12;        // numbers a record of TracePack::tris
constexpr size_t kTexelsNumber = 16;  // texels of a mask in one number, held exactly

// The faces with holes put after the triangles: a record a face, then each picture's texels.
void pack_holes(const bake::Bvh& bvh, TracePack& p) {
  if (bvh.cut_faces.empty()) return;
  const size_t faces = bvh.tris.size();
  size_t next = faces + bvh.cut_faces.size();
  std::vector<size_t> first;
  first.reserve(bvh.holes.size());
  for (const bake::Holes& h : bvh.holes) {
    first.push_back(next);
    const size_t numbers = (h.stops.size() + kTexelsNumber - 1) / kTexelsNumber;
    next += (numbers + kRecord - 1) / kRecord;
  }
  p.tris.resize(next * kRecord, 0.0f);
  for (size_t i = 0; i < faces; ++i)
    if (bvh.cut[i] != bake::kNoHoles)
      p.tris[i * kRecord + 3] = static_cast<float>(faces + bvh.cut[i]);
  for (size_t i = 0; i < bvh.cut_faces.size(); ++i) {
    const bake::Bvh::CutFace& f = bvh.cut_faces[i];
    const bake::Holes& h = bvh.holes[f.holes];
    float* o = &p.tris[(faces + i) * kRecord];
    o[0] = f.uv[0], o[1] = f.uv[1], o[2] = f.du[0], o[3] = f.du[1];
    o[4] = f.dv[0], o[5] = f.dv[1];
    o[6] = static_cast<float>(h.width), o[7] = static_cast<float>(h.height);
    o[8] = static_cast<float>(first[f.holes]);
  }
  for (size_t m = 0; m < bvh.holes.size(); ++m) {
    const std::vector<uint8_t>& stops = bvh.holes[m].stops;
    float* o = &p.tris[0] + first[m] * kRecord;
    for (size_t t = 0; t < stops.size(); t += kTexelsNumber) {
      uint32_t word = 0;
      for (size_t k = t; k < std::min(stops.size(), t + kTexelsNumber); ++k)
        word |= (stops[k] != 0 ? 1u : 0u) << (k - t);
      o[t / kTexelsNumber] = static_cast<float>(word);
    }
  }
}

}  // namespace

TracePack pack_trace(const bake::Bvh& bvh) {
  if (bvh.tris.empty() || bvh.nodes.empty()) return empty_pack();
  TracePack p;
  p.node_count = static_cast<uint32_t>(bvh.nodes.size());
  p.tri_count = static_cast<uint32_t>(bvh.tris.size());
  p.nodes.resize(size_t{p.node_count} * 8);
  for (uint32_t i = 0; i < p.node_count; ++i) {
    const bake::BvhNode& n = bvh.nodes[i];
    float* o = &p.nodes[size_t{i} * 8];
    o[0] = n.lo[0], o[1] = n.lo[1], o[2] = n.lo[2], o[3] = bits(n.first);
    o[4] = n.hi[0], o[5] = n.hi[1], o[6] = n.hi[2], o[7] = bits(n.count);
  }
  p.tris.assign(size_t{p.tri_count} * 12, 0.0f);
  for (uint32_t i = 0; i < p.tri_count; ++i)
    for (int v = 0; v < 3; ++v)
      std::memcpy(&p.tris[size_t{i} * 12 + size_t{4} * v], &bvh.prim[size_t{i} * 9 + size_t{3} * v],
                  3 * sizeof(float));
  pack_holes(bvh, p);
  return p;
}

TracePack build_trace(std::span<const float> positions, std::span<const uint32_t> indices) {
  bake::Scene scene;
  scene.positions.assign(positions.begin(), positions.end());
  scene.indices.assign(indices.begin(), indices.end() - static_cast<long>(indices.size() % 3));
  if (scene.indices.empty()) return empty_pack();
  return pack_trace(bake::build_bvh(scene));
}

void create_trace_scene(gpu::Device& device, TraceScene& scene, const TracePack& pack) {
  const TracePack& p = pack.node_count == 0 ? empty_pack() : pack;
  const auto storage = wgpu::BufferUsage::Storage;
  scene.node_count = p.node_count;
  scene.tri_count = p.tri_count;
  scene.nodes = make_buffer(device, "trace.nodes", p.nodes.size() * sizeof(float), storage);
  scene.tris = make_buffer(device, "trace.tris",
                           std::max<size_t>(p.tris.size(), 12) * sizeof(float), storage);
  // A uniform of kTraceBodies capsules (wgsl/trace.wgsl says why it is not storage).
  scene.bodies = make_buffer(device, "trace.bodies", size_t{kTraceBodies} * 8 * sizeof(float),
                             wgpu::BufferUsage::Uniform);
  scene.info = make_buffer(device, "trace.info", 16, wgpu::BufferUsage::Uniform);
  device.queue.WriteBuffer(scene.nodes, 0, p.nodes.data(), p.nodes.size() * sizeof(float));
  if (!p.tris.empty())
    device.queue.WriteBuffer(scene.tris, 0, p.tris.data(), p.tris.size() * sizeof(float));
  scene.layout = make_layout(
      device, "trace", {Slot::storage_shade, Slot::storage_shade, Slot::uniform, Slot::uniform},
      wgpu::ShaderStage::Compute | wgpu::ShaderStage::Fragment);
  scene.group = make_group(device, "trace", scene.layout,
                           {scene.nodes, scene.tris, scene.bodies, scene.info});
  set_trace_bodies(device, scene, {});
}

void set_trace_bodies(gpu::Device& device, TraceScene& scene, std::span<const TraceBody> bodies) {
  float staged[kTraceBodies * 8];
  uint32_t n = 0;
  for (const TraceBody& b : bodies) {
    if (n == kTraceBodies) break;
    if (!(b.radius > 0)) continue;
    float* o = &staged[size_t{n++} * 8];
    o[0] = b.a[0], o[1] = b.a[1], o[2] = b.a[2], o[3] = b.radius;
    o[4] = b.b[0], o[5] = b.b[1], o[6] = b.b[2], o[7] = 0;
  }
  scene.body_count = n;
  if (n > 0) device.queue.WriteBuffer(scene.bodies, 0, staged, size_t{n} * 8 * sizeof(float));
  const uint32_t info[4] = {n, scene.node_count, scene.tri_count, 0};
  device.queue.WriteBuffer(scene.info, 0, info, sizeof info);
}

bool TraceProbeHit::hit() const { return t < kTraceMissT; }

std::vector<TraceProbeHit> probe_trace(gpu::Device& device, const TraceScene& scene,
                                       std::span<const TraceProbeRay> rays, bool any) {
  std::vector<TraceProbeHit> out(rays.size());
  if (rays.empty()) return out;
  const auto n = static_cast<uint32_t>(rays.size());
  std::vector<float> staged(size_t{n} * 8);
  for (uint32_t i = 0; i < n; ++i) {
    const TraceProbeRay& r = rays[i];
    float* o = &staged[size_t{i} * 8];
    o[0] = r.o[0], o[1] = r.o[1], o[2] = r.o[2], o[3] = r.t_min;
    o[4] = r.d[0], o[5] = r.d[1], o[6] = r.d[2], o[7] = r.t_max;
  }
  const uint64_t hit_bytes = uint64_t{n} * 8 * sizeof(float);
  wgpu::Buffer ray_buf = make_buffer(device, "trace.probe.rays", staged.size() * sizeof(float),
                                     wgpu::BufferUsage::Storage);
  wgpu::Buffer hit_buf = make_buffer(device, "trace.probe.hits", hit_bytes,
                                     wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc);
  wgpu::Buffer params = make_buffer(device, "trace.probe.params", 16, wgpu::BufferUsage::Uniform);
  device.queue.WriteBuffer(ray_buf, 0, staged.data(), staged.size() * sizeof(float));
  const uint32_t block[4] = {n, any ? 1u : 0u, 0, 0};
  device.queue.WriteBuffer(params, 0, block, sizeof block);
  const wgpu::BindGroupLayout layout =
      make_layout(device, "trace.probe", {Slot::storage_shade, Slot::storage, Slot::uniform},
                  wgpu::ShaderStage::Compute);
  const wgpu::BindGroup group =
      make_group(device, "trace.probe", layout, {ray_buf, hit_buf, params});
  wgpu::ComputePipelineDescriptor desc{};
  desc.label = "trace.probe";
  desc.layout = make_pipeline_layout(device, "trace.probe", {layout, scene.layout});
  // The walk with every node it reads counted, in this shader alone.
  std::string text{wgsl::trace_probe};
  constexpr std::string_view kRead = "let n = trace_nodes[stack[top]];";
  constexpr std::string_view kCount = "trace_visits += 1u; ";
  for (size_t at = text.find(kRead); at != text.npos;
       at = text.find(kRead, at + kCount.size() + kRead.size())) {
    text.insert(at, kCount);
  }
  desc.compute.module = gpu::create_shader(device, text, "trace_probe");
  desc.compute.entryPoint = "probe_main";
  const wgpu::ComputePipeline pipeline = device.device.CreateComputePipeline(&desc);
  wgpu::BufferDescriptor rb_desc{};
  rb_desc.label = "trace.probe.readback";
  rb_desc.size = hit_bytes;
  rb_desc.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
  wgpu::Buffer rb = device.device.CreateBuffer(&rb_desc);
  wgpu::CommandEncoder encoder = device.device.CreateCommandEncoder();
  {
    wgpu::ComputePassEncoder pass = encoder.BeginComputePass();
    pass.SetPipeline(pipeline);
    pass.SetBindGroup(0, group);
    pass.SetBindGroup(1, scene.group);
    pass.DispatchWorkgroups((n + 63) / 64);
    pass.End();
  }
  encoder.CopyBufferToBuffer(hit_buf, 0, rb, 0, hit_bytes);
  wgpu::CommandBuffer commands = encoder.Finish();
  device.queue.Submit(1, &commands);
  gpu::wait(device, rb.MapAsync(wgpu::MapMode::Read, 0, core::to_size(hit_bytes),
                                wgpu::CallbackMode::WaitAnyOnly,
                                [](wgpu::MapAsyncStatus, wgpu::StringView) {}));
  if (const auto* p =
          static_cast<const float*>(rb.GetConstMappedRange(0, core::to_size(hit_bytes)))) {
    for (uint32_t i = 0; i < n; ++i) {
      const float* h = p + size_t{i} * 8;
      out[i].t = h[0];
      out[i].normal[0] = h[1], out[i].normal[1] = h[2], out[i].normal[2] = h[3];
      out[i].body = h[4] > 0.5f;
      out[i].visits = static_cast<uint32_t>(h[5]);
    }
  }
  rb.Unmap();
  return out;
}

}  // namespace ge::render
