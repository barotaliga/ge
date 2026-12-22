// The classic picture shown in a surface (material_show.hpp).
//
// ge:summary The show pass: its pipeline, the picture bound, the display's gain and gamma, one draw
// ge:keywords material show material-show create_material_show encode_material_show display-bits
// ge:skill brush render
#include "brush/app/material_show.hpp"

#include <algorithm>

#include "brush/app/material_show.wgsl.hpp"

namespace ge::brush::app {

namespace r = ge::render;

namespace {
struct ShowBlock {
  float gain = 1, power = 1, pad[2] = {};
};
}  // namespace

void create_material_show(gpu::Device& device, gpu::PipelineSet& pipelines, MaterialShow& show,
                          wgpu::TextureFormat format) {
  show.layout = r::make_layout(device, "material.show",
                               {r::Slot::uniform, r::Slot::texture, r::Slot::sampler},
                               wgpu::ShaderStage::Fragment);
  show.block =
      r::make_buffer(device, "material.show.block", sizeof(ShowBlock), wgpu::BufferUsage::Uniform);
  const ShowBlock plain;
  device.queue.WriteBuffer(show.block, 0, &plain, sizeof plain);
  wgpu::SamplerDescriptor s{};
  s.label = "material.show";
  s.magFilter = wgpu::FilterMode::Linear;
  s.minFilter = wgpu::FilterMode::Linear;
  s.addressModeU = s.addressModeV = wgpu::AddressMode::ClampToEdge;
  show.sampler = device.device.CreateSampler(&s);
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::material_show, "material.show");
  wgpu::ColorTargetState target{};
  target.format = format;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "material.show";
  desc.layout = r::make_pipeline_layout(device, "material.show", {show.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  show.pipeline = pipelines.add_render(device, desc);
}

void bind_material_show(gpu::Device& device, MaterialShow& show, const wgpu::TextureView& picture) {
  show.group =
      r::make_group(device, "material.show", show.layout, {show.block, picture, show.sampler});
}

void set_material_show(gpu::Device& device, MaterialShow& show, int display_bits, double gamma) {
  ShowBlock block;
  block.gain = float(1u << unsigned(std::clamp(display_bits, 0, 8)));
  block.power = gamma > 0 ? float(1.0 / gamma) : 1.0f;
  device.queue.WriteBuffer(show.block, 0, &block, sizeof block);
}

void encode_material_show(const MaterialShow& show, const gpu::PipelineSet& pipelines,
                          render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                          const wgpu::TextureView& target, const ShowBox& box) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = target;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.clearValue = {0, 0, 0, 1};
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "material.show");
  if (box.w > 0 && box.h > 0)  // the one triangle covers the viewport and no more
    pass.SetViewport(float(box.x), float(box.y), float(box.w), float(box.h), 0, 1);
  pass.SetPipeline(pipelines.render(show.pipeline));
  pass.SetBindGroup(0, show.group);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

}  // namespace ge::brush::app
