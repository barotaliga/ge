// The models in a pool's mirror (water_figures.hpp).
//
// ge:summary Defines prepare_water_figures and lay_water_figures: the models in a pool's mirror
// ge:keywords water-figures planar-mirror turn_to_water lay_water_figures
// ge:skill brush render water
// ge:test tests/brush_water_figures_test.cpp
#include "brush/app/water_figures.hpp"

#include "brush/app/water_figures.wgsl.hpp"
#include "gpu/pipeline.hpp"

namespace ge::brush::app {
namespace r = ge::render;

void create_water_figures(gpu::Device& device, gpu::PipelineSet& pipelines, WaterFigures& f,
                          const wgpu::BindGroupLayout& frame, const r::Sky& sky) {
  for (WaterFigures::Pool& p : f.at) {
    p.mirror.uniforms = r::make_buffer(device, "water.figures", sizeof(r::FrameUniforms),
                                       wgpu::BufferUsage::Uniform);
    p.frame = r::frame_group(device, frame, p.mirror.uniforms, sky);
  }
  f.layout = r::make_layout(device, "water.figures", {r::Slot::texture, r::Slot::depth},
                            wgpu::ShaderStage::Fragment);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::water_figures, "water.figures");
  wgpu::ColorTargetState colour{};
  colour.format = r::kHdrFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::DepthStencilState depth{};
  depth.format = r::kDepthFormat;
  depth.depthWriteEnabled = true;
  depth.depthCompare = wgpu::CompareFunction::Greater;  // reversed-z: nearer is greater
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "water.figures";
  desc.layout = r::make_pipeline_layout(device, "water.figures", {frame, f.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  f.pipeline = pipelines.add_render(device, desc);
  // The flames' picture added, the mirror's alpha (what it holds) kept.
  wgpu::BlendState add{};
  add.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  add.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  colour.blend = &add;
  fragment.entryPoint = "fs_fires";
  desc.label = "water.fires";
  desc.depthStencil = nullptr;
  f.fires = pipelines.add_render(device, desc);
}

void turn_to_water(r::FrameUniforms& block, const r::FrameView& view, double level,
                   r::GlassMirror& m) {
  m.normal[0] = m.normal[2] = 0;
  m.normal[1] = 1;
  m.from = level;
  r::turn_to_mirror(block, view, m);
}

int prepare_water_figures(gpu::Device& device, WaterFigures& f, std::span<const BspViews> views,
                          const r::FrameView& view, const r::FrameUniforms& main, bool wanted) {
  int on = 0;
  for (size_t k = 0; k < f.at.size(); ++k) {
    r::GlassMirror& m = f.at[k].mirror;
    m.on = wanted && k < views.size() && views[k].mirror.on && !views[k].below;
    if (!m.on) continue;
    ++on;
    const BspView& into = views[k].mirror;
    if (f.width != into.width || f.height != into.height) {
      f.width = into.width;
      f.height = into.height;
      f.picture = r::create_targets(device, "water.figures", f.width, f.height);
      f.group = r::make_group(device, "water.figures", f.layout,
                              {f.picture.hdr_view, f.picture.depth_view});
    }
    m.width = f.width;
    m.height = f.height;
    m.view = main;
    m.view.size[0] = static_cast<float>(m.width);
    m.view.size[1] = static_cast<float>(m.height);
    m.view.size[2] = 1.0f / m.view.size[0];
    m.view.size[3] = 1.0f / m.view.size[1];
    turn_to_water(m.view, view, views[k].level, m);
    device.queue.WriteBuffer(m.uniforms, 0, &m.view, sizeof m.view);
  }
  return on;
}

void lay_water_figures(const WaterFigures& f, size_t pool, const BspViews& views,
                       const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                       wgpu::CommandEncoder& encoder, std::string_view name, int part, int parts) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = views.mirror.colour_view;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = views.mirror.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Load;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, name, part, parts);
  pass.SetPipeline(pipelines.render(f.pipeline));
  pass.SetBindGroup(0, f.at[pool].frame);
  pass.SetBindGroup(1, f.group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

void lay_water_fires(const WaterFigures& f, size_t pool, const BspViews& views,
                     const gpu::PipelineSet& pipelines, r::FrameRecorder& rec,
                     wgpu::CommandEncoder& encoder, std::string_view name, int part, int parts) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = views.mirror.colour_view;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render_part(encoder, desc, name, part, parts);
  pass.SetPipeline(pipelines.render(f.fires));
  pass.SetBindGroup(0, f.at[pool].frame);
  pass.SetBindGroup(1, f.group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

r::FrameTargets fire_targets(const WaterFigures& f, const BspViews& views) {
  r::FrameTargets t = f.picture;
  t.depth_view = views.mirror.depth_view;
  t.motion_read = false;
  return t;
}

}  // namespace ge::brush::app
