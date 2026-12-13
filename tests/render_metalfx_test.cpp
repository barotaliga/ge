// MetalFX in the frame (engine/render/metalfx.hpp). On any adapter: the pack writes each render
// pixel's depth as the four bytes of its float, low byte in red, and the motion's rg as RG16F,
// exactly. Off Metal, setting MetalFX up says why. On a Mac: a frame of one colour, drawn at
// half the output's size, comes out of MetalFX at the output's size in that colour, through the
// two submits and the shared images; and a pattern finer than the render pixels, jittered as the
// engine jitters, is rebuilt best with the engine's jitter sign (the four signs' errors printed).
//
// ge:summary Tests for MetalFX in the frame: the pack's bytes, the refusal, a frame scaled on a Mac
// ge:keywords test render metalfx upscale pack-depth temporal-scaler native-side-path
// ge:skill render testing
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/metalfx.hpp"
#include "render/taa.hpp"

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

TEST(the_pack_writes_the_depths_bytes_and_the_motion_exactly) {
  auto d = ge::test::test_device();
  if (!d) return;
  const r::FrameTargets targets = r::create_targets(*d, "metalfx.test", 8, 4);
  const double grey[4] = {0.5, 0.5, 0.5, 1.0};
  const double motion[4] = {0.125, -0.5, 0.75, 0.0};
  clear_targets(*d, targets, grey, 0.25f, motion);
  ge::gpu::PipelineSet pipelines;
  r::MetalFx fx;
  r::create_metalfx_pack(*d, pipelines, fx);
  CHECK(pipelines.finish(*d));
  const auto pack_use = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
  fx.in_width = 8;
  fx.in_height = 4;
  fx.colour_t = texture(*d, 8, 4, wgpu::TextureFormat::RGBA16Float,
                        wgpu::TextureUsage::CopyDst | wgpu::TextureUsage::CopySrc);
  fx.depth_t = texture(*d, 8, 4, wgpu::TextureFormat::RGBA8Unorm, pack_use);
  fx.motion_t = texture(*d, 8, 4, wgpu::TextureFormat::RG16Float, pack_use);
  fx.depth_view = fx.depth_t.CreateView();
  fx.motion_view = fx.motion_t.CreateView();
  r::bind_metalfx_targets(*d, fx, targets);
  r::FrameRecorder rec;
  rec.init(*d, "metalfx.test", 2);
  rec.begin_frame(*d);
  wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
  r::encode_metalfx_inputs(*d, fx, pipelines, rec, enc, targets);
  rec.end_frame(enc);
  const wgpu::CommandBuffer cmd = enc.Finish();
  d->queue.Submit(1, &cmd);
  rec.after_submit(*d);

  const std::vector<uint8_t> depth = read_bytes(*d, fx.depth_t, 8, 4, 4);
  CHECK(depth.size() == size_t{8} * 4 * 4);
  if (depth.size() < 4) return;
  uint32_t bits = 0;
  const float quarter = 0.25f;
  std::memcpy(&bits, &quarter, 4);
  for (size_t i = 0; i < depth.size(); i += 4) {
    const uint32_t got = depth[i] | (depth[i + 1] << 8) | (depth[i + 2] << 16) |
                         (static_cast<uint32_t>(depth[i + 3]) << 24);
    CHECK(got == bits);
  }
  const std::vector<uint8_t> m = read_bytes(*d, fx.motion_t, 8, 4, 4);
  CHECK(m.size() == size_t{8} * 4 * 4);
  if (m.size() < 4) return;
  CHECK(half(&m[0]) == 0.125f && half(&m[2]) == -0.5f);
  const std::vector<uint8_t> c = read_bytes(*d, fx.colour_t, 8, 4, 8);
  if (c.size() >= 8) CHECK(half(&c[0]) == 0.5f && half(&c[6]) == 1.0f);
  CHECK(d->errors.load() == 0);
}

TEST(off_metal_metalfx_says_why) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend == "metal") return;
  ge::gpu::PipelineSet pipelines;
  r::MetalFx fx;
  std::string why;
  CHECK(!r::create_metalfx(*d, pipelines, fx, &why));
  CHECK(!why.empty());
}

TEST(on_a_mac_metalfx_scales_a_frame_through_the_two_submits) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  ge::gpu::PipelineSet pipelines;
  r::MetalFx fx;
  std::string why;
  if (!r::create_metalfx(*d, pipelines, fx, &why)) return;  // no temporal scaler on this GPU
  CHECK(pipelines.finish(*d));
  const r::FrameTargets targets = r::create_targets(*d, "metalfx.test", 32, 32);
  CHECK(r::create_metalfx_targets(*d, fx, targets, 64, 64, &why));
  const double orange[4] = {1.0, 0.5, 0.0, 1.0};
  const double still[4] = {0.0, 0.0, 0.0, 0.0};
  const double jitter[4][2] = {{0.0, -0.1667}, {-0.25, 0.1667}, {0.25, -0.3889}, {-0.375, 0.0556}};
  r::FrameRecorder rec;
  rec.init(*d, "metalfx.test", 2);
  for (const auto& j : jitter) {
    clear_targets(*d, targets, orange, 0.0f, still);
    rec.begin_frame(*d);
    wgpu::CommandEncoder enc = d->device.CreateCommandEncoder();
    r::encode_metalfx_inputs(*d, fx, pipelines, rec, enc, targets);
    rec.end_frame(enc);
    const wgpu::CommandBuffer cmd = enc.Finish();
    d->queue.Submit(1, &cmd);
    rec.after_submit(*d);
    CHECK(r::run_metalfx(*d, fx, j, &why));
  }
  const std::vector<uint8_t> out = read_bytes(*d, fx.output_t, 64, 64, 8);
  CHECK(out.size() == size_t{64} * 64 * 8);
  if (out.size() < 8) return;
  const uint8_t* mid = &out[((size_t{32} * 64) + 32) * 8];
  CHECK(half(mid) > 0.9f && half(mid) < 1.1f);
  CHECK(half(mid + 2) > 0.4f && half(mid + 2) < 0.6f);
  CHECK(half(mid + 4) < 0.05f);
  CHECK(d->errors.load() == 0);
}

