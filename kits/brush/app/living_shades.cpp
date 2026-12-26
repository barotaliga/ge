// ge:summary Defines shadows of world triangles in the living light: plan and pass
// ge:keywords living-shades plan_living_shades encode_living_shades depth-only shade-atlas viewport
// ge:skill brush render
// ge:test tests/brush_living_shades_test.cpp
#include "brush/app/living_shades.hpp"

#include <algorithm>
#include <cstring>

#include "brush/app/living_shades.wgsl.hpp"

namespace ge::brush::app {

namespace r = render;

void plan_living_shades(std::span<const r::RelightPair> pairs, std::span<const ShadeBody> bodies,
                        std::span<const float> corners, std::vector<ShadeRun>& runs,
                        std::vector<float>& kept) {
  constexpr uint32_t kNowhere = ~0u;
  runs.clear();
  kept.clear();
  std::vector<uint32_t> put(bodies.size(), kNowhere);
  for (uint32_t p = 0; p < pairs.size(); ++p) {
    for (size_t b = 0; b < bodies.size(); ++b) {
      const ShadeBody& body = bodies[b];
      if (body.figure < 0 || uint32_t(body.figure) != pairs[p].figure || body.count == 0) continue;
      const size_t from = size_t(body.first) * 3, size = size_t(body.count) * 3;
      if (from + size > corners.size()) continue;
      if (put[b] == kNowhere) {
        put[b] = uint32_t(kept.size() / 3);
        const std::span<const float> of = corners.subspan(from, size);
        kept.insert(kept.end(), of.begin(), of.end());
      }
      runs.push_back({p, put[b], body.count});
    }
  }
}

void create_living_shades(gpu::Device& device, gpu::PipelineSet& pipelines, LivingShades& shades) {
  if (shades.made) return;
  shades.layout =
      r::make_layout(device, "living.things", {r::Slot::storage_read}, wgpu::ShaderStage::Vertex);
  shades.views = r::make_buffer(device, "living.things.views",
                                uint64_t{r::kRelightPairs} * sizeof(r::RelightPair::view),
                                wgpu::BufferUsage::Storage);
  shades.group = r::make_group(device, "living.things", shades.layout, {shades.views});
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::living_shades, "living.things");
  wgpu::VertexAttribute at{};
  at.format = wgpu::VertexFormat::Float32x3;
  wgpu::VertexBufferLayout corner{};
  corner.arrayStride = 3 * sizeof(float);
  corner.attributeCount = 1;
  corner.attributes = &at;
  // Both sides of a face: a cape or a flag is one sheet, and nothing drawn here reads its own tile.
  wgpu::DepthStencilState depth{};
  depth.format = wgpu::TextureFormat::Depth32Float;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Less;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "living.things";
  desc.layout = r::make_pipeline_layout(device, "living.things", {shades.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_shade";
  desc.vertex.bufferCount = 1;
  desc.vertex.buffers = &corner;
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = wgpu::CullMode::None;
  desc.depthStencil = &depth;
  shades.pipeline = pipelines.add_render(device, desc);
  shades.made = true;
}

void prepare_living_shades(gpu::Device& device, LivingShades& shades, const r::Relight& relight,
                           std::span<const ShadeBody> bodies, std::span<const float> corners) {
  plan_living_shades(relight.pairs, bodies, corners, shades.runs, shades.kept);
  if (!shades.made || shades.runs.empty()) {
    shades.runs.clear();
    return;
  }
  constexpr size_t kView = std::size(r::RelightPair{}.view);
  std::vector<float> views(relight.pairs.size() * kView);
  for (size_t p = 0; p < relight.pairs.size(); ++p)
    std::copy_n(relight.pairs[p].view, kView, views.begin() + std::ptrdiff_t(p * kView));
  device.queue.WriteBuffer(shades.views, 0, views.data(), views.size() * sizeof(float));
  if (shades.kept.size() > shades.room) {
    shades.room = std::max<uint64_t>({shades.kept.size(), shades.room * 2, 1u << 16});
    shades.corners = r::make_buffer(device, "living.things.corners", shades.room * sizeof(float),
                                    wgpu::BufferUsage::Vertex);
  }
  device.queue.WriteBuffer(shades.corners, 0, shades.kept.data(),
                           shades.kept.size() * sizeof(float));
}

void encode_living_shades(const LivingShades& shades, const r::Relight& relight,
                          const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                          wgpu::CommandEncoder& encoder, bool after) {
  if (shades.runs.empty()) return;
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = relight.shade_view;
  depth.depthLoadOp = after ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = 1.0f;
  wgpu::RenderPassDescriptor desc{};
  desc.label = "living.things";
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "living.things");
  pass.SetPipeline(pipelines.render(shades.pipeline));
  pass.SetBindGroup(0, shades.group);
  pass.SetVertexBuffer(0, shades.corners);
  for (const ShadeRun& run : shades.runs) {
    const r::RelightPair& p = relight.pairs[run.pair];
    const auto side = static_cast<float>(p.side);
    pass.SetViewport(static_cast<float>(p.x), static_cast<float>(p.y), side, side, 0, 1);
    pass.Draw(run.count, 1, run.first, run.pair);
    rec.current().draws++;
  }
  pass.End();
}

}  // namespace ge::brush::app
