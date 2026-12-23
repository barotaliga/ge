// The engine's own frame interpolator (engine/render/frame_interp.hpp), on any adapter: two frames
// of a small painted scene (a patterned ground sliding one way, a nearer block the other way over
// it, a HUD bar standing still) go in, and the made frame is held against the scene painted at the
// half-way moment. It must be far closer to that than a plain blend of the two frames, keep the
// HUD's pixels as they are, and come out the same twice.
//
// ge:summary Tests for the frame interpolator: a made frame against the true half-way picture
// ge:keywords test render frame-generation frame_interp interpolator psnr hud disocclusion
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
#include "render/frame.hpp"
#include "render/frame_gen.hpp"

namespace {

namespace r = ge::render;

constexpr int kW = 256, kH = 160;
constexpr int kGroundStep[2] = {8, 4}, kBlockStep[2] = {-20, 6};  // pixels a drawn frame
constexpr float kGroundZ = 0.02f, kBlockZ = 0.2f;

struct Painted {
  std::vector<uint8_t> colour, depth;  // RGBA8 each
  std::vector<uint16_t> motion;        // RG16F, uv
};

// A pattern of blobs two dozen pixels wide with finer grain: something to line up at any shift.
uint8_t pattern(int x, int y, int seed) {
  const double a = std::sin(x * 0.31 + seed) + std::sin(y * 0.23 + 2.0 * seed) +
                   std::sin((x + y) * 0.11) + 0.6 * std::sin(x * 1.1 - y * 0.7);
  return static_cast<uint8_t>(std::lround(128.0 + 30.0 * a));
}

bool hud(int x, int y) { return y >= 140 && y < 154 && x >= 20 && x < 120 && (x / 6) % 2 == 0; }
// See-through lettering over the moving ground, 80 % of a light grey: strokes 3 pixels wide in no
// repeating order, so that no shift lines them up with themselves.
bool text(int x, int y) {
  if (y < 8 || y >= 32 || x < 12 || x >= 200) return false;
  const uint32_t h =
      (static_cast<uint32_t>(x / 3) * 0x9E3779B1u) ^ (static_cast<uint32_t>(y / 3) * 0x85EBCA77u);
  return ((h ^ (h >> 15)) * 0xC2B2AE3Du >> 30) == 0;
}

// The scene `halves` half-frames in.
Painted paint(int halves) {
  Painted p;
  p.colour.resize(size_t{kW} * kH * 4);
  p.depth.resize(size_t{kW} * kH * 4);
  p.motion.resize(size_t{kW} * kH * 2);
  const int gx = kGroundStep[0] * halves / 2, gy = kGroundStep[1] * halves / 2;
  const int bx = 120 + (kBlockStep[0] * halves / 2), by = 50 + (kBlockStep[1] * halves / 2);
  for (int y = 0; y < kH; ++y) {
    for (int x = 0; x < kW; ++x) {
      const size_t i = (size_t(y) * kW + size_t(x)) * 4;
      const bool block = x >= bx && x < bx + 48 && y >= by && y < by + 40;
      uint8_t c[3] = {pattern(x - gx, y - gy, 1), pattern(x - gx, y - gy, 2), 60};
      if (block) {
        c[0] = 40;
        c[1] = pattern(x - bx, y - by, 3);
        c[2] = pattern(x - bx, y - by, 4);
      }
      if (hud(x, y)) c[0] = c[1] = c[2] = 250;
      if (text(x, y))
        for (uint8_t& v : c) v = static_cast<uint8_t>((v + 200 * 4) / 5);
      std::memcpy(&p.colour[i], c, 3);
      p.colour[i + 3] = 255;
      const float z = block ? kBlockZ : kGroundZ;
      std::memcpy(&p.depth[i], &z, 4);
      const int* step = block ? kBlockStep : kGroundStep;
      p.motion[i / 2] = r::float_to_half(static_cast<float>(step[0]) / kW);
      p.motion[(i / 2) + 1] = r::float_to_half(static_cast<float>(step[1]) / kH);
    }
  }
  return p;
}

void upload(ge::gpu::Device& d, const wgpu::Texture& t, const void* data, size_t bytes) {
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = t;
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = kW * 4;
  layout.rowsPerImage = kH;
  const wgpu::Extent3D size{kW, kH, 1};
  d.queue.WriteTexture(&dst, data, bytes, &layout, &size);
}

// Over the rows [from, to).
double psnr(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, int from = 0,
            int to = kH) {
  double sum = 0;
  size_t n = 0;
  for (size_t i = size_t(from) * kW * 4; i < size_t(to) * kW * 4; ++i) {
    if (i % 4 == 3) continue;
    const double e = double(a[i]) - double(b[i]);
    sum += e * e;
    ++n;
  }
  return sum == 0 ? 99.0 : 10.0 * std::log10(255.0 * 255.0 * static_cast<double>(n) / sum);
}

// The scene's first two frames through the maker; the made frame's pixels.
std::vector<uint8_t> make(ge::gpu::Device& d, std::string* why) {
  ge::gpu::PipelineSet pipelines;
  r::FrameGen fg;
  const r::FrameGenOptions options{.own = true, .software = true};
  if (!r::create_frame_gen(d, pipelines, wgpu::TextureFormat::BGRA8Unorm, fg, why, options))
    return {};
  if (!pipelines.finish(d)) return {};
  r::FrameTargets targets = r::create_targets(d, "frameinterp.test", kW, kH);
  if (!r::create_frame_gen_targets(d, fg, targets, why)) return {};
  CHECK(r::frame_gen_maker(fg) == "own");
  fg.pipelines = &pipelines;  // the test packs by hand, so no encode_frame_gen_inputs names them
  for (int n = 0; n < 2; ++n) {
    const Painted p = paint(2 * n);
    upload(d, fg.frame_t[fg.current], p.colour.data(), p.colour.size());
    upload(d, fg.own_depth[fg.current], p.depth.data(), p.depth.size());
    upload(d, fg.motion_t, p.motion.data(), p.motion.size() * 2);
    CHECK(r::run_frame_gen(d, fg, {}, why) == (n == 1));  // the first has none before it
    r::advance_frame_gen(fg);
  }
  ge::gpu::Target out;
  out.texture = fg.output_t;
  out.width = kW;
  out.height = kH;
  out.format = wgpu::TextureFormat::RGBA8Unorm;
  return ge::gpu::read_now(d, out).rgba;
}

}  // namespace

