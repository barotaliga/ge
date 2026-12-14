// A vendor's upscaler in the frame (engine/render/vendor_upscale.hpp). On any adapter: the pack
// writes each render pixel's depth as an R32F colour and the motion's rg as RG16F, exactly, and
// the colour is copied whole. Where the upscaler cannot run (no vendor linked, a GPU it does not
// run on, or lavapipe's missing shared semaphores) setting it up says why. The frame through DLSS
// itself runs only on an NVIDIA GPU in a build that fetched the SDK.
//
// ge:summary Tests for a vendor's upscaler in the frame: the pack's values, the refusal
// ge:keywords test render dlss vendor-upscaler upscale pack-depth native-side-path
// ge:skill render testing
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/vendor_upscale.hpp"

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
  std::vector<uint8_t> out;
  for (uint32_t y = 0; y < h; ++y) {
    const size_t at = size_t{y} * row;
    out.insert(out.end(), p + at, p + at + (size_t{w} * bpp));
  }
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

// The frame's targets cleared: the colour to `rgba`, the depth to `depth`, the motion to `motion`.
void clear_targets(ge::gpu::Device& d, const r::FrameTargets& t, const double rgba[4], float depth,
                   const double motion[4]) {
  wgpu::RenderPassColorAttachment colour[2] = {};
  colour[0].view = t.hdr_view;
  colour[0].clearValue = {rgba[0], rgba[1], rgba[2], rgba[3]};
  colour[1].view = t.motion_view;
  colour[1].clearValue = {motion[0], motion[1], motion[2], motion[3]};
  for (auto& c : colour) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.storeOp = wgpu::StoreOp::Store;
    c.depthSlice = wgpu::kDepthSliceUndefined;
  }
  wgpu::RenderPassDepthStencilAttachment ds{};
  ds.view = t.depth_view;
  ds.depthLoadOp = wgpu::LoadOp::Clear;
  ds.depthStoreOp = wgpu::StoreOp::Store;
  ds.depthClearValue = depth;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colour;
  desc.depthStencilAttachment = &ds;
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  enc.BeginRenderPass(&desc).End();
  const wgpu::CommandBuffer cmd = enc.Finish();
  d.queue.Submit(1, &cmd);
}

// A half float's value (no NaN or infinity in these tests).
float half(const uint8_t* p) {
  const uint16_t h = static_cast<uint16_t>(p[0] | (p[1] << 8));
  const int exp = (h >> 10) & 31;
  const float mant = static_cast<float>(h & 1023);
  float v = exp == 0 ? mant / 1024.0f / 16384.0f
                     : (1.0f + (mant / 1024.0f)) * static_cast<float>(1 << exp) / 32768.0f;
  return (h & 0x8000) != 0 ? -v : v;
}

}  // namespace

TEST(the_pack_writes_the_depth_and_the_motion_exactly) {
  auto d = ge::test::test_device();
  if (!d) return;
  const r::FrameTargets targets = r::create_targets(*d, "upscale.test", 8, 4);
  const double grey[4] = {0.5, 0.5, 0.5, 1.0};
  const double motion[4] = {0.125, -0.5, 0.75, 0.0};
  clear_targets(*d, targets, grey, 0.3f, motion);
  ge::gpu::PipelineSet pipelines;
  r::VendorUpscale up;
  r::create_vendor_upscale_pack(*d, pipelines, up);
  CHECK(pipelines.finish(*d));
  const auto pack_use = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
  up.in_width = 8;
  up.in_height = 4;
  up.colour_t = texture(*d, 8, 4, wgpu::TextureFormat::RGBA16Float,
                        wgpu::TextureUsage::CopyDst | wgpu::TextureUsage::CopySrc);
  up.depth_t = texture(*d, 8, 4, wgpu::TextureFormat::R32Float, pack_use);
  up.motion_t = texture(*d, 8, 4, wgpu::TextureFormat::RG16Float, pack_use);
  up.depth_view = up.depth_t.CreateView();
  up.motion_view = up.motion_t.CreateView();
  r::bind_vendor_upscale_targets(*d, up, targets);
  r::FrameRecorder rec;
  rec.init(*d, "upscale.test", 2);
  rec.begin_frame(*d);
  wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
  r::encode_vendor_upscale_inputs(up, pipelines, rec, enc, targets);
  rec.end_frame(enc);
  const wgpu::CommandBuffer cmd = enc.Finish();
  d->queue.Submit(1, &cmd);
  rec.after_submit(*d);

  const std::vector<uint8_t> depth = read_bytes(*d, up.depth_t, 8, 4, 4);
  CHECK(depth.size() == size_t{8} * 4 * 4);
  for (size_t i = 0; i + 4 <= depth.size(); i += 4) {
    float got = 0;
    std::memcpy(&got, &depth[i], 4);
    CHECK(got == 0.3f);
  }
  const std::vector<uint8_t> m = read_bytes(*d, up.motion_t, 8, 4, 4);
  CHECK(m.size() == size_t{8} * 4 * 4);
  if (m.size() >= 4) CHECK(half(&m[0]) == 0.125f && half(&m[2]) == -0.5f);
  const std::vector<uint8_t> c = read_bytes(*d, up.colour_t, 8, 4, 8);
  if (c.size() >= 8) CHECK(half(&c[0]) == 0.5f && half(&c[6]) == 1.0f);
  CHECK(d->errors.load() == 0);
}

