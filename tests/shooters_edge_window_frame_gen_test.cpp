// The window's frame generation (games/shooters_edge/client/window_frame_gen.hpp). On any adapter:
// off, in classic mode, with HDR or the side presenter it is not opened and the worlds keep the
// surface's format; a frame drawn while the shared images are not there goes into the plain target
// and is shown in the surface's image as drawn, with no second present. On a Mac with MetalFX's
// interpolator: the second frame is a made one, and the drawn one follows in a second present.
//
// ge:summary Tests for the window's frame generation: refusals, the plain frame, two presents
// ge:keywords test vid_framegen frame-generation open_frame_gen frame_gen_show frame_gen_second
// ge:skill render testing
#include <cstdint>
#include <memory>
#include <vector>

#include "check.hpp"
#include "gpu/pipeline.hpp"
#include "gpu_support.hpp"
#include "render/frame.hpp"
#include "render/frame_gen.hpp"
#include "shooters_edge/client/window_frame_gen.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace r = ge::render;

constexpr auto kBgra = wgpu::TextureFormat::BGRA8Unorm;

// The texture's pixels (4 bytes each), copied out and mapped.
std::vector<uint8_t> read_bytes(ge::gpu::Device& d, const wgpu::Texture& t, uint32_t w,
                                uint32_t h) {
  const uint32_t row = ((w * 4) + 255) / 256 * 256;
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
    out.insert(out.end(), p + at, p + at + (size_t{w} * 4));
  }
  return out;
}

wgpu::Texture surface_texture(ge::gpu::Device& d, uint32_t w, uint32_t h) {
  wgpu::TextureDescriptor desc{};
  desc.size = {w, h, 1};
  desc.format = kBgra;
  desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
  return d.device.CreateTexture(&desc);
}

// What a world's post pass would draw: `view` cleared to orange in the frame's encoder, then the
// frame's depth and motion handed over.
void draw_frame(ge::gpu::Device& d, cl::WindowFrameGen& g, const r::FrameTargets& targets,
                const wgpu::TextureView& view) {
  r::FrameRecorder rec;
  rec.init(d, "framegen.window.test", 2);
  rec.begin_frame(d);
  wgpu::CommandEncoder enc = d.device.CreateCommandEncoder();
  wgpu::RenderPassColorAttachment c{};
  c.view = view;
  c.clearValue = {1.0, 0.5, 0.0, 1.0};
  c.loadOp = wgpu::LoadOp::Clear;
  c.storeOp = wgpu::StoreOp::Store;
  c.depthSlice = wgpu::kDepthSliceUndefined;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 1;
  desc.colorAttachments = &c;
  enc.BeginRenderPass(&desc).End();
  cl::frame_gen_pack(d, g, targets, rec, enc);
  rec.end_frame(enc);
  const wgpu::CommandBuffer cmd = enc.Finish();
  d.queue.Submit(1, &cmd);
  rec.after_submit(d);
}

bool orange_bgra(const std::vector<uint8_t>& px) {
  if (px.empty()) return false;
  for (size_t i = 0; i + 3 < px.size(); i += 4)
    if (px[i] > 5 || px[i + 1] < 120 || px[i + 1] > 135 || px[i + 2] < 250 || px[i + 3] != 255)
      return false;
  return true;
}

// The middle pixel orange (a made frame's edges are the interpolator's to fill).
bool middle_orange(const std::vector<uint8_t>& px, uint32_t w, uint32_t h) {
  const size_t at = ((size_t{h} / 2 * w) + (w / 2)) * 4;
  return px.size() > at + 3 && px[at] <= 5 && px[at + 1] >= 120 && px[at + 1] <= 135 &&
         px[at + 2] >= 250;
}

}  // namespace

TEST(frame_generation_stays_closed_where_the_window_cannot_use_it) {
  auto d = ge::test::test_device();
  if (!d) return;
  CHECK(cl::open_frame_gen(*d, false, false, false, false, kBgra) == nullptr);
  CHECK(cl::open_frame_gen(*d, true, true, false, false, kBgra) == nullptr);  // classic mode
  CHECK(cl::open_frame_gen(*d, true, false, true, false, kBgra) == nullptr);  // vid_sidepresent
  CHECK(cl::open_frame_gen(*d, true, false, false, true, wgpu::TextureFormat::RGBA16Float) ==
        nullptr);  // vid_hdr
  if (d->report.backend != "metal")
    CHECK(cl::open_frame_gen(*d, true, false, false, false, kBgra) == nullptr);
  CHECK(cl::world_format(nullptr, kBgra) == kBgra);
  cl::WindowFrameGen g;
  CHECK(cl::world_format(&g, kBgra) == wgpu::TextureFormat::RGBA8Unorm);
  CHECK(d->errors.load() == 0);
}