namespace {

// A pattern finer than the render size's pixels, in output pixels (centres at +0.5): what the
// scaler should rebuild from jittered render frames.
double fine_pattern(double x, double y) {
  constexpr double kTau = 6.283185307179586;
  return 0.5 + (0.2 * std::sin(kTau * x / 3.3)) + (0.2 * std::sin(kTau * y / 3.7));
}

// The image's pixels written through Dawn, then given back to the side path.
bool write_side(ge::gpu::Device& d, ge::gpu::MetalSide& side, ge::gpu::MetalSide::ImageId image,
                const std::vector<uint8_t>& bytes, uint32_t w, uint32_t h, uint32_t bpp) {
  std::string why;
  const wgpu::Texture t = side.share(image, d, &why);
  if (!t) return false;
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = t;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = w * bpp;
  layout.rowsPerImage = h;
  const wgpu::Extent3D size{w, h, 1};
  d.queue.WriteTexture(&dst, bytes.data(), bytes.size(), &layout, &size);
  return side.give_back(image, d, &why);
}

// The scaler's mean error against the pattern after `frames` jittered frames, with MetalFX told
// the jitter times (`sx`, `sy`); negative when the side path fails.
double scaled_error(ge::gpu::Device& d, ge::gpu::MetalSide& side, double sx, double sy) {
  using Side = ge::gpu::MetalSide;
  constexpr uint32_t kIn = 32;
  constexpr uint32_t kOut = 64;
  std::string why;
  Side::ScalerDesc desc;
  desc.in_width = desc.in_height = kIn;
  desc.out_width = desc.out_height = kOut;
  desc.colour = desc.output = Side::Format::rgba8;
  const Side::ScalerId scaler = side.make_scaler(desc, &why);
  const Side::ImageId colour = side.make_image(kIn, kIn, &why);
  const Side::ImageId depth = side.make_image(kIn, kIn, &why);
  const Side::ImageId motion = side.make_image(kIn, kIn, &why, Side::Format::rg16f);
  const Side::ImageId output = side.make_image(kOut, kOut, &why);
  if (scaler == 0 || colour == 0 || depth == 0 || motion == 0 || output == 0) return -1.0;
  const std::vector<uint8_t> zeros(size_t{kIn} * kIn * 4, 0);
  if (!write_side(d, side, depth, zeros, kIn, kIn, 4)) return -1.0;
  if (!write_side(d, side, motion, zeros, kIn, kIn, 4)) return -1.0;
  const int phases = r::taa_phases(0.5);
  std::vector<uint8_t> px(size_t{kIn} * kIn * 4);
  for (int frame = 0; frame < 4 * phases; ++frame) {
    double j[2];
    r::taa_jitter(static_cast<uint64_t>(frame), phases, j);
    // The projection shifted by j: each pixel's sample sits at its centre minus j.
    for (uint32_t y = 0; y < kIn; ++y) {
      for (uint32_t x = 0; x < kIn; ++x) {
        const double v = fine_pattern(2.0 * (x + 0.5 - j[0]), 2.0 * (y + 0.5 - j[1]));
        uint8_t* p = &px[((size_t{y} * kIn) + x) * 4];
        p[0] = p[1] = p[2] = static_cast<uint8_t>(std::lround(v * 255.0));
        p[3] = 255;
      }
    }
    if (!write_side(d, side, colour, px, kIn, kIn, 4)) return -1.0;
    Side::UpscaleFrame f;
    f.colour = colour;
    f.depth = depth;
    f.motion = motion;
    f.output = output;
    f.jitter_x = static_cast<float>(sx * j[0]);
    f.jitter_y = static_cast<float>(sy * j[1]);
    f.reset = frame == 0;
    if (!side.upscale(scaler, f, &why)) return -1.0;
  }
  std::vector<uint8_t> out;
  if (!side.read_back(output, &out, &why) || out.size() != size_t{kOut} * kOut * 4) return -1.0;
  double sum = 0.0;
  int n = 0;
  for (uint32_t y = 8; y < kOut - 8; ++y) {
    for (uint32_t x = 8; x < kOut - 8; ++x) {
      sum +=
          std::fabs((out[((size_t{y} * kOut) + x) * 4] / 255.0) - fine_pattern(x + 0.5, y + 0.5));
      ++n;
    }
  }
  return sum / n;
}

}  // namespace

TEST(on_a_mac_metalfx_rebuilds_fine_detail_with_the_engines_jitter_sign) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::string why;
  auto side = ge::gpu::MetalSide::open(*d, &why);
  if (!side || side->caps().upscaler != "metalfx") return;
  const double k = r::kMetalFxJitterSign;
  const double ours = scaled_error(*d, *side, k, k);
  const double flip_x = scaled_error(*d, *side, -k, k);
  const double flip_y = scaled_error(*d, *side, k, -k);
  const double flip_both = scaled_error(*d, *side, -k, -k);
  std::printf(
      "metalfx error by jitter sign: ours (%+g,%+g) %.4f, x flipped %.4f, y flipped %.4f, "
      "both flipped %.4f\n",
      k, k, ours, flip_x, flip_y, flip_both);
  CHECK(ours >= 0.0);
  CHECK(ours < flip_x && ours < flip_y && ours < flip_both);
}
