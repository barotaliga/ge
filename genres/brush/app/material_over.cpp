// A material's own stages played over the modern frame (material_over.hpp).
//
// ge:summary The frame's white in one texel, the frame's rows for map units, the pass over its targets
// ge:keywords material over material-over frame-white frame_clip_rows open_over encode_over
// ge:skill brush render
#include "brush/app/material_over.hpp"

#include <algorithm>

#include "brush/app/material_white.wgsl.hpp"
#include "render/sky.hpp"

namespace ge::brush::app {

namespace r = ge::render;

void create_frame_white(gpu::Device& device, gpu::PipelineSet& pipelines, FrameWhite& white) {
  white.texture = r::make_texture(
      device, "material.white", 1, 1, 1, r::kHdrFormat,
      wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding);
  white.view = white.texture.CreateView();
  const wgpu::ShaderModule module =
      gpu::create_shader(device, wgsl::material_white, "material.white");
  wgpu::ColorTargetState target{};
  target.format = r::kHdrFormat;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "material.white";
  desc.layout = r::make_pipeline_layout(device, "material.white",
                                        {r::frame_layout(device, r::kFrameBlock)});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  white.pipeline = pipelines.add_render(device, desc);
}

void encode_frame_white(const FrameWhite& white, const gpu::PipelineSet& pipelines,
                        render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                        const render::FrameGroup& frame) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = white.view;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.clearValue = {1, 1, 1, 1};
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "material.white");
  pass.SetPipeline(pipelines.render(white.pipeline));
  pass.SetBindGroup(0, frame.block);
  pass.Draw(3);
  ++rec.current().draws;
  pass.End();
}

void frame_clip_rows(const float view_proj[16], float rows[4][4]) {
  // The map's x, y and z are the frame's x, z and y, a unit kUnitM of its metres.
  const auto unit = float(kUnitM);
  for (int row = 0; row < 4; ++row) {
    rows[row][0] = view_proj[0 + row] * unit;
    rows[row][1] = view_proj[8 + row] * unit;
    rows[row][2] = view_proj[4 + row] * unit;
    rows[row][3] = view_proj[12 + row];
  }
}

bool open_over(gpu::Device& device, gpu::PipelineSet& pipelines, const Map& map,
               const MaterialBook& book, const PictureSource& pictures, const MaterialLook& look,
               std::span<const uint32_t> only, OverDraw& over, std::string* why) {
  if (!build_material_scene(map, book, pictures, look, &over.scene, why, only)) return false;
  over.textures = uint32_t(std::count_if(only.begin(), only.end(), [](uint32_t stages) { return stages != 0; }));
  over.runs = uint32_t(over.scene.runs.size());
  create_frame_white(device, pipelines, over.white);
  MaterialOver made;
  made.colour = r::kHdrFormat;
  made.depth = r::kDepthFormat;
  made.white = over.white.view;
  create_material_draw(device, pipelines, over.draw, over.scene, 0, 0, {}, &made);
  return true;
}

void prepare_over(gpu::Device& device, OverDraw& over, const MaterialView& eye,
                  const render::FrameUniforms& frame, double white_share) {
  frame_clip_rows(frame.view_proj, over.rows);
  MaterialView view = eye;
  view.models = {};
  view.meshes = {};
  view.portals = {};
  view.clip = over.rows;
  view.white_share = float(white_share);
  prepare_material_draw(device, over.draw, view);
}

void encode_over(gpu::Device& device, OverDraw& over, const gpu::PipelineSet& pipelines,
                 render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                 const render::FrameTargets& targets, const render::FrameGroup& frame) {
  encode_frame_white(over.white, pipelines, rec, encoder, frame);
  wgpu::RenderPassColorAttachment colour{};
  colour.view = targets.hdr_view;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = targets.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Load;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "material.over");
  encode_material_calls(device, over.draw, pipelines, pass);
  rec.current().draws += uint32_t(over.draw.calls.size());
  pass.End();
}

}  // namespace ge::brush::app
