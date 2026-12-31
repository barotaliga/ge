// The stream's pictures and the LIVE light (stream_picture.hpp).
//
// ge:summary The scale pass and its read-back for a live stream, the light drawn after it
// ge:keywords stream live picture readback scale-pass live-light on-air
// ge:skill render replay
// ge:test tests/shooters_edge_window_stream_test.cpp
#include "shooters_edge/client/window/stream_picture.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "shooters_edge/client/window/stream_picture.wgsl.hpp"
#include "ui/font.hpp"

namespace shooters_edge::client {

namespace gg = ge::gpu;
namespace gr = ge::render;
namespace ui = ge::ui;

namespace {

constexpr int kMostTaps = 4;  // an eighth of the size a side: smaller than any stream

struct ScaleUniform {
  float fit[4];
  float how[4];
};

// The pipelines are made at the player's press on the STREAMING page, so that a window that never
// streams never makes them: a load of its own, behind the menu, and no hitch in play.
struct InMenu {
  gg::Device& device;
  bool was;
  explicit InMenu(gg::Device& d) : device(d), was(std::exchange(d.loading, true)) {}
  ~InMenu() { device.loading = was; }
  InMenu(const InMenu&) = delete;
  InMenu& operator=(const InMenu&) = delete;
};

}  // namespace

StreamFit stream_fit(uint32_t from_w, uint32_t from_h, uint32_t to_w, uint32_t to_h) {
  if (from_w == 0 || from_h == 0) return {};
  const float scale = std::min(static_cast<float>(to_w) / static_cast<float>(from_w),
                               static_cast<float>(to_h) / static_cast<float>(from_h));
  StreamFit f;
  f.width = std::round(static_cast<float>(from_w) * scale);
  f.height = std::round(static_cast<float>(from_h) * scale);
  f.x = std::floor((static_cast<float>(to_w) - f.width) / 2);
  f.y = std::floor((static_cast<float>(to_h) - f.height) / 2);
  f.taps = std::clamp(static_cast<int>(std::ceil(0.5f / scale - 0.01f)), 1, kMostTaps);
  return f;
}

void draw_stream_light(ui::DrawList& list, const StreamLight& light, int width, int height,
                       double t) {
  using Hue = StreamLight::Hue;
  if (light.hue == Hue::none || light.words.empty()) return;
  const ui::Font& font = ui::ui_font(ui::Weight::semibold);
  const float size = std::clamp(static_cast<float>(height) / 45.0f, 12.0f, 34.0f);
  const float pad = std::round(size * 0.5f), dot = std::round(size * 0.55f);
  const float wide = font.advance(light.words, size, size * 0.06f);
  const float w = pad * 2 + dot + pad * 0.7f + wide, h = std::round(size * 1.5f);
  const float x = std::round((static_cast<float>(width) - w) / 2), y = std::round(size * 0.4f);
  list.rect({x, y, w, h}, {0, 0, 0, 0.55f}, h / 2);
  const ui::Color ink = light.hue == Hue::live      ? ui::Color{1.0f, 0.18f, 0.16f, 1}
                        : light.hue == Hue::waiting ? ui::Color{1.0f, 0.72f, 0.2f, 1}
                                                    : ui::Color{0.75f, 0.75f, 0.75f, 1};
  ui::Color lamp = ink;  // breathing while it waits, steady once live
  if (light.hue == Hue::waiting)
    lamp.a = 0.6f + 0.4f * static_cast<float>(std::sin(t * 6.2831853 * 0.8));
  list.rect({x + pad, y + (h - dot) / 2, dot, dot}, lamp, dot / 2);
  const ui::VMetrics m = font.metrics(size);
  list.text(font, size, x + pad * 1.7f + dot, std::round(y + (h + m.ascent - m.descent) / 2),
            light.words, {1, 1, 1, 0.95f}, ui::Align::left, size * 0.06f);
}

StreamPicture::~StreamPicture() {
  if (device_ != nullptr) ring_.drain(*device_, back_, [](gg::Image&, uint64_t) {});
}

bool StreamPicture::build(gg::Device& device) {
  if (built_ || broken_) return built_;
  using gr::Slot;
  layout_ = gr::make_layout(device, "stream.scale", {Slot::uniform, Slot::texture, Slot::sampler},
                            wgpu::ShaderStage::Fragment);
  wgpu::BufferDescriptor ub{};
  ub.label = "stream.scale";
  ub.size = sizeof(ScaleUniform);
  ub.usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
  uniform_ = device.device.CreateBuffer(&ub);
  wgpu::SamplerDescriptor sd{};
  sd.label = "stream.scale";
  sd.magFilter = sd.minFilter = wgpu::FilterMode::Linear;
  sampler_ = device.device.CreateSampler(&sd);
  const wgpu::ShaderModule module =
      gg::create_shader(device, ge::wgsl::stream_picture, "stream.scale");
  wgpu::ColorTargetState target{};
  target.format = wgpu::TextureFormat::RGBA8Unorm;
  wgpu::FragmentState fragment{};
  fragment.module = module;
  fragment.entryPoint = "fs_main";
  fragment.targetCount = 1;
  fragment.targets = &target;
  wgpu::RenderPipelineDescriptor desc{};
  desc.label = "stream.scale";
  desc.layout = gr::make_pipeline_layout(device, "stream.scale", {layout_});
  desc.vertex.module = module;
  desc.vertex.entryPoint = "vs_main";
  desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
  desc.fragment = &fragment;
  const InMenu menu(device);
  p_scale_ = pipelines_.add_render(device, desc);
  built_ = pipelines_.finish(device);
  broken_ = !built_;
  return built_;
}

bool StreamPicture::build_light(gg::Device& device, wgpu::TextureFormat format) {
  if (light_format_ == format) return light_built_;
  light_format_ = format;
  light_pipelines_ = {};
  ui_ = {};
  const InMenu menu(device);
  gr::create_ui_pass(device, light_pipelines_, ui_, format);
  light_built_ = light_pipelines_.finish(device);
  rec_.init(device, "stream.light", 1);
  return light_built_;
}

void StreamPicture::take(gg::Device& device, WindowStream& stream, const gg::Target& shown,
                         uint64_t now_ns) {
  if (device_ != nullptr)
    ring_.poll(device, back_, [&](gg::Image& img, uint64_t stamp) { stream.picture(img, stamp); });
  if (!stream.wants_picture(now_ns) || !shown.texture || shown.width == 0 || shown.height == 0 ||
      !build(device))
    return;
  device_ = &device;
  if (ring_.in_flight() >= ring_.slots()) return;
  const auto w = static_cast<uint32_t>(stream.width()), h = static_cast<uint32_t>(stream.height());
  if (kept_w_ != shown.width || kept_h_ != shown.height || kept_format_ != shown.format) {
    kept_ = gr::make_texture(device, "stream.shown", shown.width, shown.height, 1, shown.format,
                             wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
    kept_w_ = shown.width;
    kept_h_ = shown.height;
    kept_format_ = shown.format;
  }
  if (sized_.width != w || sized_.height != h)
    sized_ = gg::create_target(device, "stream.picture", w, h);
  const StreamFit fit = stream_fit(shown.width, shown.height, w, h);
  const ScaleUniform u{
      {fit.x, fit.y, fit.width, fit.height},
      {static_cast<float>(fit.taps),
       shown.format == wgpu::TextureFormat::RGBA16Float ? shown.hdr_white : 0.0f, 0, 0}};
  device.queue.WriteBuffer(uniform_, 0, &u, sizeof u);
  wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
  wgpu::TexelCopyTextureInfo from{}, to{};
  from.texture = shown.texture;
  to.texture = kept_;
  const wgpu::Extent3D size{shown.width, shown.height, 1};
  e.CopyTextureToTexture(&from, &to, &size);
  wgpu::RenderPassColorAttachment colour{};
  colour.view = sized_.view;
  colour.loadOp = wgpu::LoadOp::Clear;
  colour.storeOp = wgpu::StoreOp::Store;
  colour.depthSlice = wgpu::kDepthSliceUndefined;
  wgpu::RenderPassDescriptor desc{};
  desc.label = "stream.scale";
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &colour;
  wgpu::RenderPassEncoder pass = e.BeginRenderPass(&desc);
  pass.SetPipeline(pipelines_.render(p_scale_));
  pass.SetBindGroup(
      0, gr::make_group(device, "stream.scale", layout_, {uniform_, kept_.CreateView(), sampler_}));
  pass.Draw(3);
  pass.End();
  const wgpu::CommandBuffer c = e.Finish();
  device.queue.Submit(1, &c);
  ring_.capture(device, sized_, stream.stamp(now_ns));
}

void StreamPicture::light(gg::Device& device, const WindowStream& stream, const gg::Target& shown,
                          uint64_t now_ns) {
  const StreamLight l = stream.light(now_ns);
  if (l.hue == StreamLight::Hue::none || !shown.texture || !build_light(device, shown.format))
    return;
  ui_.hdr_white = shown.format == wgpu::TextureFormat::RGBA16Float ? shown.hdr_white : 0.0f;
  list_.begin(static_cast<int>(shown.width), static_cast<int>(shown.height));
  draw_stream_light(list_, l, static_cast<int>(shown.width), static_cast<int>(shown.height),
                    static_cast<double>(now_ns % 1'000'000'000'000) * 1e-9);
  gr::prepare_ui(device, ui_, list_, shown.width, shown.height);
  rec_.begin_frame(device);
  wgpu::CommandEncoder e = device.device.CreateCommandEncoder();
  gr::encode_ui(ui_, light_pipelines_, rec_, e, shown.texture.CreateView());
  rec_.end_frame(e);
  const wgpu::CommandBuffer c = e.Finish();
  device.queue.Submit(1, &c);
  rec_.after_submit(device);
}

}  // namespace shooters_edge::client
