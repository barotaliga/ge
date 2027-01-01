// A film's page put together on the GPU (movie_page.hpp).
//
// ge:summary Defines draw_page and PageSheet: the page's fill, the figures over it, the words
// ge:keywords movie page page-sheet composite pipeline premultiplied
// ge:skill render movie shooter
// ge:test tests/shooters_edge_movie_set_test.cpp
#include "shooters_edge/client/movie/movie_page.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "movie/words.hpp"
#include "shooters_edge/client/movie/movie_page.wgsl.hpp"

namespace shooters_edge::client {

namespace gg = ge::gpu;
namespace gm = ge::movie;
namespace gr = ge::render;
namespace ui = ge::ui;

namespace {

struct OverUniform {
  float width, height, empty, spare;
};

}  // namespace

void draw_page(const gm::Page& page, const ui::Image* picture, double shape, ui::DrawList& list) {
  const gm::Tint& t = page.over->tint;
  list.rect({0, 0, static_cast<float>(list.width()), static_cast<float>(list.height())},
            {t.r, t.g, t.b, 1});
  if (picture == nullptr) return;
  const gm::Frame f = gm::frame_of(shape, list.width(), list.height());
  ui::Box box;
  box.rect = {f.x, f.y, f.w, f.h};
  box.image = picture;
  box.uv = ui::fit_uv(*picture, f.w, f.h, ui::Fit::cover);
  list.box(box);
}

const gg::Target& PageSheet::drawn(gg::Device& device, uint32_t width, uint32_t height,
                                   wgpu::TextureFormat format) {
  width_ = width, height_ = height;
  const uint32_t times = std::max(width, height) * 2 <= kPageDrawnMost ? 2 : 1;
  if (drawn_.width != width * times || drawn_.height != height * times || drawn_.format != format)
    drawn_ = gg::create_target(device, "film.page", width * times, height * times, format);
  return drawn_;
}

bool PageSheet::build(gg::Device& device, wgpu::TextureFormat format) {
  if (format_ == format) return built_;
  using gr::Slot;
  format_ = format;
  pipelines_ = {};
  ui_ = {};
  const bool in_load = device.loading;
  if (!in_load) gg::begin_load(device);
  layout_ = gr::make_layout(device, "film.page", {Slot::uniform, Slot::texture, Slot::depth},
                            wgpu::ShaderStage::Fragment);
  wgpu::BufferDescriptor ub{};
  ub.label = "film.page";
  ub.size = sizeof(OverUniform);
  ub.usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
  uniform_ = device.device.CreateBuffer(&ub);
  const wgpu::ShaderModule module = gg::create_shader(device, ge::wgsl::movie_page, "film.page");
  wgpu::BlendState blend{};  // what is drawn already holds its own share
  blend.color.srcFactor = blend.alpha.srcFactor = wgpu::BlendFactor::One;
  blend.color.dstFactor = blend.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
  wgpu::ColorTargetState target{};
  target.format = format;
  target.blend = &blend;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "film.page";
  desc.layout = gr::make_pipeline_layout(device, "film.page", {layout_});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  p_over_ = pipelines_.add_render(device, desc);
  gr::create_ui_pass(device, pipelines_, ui_, format);
  built_ = pipelines_.finish(device);
  rec_.init(device, "film.page", 2);
  if (!in_load) gg::end_load(device);
  return built_;
}

bool PageSheet::lay(gg::Device& device, const WorldDepth& depth, const ui::DrawList& under,
                    const ui::DrawList& overlay, const wgpu::TextureView& to, std::string& error) {
  if (!build(device, drawn_.format)) {
    error = "the page could not be drawn on this graphics card";
    return false;
  }
  ui_.hdr_white = static_cast<float>(world_hdr_white());
  // The page, then what stands on it.
  gr::prepare_ui(device, ui_, under, width_, height_);
  const OverUniform u{static_cast<float>(width_), static_cast<float>(height_), depth.empty, 0};
  device.queue.WriteBuffer(uniform_, 0, &u, sizeof u);
  rec_.begin_frame(device);
  wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
  gr::encode_ui(ui_, pipelines_, rec_, e, to);
  wgpu::RenderPassColorAttachment colour{};
  colour.view = to;
  colour.loadOp = wgpu::LoadOp::Load;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.depthSlice = wgpu::kDepthSliceUndefined;
  wgpu::RenderPassDescriptor desc{};
  desc.label = "film.page";
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = e.BeginRenderPass(&desc);
  pass.SetPipeline(pipelines_.render(p_over_));
  pass.SetBindGroup(0, gr::make_group(device, "film.page", layout_,
                                      {uniform_, drawn_.texture.CreateView(), depth.view}));
  pass.Draw(3);
  pass.End();
  rec_.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  device.queue.Submit(1, &c);
  rec_.after_submit(device);
  if (overlay.size() == 0) return true;
  // The words are another list for the same pass, so another submit.
  words(device, overlay, width_, height_, to);
  return true;
}

bool PageSheet::fill(gg::Device& device, const ui::DrawList& overlay, uint32_t width,
                     uint32_t height, wgpu::TextureFormat format, const wgpu::TextureView& to,
                     std::string& error) {
  if (!build(device, format)) {
    error = "the page could not be drawn on this graphics card";
    return false;
  }
  ui_.hdr_white = static_cast<float>(world_hdr_white());
  words(device, overlay, width, height, to);
  return true;
}

void PageSheet::words(gg::Device& device, const ui::DrawList& list, uint32_t width, uint32_t height,
                      const wgpu::TextureView& to) {
  gr::prepare_ui(device, ui_, list, width, height);
  rec_.begin_frame(device);
  wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
  gr::encode_ui(ui_, pipelines_, rec_, e, to);
  rec_.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  device.queue.Submit(1, &c);
  rec_.after_submit(device);
}

}  // namespace shooters_edge::client
