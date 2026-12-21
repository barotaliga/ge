// Frame generation in the window (engine/render/frame_gen.hpp). On any adapter: the show pass
// writes an RGBA8 frame into a BGRA8 surface texture pixel for pixel, and the pack writes the
// depth's bytes. Off Metal, setting it up says why. On a Mac: the first drawn frame has no made
// frame before it; the second has one, of the same colour when nothing moves.
//
// ge:summary Tests for frame generation in the window: the show pass, the refusal, a made frame
// ge:keywords test render frame-generation frame_gen metalfx interpolator show
// ge:skill render testing
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/frame_gen.hpp"

namespace {

namespace r = ge::render;

// The texture's first `w` x `h` pixels of `bpp` bytes, row after row, copied out and mapped.
std::vector<uint8_t> read_bytes(ge::gpu::Device& d, const wgpu::Texture& t, uint32_t w, uint32_t h,
                                uint32_t bpp) {
  const uint32_t row = ((w * bpp) + 255) / 256 * 256;
  wgpu::BufferDescriptor bd{};
  bd.size = uint64_t{row} * h;
  bd.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
  wgpu::Buffer buffer = d.device.CreateBuffer(&bd);
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  wgpu::TexelCopyTextureInfo src{};
  src.texture = t;
  wgpu::TexelCopyBufferInfo dst{};
  dst.buffer = buffer;
  dst.layout.bytesPerRow = row;
  dst.layout.rowsPerImage = h;
  const wgpu::Extent3D size{w, h, 1};
  enc.CopyTextureToBuffer(&src, &dst, &size);
  const wgpu::CommandBuffer cmd = enc.Finish();
  d.queue.Submit(1, &cmd);
  bool mapped = false;
  ge::gpu::wait(d, buffer.MapAsync(wgpu::MapMode::Read, 0, bd.size, wgpu::CallbackMode::WaitAnyOnly,
                                   [&](wgpu::MapAsyncStatus s, wgpu::StringView) {
                                     mapped = s == wgpu::MapAsyncStatus::Success;
                                   }));
  if (!mapped) return {};
  const auto* p = static_cast<const uint8_t*>(buffer.GetConstMappedRange(0, bd.size));
  const size_t packed = size_t{w} * bpp;
  std::vector<uint8_t> out(packed * h);
  for (uint32_t y = 0; y < h; ++y)
    std::memcpy(out.data() + (size_t{y} * packed), p + (size_t{y} * row), packed);
  return out;
}

wgpu::Texture texture(ge::gpu::Device& d, uint32_t w, uint32_t h, wgpu::TextureFormat format,
                      wgpu::TextureUsage usage) {
  wgpu::TextureDescriptor desc{};
  desc.size = {w, h, 1};
  desc.format = format;
  desc.usage = usage;
  return d.device.CreateTexture(&desc);
}

void clear_view(ge::gpu::Device& d, const wgpu::TextureView& view, const double rgba[4]) {
  wgpu::RenderPassColorAttachment c{};
  c.view = view;
  c.clearValue = {rgba[0], rgba[1], rgba[2], rgba[3]};
  c.loadOp = wgpu::LoadOp::Clear;
  c.storeOp = wgpu::StoreOp::Store;
  c.depthSlice = wgpu::kDepthSliceUndefined;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &c;
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  enc.BeginRenderPass(&desc).End();
  const wgpu::CommandBuffer cmd = enc.Finish();
  d.queue.Submit(1, &cmd);
}

void pack(ge::gpu::Device& d, r::FrameGen& fg, const ge::gpu::PipelineSet& pipelines) {
  r::FrameRecorder rec;
  rec.init(d, "framegen.test", 2);
  rec.begin_frame(d);
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  r::encode_frame_gen_inputs(fg, pipelines, rec, enc);
  rec.end_frame(enc);
  const wgpu::CommandBuffer cmd = enc.Finish();
  d.queue.Submit(1, &cmd);
  rec.after_submit(d);
}

void show(ge::gpu::Device& d, r::FrameGen& fg, const ge::gpu::PipelineSet& pipelines,
          const wgpu::TextureView& source, const wgpu::TextureView& target) {
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  r::encode_frame_gen_show(d, fg, pipelines, enc, source, target);
  const wgpu::CommandBuffer cmd = enc.Finish();
  d.queue.Submit(1, &cmd);
}

}  // namespace