TEST(the_made_frame_is_the_half_way_picture) {
  auto d = ge::test::test_device();
  if (!d) return;
  std::string why;
  const std::vector<uint8_t> made = make(*d, &why);
  CHECK(why.empty());
  CHECK(made.size() == size_t{kW} * kH * 4);
  if (made.size() != size_t{kW} * kH * 4) return;
  const Painted last = paint(0), truth = paint(1), now = paint(2);
  std::vector<uint8_t> blend(made.size());
  for (size_t i = 0; i < blend.size(); ++i)
    blend[i] = static_cast<uint8_t>((last.colour[i] + now.colour[i] + 1) / 2);
  const double ours = psnr(made, truth.colour), plain = psnr(blend, truth.colour);
  std::printf("made %.1f dB, blended %.1f dB\n", ours, plain);
  CHECK(ours > plain + 8.0);
  // Between the letters and the HUD bars the ground is hidden in both frames, so it is judged clear
  // of them: the ground and the box that crosses it.
  const double open = psnr(made, truth.colour, 40, 130);
  std::printf("clear of the overlay: made %.1f dB, blended %.1f dB\n", open,
              psnr(blend, truth.colour, 40, 130));
  CHECK(open > 34.0);
  CHECK(open > psnr(blend, truth.colour, 40, 130) + 14.0);
  double off = 0;  // the text's mean miss from the true half-way picture
  int lettered = 0;
  for (int y = 0; y < kH; ++y)
    for (int x = 0; x < kW; ++x) {
      if (!text(x, y)) continue;
      const size_t i = (size_t(y) * kW + size_t(x)) * 4;
      off += std::abs(int{made[i]} - int{truth.colour[i]});
      ++lettered;
    }
  std::printf("text off by %.1f of 255\n", off / lettered);
  CHECK(off / lettered < 12.0);
  int moved = 0;  // the HUD's own pixels stay as they are
  for (int y = 0; y < kH; ++y)
    for (int x = 0; x < kW; ++x)
      if (hud(x, y) && made[(size_t(y) * kW + size_t(x)) * 4] < 240) ++moved;
  CHECK(moved == 0);
  CHECK(make(*d, &why) == made);
  CHECK(d->errors.load() == 0);
}
