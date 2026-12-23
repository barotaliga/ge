// The see-through pipeline of the passes that age their events on the GPU.
//
// ge:summary Makes the see-through pipeline: over the picture, reactive in the motion target's blue
// ge:keywords render over pipeline premultiplied blend reactive max add_over_pipeline
// ge:skill render
// ge:test tests/render_event_ring_test.cpp
#include "render/event_ring.hpp"

#include <cmath>

namespace ge::render {

uint32_t add_over_pipeline(gpu::Device& device, gpu::PipelineSet& pipelines,
                           const OverPipeline& p) {
  wgpu::BlendState over{}, most{};
  over.color = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                wgpu::BlendFactor::OneMinusSrcAlpha};
  over.alpha = {wgpu::BlendOperation::Add, wgpu::BlendFactor::Zero, wgpu::BlendFactor::One};
  most.color = {wgpu::BlendOperation::Max, wgpu::BlendFactor::One, wgpu::BlendFactor::One};
  most.alpha = most.color;
  wgpu::ColorTargetState colours[2]{};
  colours[0].format = kHdrFormat;
  colours[0].blend = &over;
  colours[1].format = kMotionFormat;
  colours[1].blend = &most;
  colours[1].writeMask = wgpu::ColorWriteMask::Blue;
  wgpu::FragmentState fragment{};
  fragment.module = p.module;
  fragment.entryPoint = p.fragment;
  fragment.targetCount = 2;
  fragment.targets = colours;
  wgpu::DepthStencilState depth{};
  depth.format = kDepthFormat;
  depth.depthWriteEnabled = false;
  depth.depthCompare = wgpu::CompareFunction::Greater;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = p.label;
  desc.layout = p.layout;
  desc.vertex.module = p.module;
  desc.vertex.entryPoint = p.vertex;
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.primitive.cullMode = p.cull;
  desc.depthStencil = &depth;
  desc.fragment = &fragment;
  return pipelines.add_render(device, desc);
}

float pixel_at_metre(const FrameView& view, uint32_t height) {
  return static_cast<float>(2 * std::tan(view.fov_y / 2) / std::max(height, 1u));
}

}  // namespace ge::render