TEST(the_show_pass_writes_the_frame_into_the_surface_texture_and_the_pack_the_depth) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::PipelineSet pipelines;
  r::FrameGen fg;
  r::create_frame_gen_passes(*d, pipelines, wgpu::TextureFormat::BGRA8Unorm, fg);
  CHECK(pipelines.finish(*d));
  const auto use = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding |
                   wgpu::TextureUsage::CopySrc;
  const wgpu::Texture frame = texture(*d, 8, 4, wgpu::TextureFormat::RGBA8Unorm, use);
  const wgpu::Texture surface = texture(*d, 8, 4, wgpu::TextureFormat::BGRA8Unorm, use);
  const double colour[4] = {1.0, 0.5, 0.0, 1.0};
  clear_view(*d, frame.CreateView(), colour);
  show(*d, fg, pipelines, frame.CreateView(), surface.CreateView());
  const std::vector<uint8_t> px = read_bytes(*d, surface, 8, 4, 4);
  CHECK(px.size() == size_t{8} * 4 * 4);
  for (size_t i = 0; i + 3 < px.size(); i += 4) {  // B, G, R, A
    CHECK(px[i] == 0 && px[i + 1] >= 127 && px[i + 1] <= 128 && px[i + 2] == 255 &&
          px[i + 3] == 255);
  }

  // The pack: the depth's float as its four bytes, low byte in red.
  const r::FrameTargets targets = r::create_targets(*d, "framegen.test", 8, 4);
  {
    wgpu::RenderPassDepthStencilAttachment ds{};
    ds.view = targets.depth_view;
    ds.depthLoadOp = wgpu::LoadOp::Clear;
    ds.depthStoreOp = wgpu::StoreOp::Store;
    ds.depthClearValue = 0.25f;
    wgpu::RenderPassDescriptor desc{};
    desc.depthStencilAttachment = &ds;
    wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
    enc.BeginRenderPass(&desc).End();
    const wgpu::CommandBuffer cmd = enc.Finish();
    d->queue.Submit(1, &cmd);
  }
  const auto pack_use = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
  fg.depth_t = texture(*d, 8, 4, wgpu::TextureFormat::RGBA8Unorm, pack_use);
  fg.motion_t = texture(*d, 8, 4, wgpu::TextureFormat::RG16Float, pack_use);
  fg.depth_view = fg.depth_t.CreateView();
  fg.motion_view = fg.motion_t.CreateView();
  r::bind_frame_gen_targets(*d, fg, targets);
  pack(*d, fg, pipelines);
  const std::vector<uint8_t> depth = read_bytes(*d, fg.depth_t, 8, 4, 4);
  CHECK(depth.size() == size_t{8} * 4 * 4);
  uint32_t bits = 0;
  const float quarter = 0.25f;
  std::memcpy(&bits, &quarter, 4);
  for (size_t i = 0; i + 3 < depth.size(); i += 4) {
    const uint32_t got = depth[i] | (depth[i + 1] << 8) | (depth[i + 2] << 16) |
                         (static_cast<uint32_t>(depth[i + 3]) << 24);
    CHECK(got == bits);
  }
  CHECK(d->errors.load() == 0);
}

TEST(off_metal_frame_generation_says_why) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend == "metal") return;
  ge::gpu::PipelineSet pipelines;
  r::FrameGen fg;
  std::string why;
  CHECK(!r::create_frame_gen(*d, pipelines, wgpu::TextureFormat::BGRA8Unorm, fg, &why));
  CHECK(!why.empty());
}

TEST(on_a_mac_a_frame_is_made_between_two_drawn_ones_and_shown) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  ge::gpu::PipelineSet pipelines;
  r::FrameGen fg;
  std::string why;
  if (!r::create_frame_gen(*d, pipelines, wgpu::TextureFormat::BGRA8Unorm, fg, &why)) return;
  CHECK(pipelines.finish(*d));
  const r::FrameTargets targets = r::create_targets(*d, "framegen.test", 64, 64);
  CHECK(r::create_frame_gen_targets(*d, fg, targets, &why));
  const wgpu::Texture surface =
      texture(*d, 64, 64, wgpu::TextureFormat::BGRA8Unorm,
              wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc);
  const double orange[4] = {1.0, 0.5, 0.0, 1.0};
  const r::FrameGenView view;
  for (int n = 0; n < 2; ++n) {  // nothing moves: depth and motion cleared by create_targets
    clear_view(*d, r::frame_gen_target(fg), orange);
    pack(*d, fg, pipelines);
    const bool made = r::run_frame_gen(*d, fg, view, &why);
    CHECK(made == (n == 1));  // the first frame has none before it
    if (made) show(*d, fg, pipelines, r::frame_gen_made(fg), surface.CreateView());
    show(*d, fg, pipelines, r::frame_gen_drawn(fg), surface.CreateView());
    if (made) {
      const std::vector<uint8_t> px = read_bytes(*d, fg.output_t, 64, 64, 4);
      CHECK(px.size() == size_t{64} * 64 * 4);
      if (px.size() >= 4) {
        const size_t mid = (size_t{32} * 64 + 32) * 4;
        CHECK(px[mid] >= 250 && px[mid + 1] >= 120 && px[mid + 1] <= 135 && px[mid + 2] <= 5);
      }
    }
    r::advance_frame_gen(fg);
  }
  CHECK(d->errors.load() == 0);
}