TEST(a_frame_without_the_shared_images_is_shown_as_drawn_with_one_present) {
  auto d = ge::test::test_device();
  if (!d) return;
  cl::WindowFrameGen g;
  r::create_frame_gen_passes(*d, g.pipelines, kBgra, g.fg);
  CHECK(g.pipelines.finish(*d));
  g.want = g.allowed = true;
  const r::FrameTargets none;  // a world with no depth target (a 46 map's classic picture)
  const wgpu::TextureView& into = cl::frame_gen_target(*d, g, none, 8, 4);
  CHECK(g.on_plain && g.plain.width == 8 && g.plain.height == 4);
  draw_frame(*d, g, none, into);
  CHECK(!g.packed);
  const wgpu::Texture surface = surface_texture(*d, 8, 4);
  cl::frame_gen_show(*d, g, r::FrameView{}, surface.CreateView());
  CHECK(!g.pending);
  CHECK(orange_bgra(read_bytes(*d, surface, 8, 4)));
  int acquired = 0, presented = 0;
  cl::frame_gen_second(
      *d, g,
      [&] {
        ++acquired;
        return surface.CreateView();
      },
      [&] { ++presented; });
  CHECK(acquired == 0 && presented == 0);
  CHECK(d->errors.load() == 0);
}

TEST(on_a_mac_the_made_frame_is_shown_and_the_drawn_one_presented_after_it) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::unique_ptr<cl::WindowFrameGen> g = cl::open_frame_gen(*d, true, false, false, false, kBgra);
  if (!g) return;  // no MetalFX interpolator on this Mac (before macOS 26)
  g->allowed = true;
  const r::FrameTargets targets = r::create_targets(*d, "framegen.window.test", 64, 64);
  const wgpu::Texture surface = surface_texture(*d, 64, 64);
  int presented = 0;
  for (int n = 0; n < 2; ++n) {  // nothing moves: depth and motion cleared by create_targets
    const wgpu::TextureView into = cl::frame_gen_target(*d, *g, targets, 64, 64);
    CHECK(!g->on_plain);
    draw_frame(*d, *g, targets, into);
    CHECK(g->packed);
    cl::frame_gen_show(*d, *g, r::FrameView{}, surface.CreateView());
    CHECK(g->pending == (n == 1));  // the first drawn frame has none before it
    CHECK(middle_orange(read_bytes(*d, surface, 64, 64), 64, 64));
    cl::frame_gen_second(*d, *g, [&] { return surface.CreateView(); }, [&] { ++presented; });
    CHECK(presented == n);
  }
  CHECK(d->errors.load() == 0);
}

TEST(frames_are_made_only_while_the_drawn_ones_are_slower_than_the_display) {
  cl::WindowFrameGen g;
  CHECK(cl::frame_gen_worth(g, 0.0, 0));  // no refresh known: always
  g.refresh_hz = 120;
  constexpr uint64_t kMs = 1'000'000;
  uint64_t now = 0;
  bool worth = true;
  for (int i = 0; i < 40; ++i) {  // drawn at the refresh: none made
    now += 8 * kMs;
    worth = cl::frame_gen_worth(g, 0.0083, now);
    g.made_last = worth;
  }
  CHECK(!worth);
  for (int i = 0; i < 40; ++i) {  // drawn at 30 a second: made
    now += 33 * kMs;
    worth = cl::frame_gen_worth(g, 0.033, now);
    g.made_last = worth;
  }
  CHECK(worth);
  // Five seconds of made frames later, a short run shown alone learns the rate again; drawn at
  // the refresh by then, none are made after it.
  int alone = 0;
  for (int i = 0; i < 400; ++i) {
    now += 16 * kMs;
    worth = cl::frame_gen_worth(g, g.made_last ? 0.016 : 0.0083, now);
    if (!worth) ++alone;
    g.made_last = worth;
  }
  CHECK(!worth);
  CHECK(alone > 16);
}