TEST(where_the_upscaler_cannot_run_setting_it_up_says_why) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::PipelineSet pipelines;
  r::VendorUpscale up;
  std::string why;
  const bool made = r::create_vendor_upscale(*d, pipelines, up, "dlss", &why);
  // Only an NVIDIA GPU in a build with DLSS runs it; a software adapter never does.
  if (d->report.software) CHECK(!made);
  if (!made) {
    CHECK(!why.empty());
    CHECK(!up.side);
  }
  r::VendorUpscale none;
  CHECK(!r::create_vendor_upscale(*d, pipelines, none, "no-such-vendor", &why));
  CHECK(!why.empty());
}

// Where the upscaler runs (an NVIDIA GPU, a build with -DGE_DLSS=ON): a frame of one colour drawn
// at half the output's size comes out of it at the output's size in about that colour, through
// the two submits and the shared images, and a cut starts the history over.
TEST(where_the_upscaler_runs_a_frame_comes_out_at_the_output_size) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::gpu::PipelineSet pipelines;
  r::VendorUpscale up;
  std::string why;
  if (!r::create_vendor_upscale(*d, pipelines, up, "dlss", &why)) return;  // said above
  CHECK(pipelines.finish(*d));
  const r::FrameTargets targets = r::create_targets(*d, "upscale.test", 32, 16);
  CHECK_MSG(r::create_vendor_upscale_targets(*d, up, targets, 64, 32, &why), why);
  const double green[4] = {0.0, 0.5, 0.0, 1.0};
  const double still[4] = {0.0, 0.0, 0.0, 0.0};
  r::FrameRecorder rec;
  rec.init(*d, "upscale.test", 2);
  for (int frame = 0; frame < 4; ++frame) {
    if (frame == 2) r::reset_vendor_upscale(up);
    clear_targets(*d, targets, green, 0.5f, still);
    rec.begin_frame(*d);
    wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
    r::encode_vendor_upscale_inputs(up, pipelines, rec, enc, targets);
    rec.end_frame(enc);
    const wgpu::CommandBuffer cmd = enc.Finish();
    d->queue.Submit(1, &cmd);
    rec.after_submit(*d);
    const double jitter[2] = {0.25 * (frame % 2 == 0 ? 1 : -1), 0.0};
    CHECK_MSG(r::run_vendor_upscale(*d, up, jitter, &why), why);
  }
  CHECK(r::vendor_upscale_output(up).Get() != nullptr);
  const std::vector<uint8_t> out = read_bytes(*d, up.output_t, 64, 32, 8);
  CHECK(out.size() == size_t{64} * 32 * 8);
  if (out.size() >= 8) {
    const size_t mid = ((size_t{16} * 64) + 32) * 8;
    CHECK_MSG(std::fabs(half(&out[mid + 2]) - 0.5f) < 0.1f, std::to_string(half(&out[mid + 2])));
    CHECK(half(&out[mid]) < 0.1f);
  }
  CHECK(d->errors.load() == 0);
}
