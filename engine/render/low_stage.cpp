// The low stage's fit, its CPU twin, its picture and the pass that enlarges it.
//
// ge:summary A low stage: the fit in the window, the pixel under a pixel, the enlarging pass
// ge:keywords render low stage fit integer-scale nearest enlarge border pass
// ge:skill render
// ge:test tests/render_low_stage_test.cpp
#include "render/low_stage.hpp"

#include <algorithm>
#include <cmath>

#include "render/low_stage.wgsl.hpp"

namespace ge::render {

namespace {

struct GpuLook {
  uint32_t rect[4];
  uint32_t stage[4];
  float border[4];
};
static_assert(sizeof(GpuLook) == 48, "match low_stage.wgsl's Look");

}  // namespace

StageRect fit_stage(const StageShape& shape, uint32_t window_w, uint32_t window_h) {
  const uint32_t w = std::max(shape.width, 1u), h = std::max(shape.height, 1u);
  const double pixel = shape.pixel > 0 ? shape.pixel : 1;
  StageRect r;
  auto place = [&](uint32_t rw, uint32_t rh) {
    r.w = std::min(rw, window_w);
    r.h = std::min(rh, window_h);
    r.x = (window_w - r.w) / 2;
    r.y = (window_h - r.h) / 2;
    return r;
  };
  if (shape.whole) {
    for (uint32_t across = window_w / w; across > 0; --across) {
      const auto down = static_cast<uint32_t>(std::max(std::floor(across * pixel + 0.5), 1.0));
      if (down <= window_h / h) return place(across * w, down * h);
    }
  }
  const double scale = std::min(static_cast<double>(window_w) / w, window_h / (h * pixel));
  return place(static_cast<uint32_t>(std::floor(w * scale + 0.5)),
               static_cast<uint32_t>(std::floor(h * pixel * scale + 0.5)));
}

bool stage_pixel(const StageShape& shape, const StageRect& rect, uint32_t x, uint32_t y,
                 uint32_t* sx, uint32_t* sy) {
  if (x < rect.x || y < rect.y || x - rect.x >= rect.w || y - rect.y >= rect.h) return false;
  *sx = (2 * (x - rect.x) + 1) * shape.width / (2 * rect.w);
  *sy = (2 * (y - rect.y) + 1) * shape.height / (2 * rect.h);
  if (shape.doubled) *sx &= ~1u;
  return true;
}

void create_low_stage(gpu::Device& device, gpu::PipelineSet& pipelines, LowStage& stage,
                      const StageShape& shape, wgpu::TextureFormat format,
                      wgpu::TextureFormat output) {
  stage.shape = shape;
  stage.picture =
      make_texture(device, "low-stage.picture", shape.width, shape.height, 1, format,
                   wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding |
                       wgpu::TextureUsage::CopySrc);
  stage.view = stage.picture.CreateView();
  stage.look = make_buffer(device, "low-stage.look", sizeof(GpuLook), wgpu::BufferUsage::Uniform);
  stage.layout = make_layout(device, "low-stage", {Slot::uniform, Slot::texture},
                             wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment);
  stage.group = make_group(device, "low-stage", stage.layout, {stage.look, stage.view});
  const wgpu::ShaderModule module = gpu::create_shader(device, wgsl::low_stage, "low_stage");
  wgpu::ColorTargetState colour{};
  colour.format = output;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &colour;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "low-stage";
  desc.layout = make_pipeline_layout(device, "low-stage", {stage.layout});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  stage.p_show = pipelines.add_render(device, desc);
}

void set_low_stage_window(gpu::Device& device, LowStage& stage, uint32_t width, uint32_t height) {
  stage.rect = fit_stage(stage.shape, width, height);
  GpuLook g{};
  g.rect[0] = stage.rect.x;
  g.rect[1] = stage.rect.y;
  g.rect[2] = stage.rect.w;
  g.rect[3] = stage.rect.h;
  g.stage[0] = stage.shape.width;
  g.stage[1] = stage.shape.height;
  g.stage[2] = stage.shape.doubled ? 1 : 0;
  std::copy(std::begin(stage.border), std::end(stage.border), g.border);
  device.queue.WriteBuffer(stage.look, 0, &g, sizeof g);
}

void encode_low_stage(const LowStage& stage, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder, const wgpu::TextureView& out) {
  wgpu::RenderPassColorAttachment colour{};
  colour.view = out;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = rec.render(encoder, desc, "low-stage");
  pass.SetPipeline(pipelines.render(stage.p_show));
  pass.SetBindGroup(0, stage.group);
  pass.Draw(3, 1, 0, 0);
  ++rec.current().draws;
  pass.End();
}

}  // namespace ge::render
