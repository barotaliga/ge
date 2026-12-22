// kits/brush/app/material_show.hpp: on a device (the software adapter here and on CI) a picture
// shown in a surface of its own size comes out byte for byte with no display bits, each channel
// doubled and stopped at its top with one, and brighter in the middle under a gamma above 1, with
// no validation error.
//
// ge:summary Tests for the classic picture's show pass: own bytes, display bits, gamma
// ge:keywords test brush material-show display-bits gamma surface classic-picture show-box
// ge:skill brush testing
#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

#include "brush/app/material_show.hpp"
#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"

namespace {

namespace ba = ge::brush::app;
namespace r = ge::render;

constexpr uint32_t kWide = 4, kHigh = 2;

// Eight pixels from black to white, the red channel stepping fastest.
std::vector<uint8_t> ramp() {
  std::vector<uint8_t> out;
  for (uint32_t i = 0; i < kWide * kHigh; ++i) {
    out.push_back(uint8_t(i * 36));
    out.push_back(uint8_t(i * 18));
    out.push_back(uint8_t(255 - i * 30));
    out.push_back(255);
  }
  return out;
}

struct Rig {
  std::unique_ptr<ge::gpu::Device> device;
  ge::gpu::PipelineSet pipelines;
  ba::MaterialShow show;
  wgpu::Texture picture;
  ge::gpu::Target surface;
  r::FrameRecorder rec;
};

bool open(Rig& rig) {
  rig.device = ge::test::test_device();
  if (!rig.device) return false;
  ge::gpu::Device& d = *rig.device;
  ba::create_material_show(d, rig.pipelines, rig.show, wgpu::TextureFormat::RGBA8Unorm);
  if (!rig.pipelines.finish(d)) return false;
  rig.picture =
      r::make_texture(d, "show.test.picture", kWide, kHigh, 1, wgpu::TextureFormat::RGBA8Unorm,
                      wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst);
  const std::vector<uint8_t> bytes = ramp();
  wgpu::TexelCopyTextureInfo to{};
  to.texture = rig.picture;
  wgpu::TexelCopyBufferLayout rows{};
  rows.bytesPerRow = kWide * 4;
  rows.rowsPerImage = kHigh;
  const wgpu::Extent3D size{kWide, kHigh, 1};
  d.queue.WriteTexture(&to, bytes.data(), bytes.size(), &rows, &size);
  ba::bind_material_show(d, rig.show, rig.picture.CreateView());
  rig.surface = ge::gpu::create_target(d, "show.test.surface", kWide, kHigh);
  rig.rec.init(d, "show.test.timer", 4);
  return true;
}

ge::gpu::Image shown(Rig& rig, int bits, double gamma, const ba::ShowBox& box = {}) {
  ge::gpu::Device& d = *rig.device;
  ba::set_material_show(d, rig.show, bits, gamma);
  rig.rec.begin_frame(d);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  ba::encode_material_show(rig.show, rig.pipelines, rig.rec, e, rig.surface.view, box);
  rig.rec.end_frame(e);
  const wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  rig.rec.after_submit(d);
  return ge::gpu::read_now(d, rig.surface);
}

}  // namespace

TEST(a_picture_shown_at_its_own_size_keeps_its_bytes) {
  Rig rig;
  if (!open(rig)) return;
  const ge::gpu::Image out = shown(rig, 0, 1.0);
  const std::vector<uint8_t> in = ramp();
  CHECK(out.width == kWide && out.height == kHigh);
  CHECK(out.rgba == in);
  CHECK(rig.device->errors == 0);
}

TEST(a_picture_shown_in_a_part_of_the_surface_leaves_the_rest_black) {
  Rig rig;
  if (!open(rig)) return;
  rig.surface = ge::gpu::create_target(*rig.device, "show.test.surface", kWide * 2, kHigh * 2);
  const ge::gpu::Image out = shown(rig, 0, 1.0, {3, 1, kWide, kHigh});
  const std::vector<uint8_t> in = ramp();
  bool same = out.rgba.size() == in.size() * 4;
  for (uint32_t y = 0; same && y < kHigh * 2; ++y) {
    for (uint32_t x = 0; x < kWide * 2; ++x) {
      const bool inside = x >= 3 && x < 3 + kWide && y >= 1 && y < 1 + kHigh;
      for (uint32_t c = 0; c < 3; ++c) {
        const uint8_t want = inside ? in[(((y - 1) * kWide + x - 3) * 4) + c] : uint8_t(0);
        same = same && out.rgba[((y * kWide * 2 + x) * 4) + c] == want;
      }
    }
  }
  CHECK(same);
  CHECK(rig.device->errors == 0);
}

TEST(each_display_bit_doubles_a_channel_up_to_its_top) {
  Rig rig;
  if (!open(rig)) return;
  const std::vector<uint8_t> in = ramp();
  for (int bits = 1; bits <= 2; ++bits) {
    const ge::gpu::Image out = shown(rig, bits, 1.0);
    bool same = out.rgba.size() == in.size();
    for (size_t i = 0; same && i < in.size(); ++i) {
      const int want = i % 4 == 3 ? 255 : std::min(int(in[i]) << bits, 255);
      same = int(out.rgba[i]) == want;
    }
    CHECK(same);
  }
  CHECK(rig.device->errors == 0);
}

TEST(a_gamma_above_one_brightens_the_middle_and_keeps_the_ends) {
  Rig rig;
  if (!open(rig)) return;
  const std::vector<uint8_t> in = ramp();
  const ge::gpu::Image out = shown(rig, 0, 1.5);
  CHECK(out.rgba.size() == in.size());
  // The first pixel's red is 0 and its blue 255: the ends stay; the fourth's red (108) rises.
  CHECK(out.rgba[0] == 0 && out.rgba[2] == 255);
  const size_t fourth = 12;  // the fourth pixel's first byte
  CHECK(out.rgba[fourth] > in[fourth] + 20);
  CHECK(rig.device->errors == 0);
}
