// The window's frame generation (games/shooters_edge/client/window_frame_gen.hpp). On any adapter:
// off, in classic mode, with HDR or the side presenter it is not opened and the worlds keep the
// surface's format; a frame drawn while the shared images are not there goes into the plain target
// and is shown as drawn: in the surface's image when the window acquired it, or, with the stand-in,
// in one image asked for after the scene and presented once. On a Mac with MetalFX's interpolator:
// the second frame is a made one, presented, and the drawn one follows in a second image.
//
// ge:summary Tests for the window's frame generation: refusals, the plain frame, two presents
// ge:keywords test vid_framegen frame-generation open_frame_gen frame_gen_show frame_gen_stand_in
// ge:skill render testing
#include <cstdint>
#include <cstring>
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
  const size_t line = size_t{w} * 4;
  std::vector<uint8_t> out(line * h);  // sized first: GCC 13 at -O3 misreads insert in a loop
  for (uint32_t y = 0; y < h; ++y)
    std::memcpy(out.data() + (y * line), p + (size_t{y} * row), line);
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
  CHECK(cl::open_frame_gen(*d, 0, false, false, false, kBgra) == nullptr);
  CHECK(cl::open_frame_gen(*d, 1, true, false, false, kBgra) == nullptr);  // classic mode
  CHECK(cl::open_frame_gen(*d, 1, false, true, false, kBgra) == nullptr);  // vid_sidepresent
  CHECK(cl::open_frame_gen(*d, 1, false, false, true, wgpu::TextureFormat::RGBA16Float) ==
        nullptr);            // vid_hdr
  if (d->report.software) {  // made frames never pay on a processor
    CHECK(cl::open_frame_gen(*d, 1, false, false, false, kBgra) == nullptr);
    CHECK(cl::open_frame_gen(*d, 2, false, false, false, kBgra) == nullptr);
  }
  CHECK(cl::world_format(nullptr, kBgra) == kBgra);
  cl::WindowFrameGen g;
  CHECK(cl::world_format(&g, kBgra) == wgpu::TextureFormat::RGBA8Unorm);
  CHECK(d->errors.load() == 0);
}

// The window's hooks, counted: every acquire hands out `image`.
struct Hooks {
  int acquired = 0, timed = 0, presented = 0;
  void set(cl::WindowFrameGen& g, const wgpu::Texture& image) {
    g.acquire = [this, image](bool first) {
      ++acquired;
      timed += first ? 1 : 0;
      return image.CreateView();
    };
    g.present = [this] { ++presented; };
  }
};

TEST(a_frame_without_the_shared_images_is_shown_as_drawn_with_one_present) {
  auto d = ge::test::test_device();
  if (!d) return;
  cl::WindowFrameGen g;
  r::create_frame_gen_passes(*d, g.pipelines, kBgra, g.fg);
  CHECK(g.pipelines.finish(*d));
  const wgpu::Texture surface = surface_texture(*d, 8, 4);
  Hooks hooks;
  hooks.set(g, surface);
  const r::FrameTargets none;  // a world with no depth target (a 46 map's classic picture)
  // Nothing over the world: the stand-in, the image asked for after the scene, one present.
  g.want = g.allowed = true;
  const wgpu::TextureView stand = cl::frame_gen_stand_in(*d, g, 8, 4, kBgra);
  CHECK(stand && g.late);
  const wgpu::TextureView& into = cl::frame_gen_target(*d, g, none, 8, 4);
  CHECK(g.on_plain && g.plain.width == 8 && g.plain.height == 4);
  draw_frame(*d, g, none, into);
  CHECK(!g.packed);
  cl::frame_gen_show(*d, g, r::FrameView{}, stand);
  CHECK(hooks.acquired == 1 && hooks.timed == 1 && hooks.presented == 1);
  CHECK(orange_bgra(read_bytes(*d, surface, 8, 4)));
  CHECK(g.stand_shown && orange_bgra(read_bytes(*d, g.stand.texture, 8, 4)));
  CHECK(cl::frame_gen_presented(&g) && !cl::frame_gen_presented(&g));
  // A menu up: no stand-in; the window's own image, presented by the window.
  g.allowed = false;
  CHECK(!cl::frame_gen_stand_in(*d, g, 8, 4, kBgra) && !g.late);
  draw_frame(*d, g, none, cl::frame_gen_target(*d, g, none, 8, 4));
  cl::frame_gen_show(*d, g, r::FrameView{}, surface.CreateView());
  CHECK(hooks.acquired == 1 && hooks.presented == 1 && !g.stand_shown);
  CHECK(!cl::frame_gen_presented(&g));
  CHECK(d->errors.load() == 0);
}

TEST(on_a_mac_the_made_frame_is_presented_and_the_drawn_one_after_it) {
  auto d = ge::test::test_device();
  if (!d || d->report.backend != "metal") return;
  std::unique_ptr<cl::WindowFrameGen> g = cl::open_frame_gen(*d, 1, false, false, false, kBgra);
  if (!g) return;  // no MetalFX interpolator on this Mac (before macOS 26)
  g->allowed = true;
  const r::FrameTargets targets = r::create_targets(*d, "framegen.window.test", 64, 64);
  const wgpu::Texture surface = surface_texture(*d, 64, 64);
  Hooks hooks;
  hooks.set(*g, surface);
  for (int n = 0; n < 2; ++n) {  // nothing moves: depth and motion cleared by create_targets
    const wgpu::TextureView stand = cl::frame_gen_stand_in(*d, *g, 64, 64, kBgra);
    CHECK(stand);
    const wgpu::TextureView into = cl::frame_gen_target(*d, *g, targets, 64, 64);
    CHECK(!g->on_plain);
    draw_frame(*d, *g, targets, into);
    CHECK(g->packed);
    cl::frame_gen_show(*d, *g, r::FrameView{}, stand);
    CHECK(g->made_last == (n == 1));  // the first drawn frame has none before it
    CHECK(hooks.presented == 1 + (2 * n) && hooks.timed == n + 1);
    CHECK(middle_orange(read_bytes(*d, surface, 64, 64), 64, 64));
    CHECK(cl::frame_gen_presented(g.get()));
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

TEST(frames_are_made_only_where_they_show_more_than_the_interpolator_costs) {
  // The Mac at 1440p: drawn 21.3 ms apart alone, the interpolator 5.5 ms, 120 Hz: about 75 shown
  // frames a second against 47, so made.
  CHECK(cl::frame_gen_pays(0.0213, 0.0055, 120));
  CHECK(!cl::frame_gen_pays(0.0083, 0, 120));   // already at the refresh
  CHECK(!cl::frame_gen_pays(0.010, 0.010, 0));  // the interpolator as dear as the scene
  CHECK(cl::frame_gen_pays(0.033, 0.005, 0));   // no refresh known: by the cost alone
  CHECK(!cl::frame_gen_pays(0, 0.005, 120));    // nothing learnt yet
  // With the interpolator's time known, a scene it would barely double is shown alone.
  cl::WindowFrameGen g;
  g.refresh_hz = 240;
  g.fg.side_gpu_ms = 12;
  bool worth = true;
  uint64_t now = 0;
  for (int i = 0; i < 40; ++i) {  // drawn 16 ms apart: 2 / 28 ms = 71 against 62 a second
    now += 16'000'000;
    worth = cl::frame_gen_worth(g, 0.016, now);
    g.made_last = worth;
  }
  CHECK(!worth);
}
