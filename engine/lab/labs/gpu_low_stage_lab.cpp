// LAB `gpu-low-stage`: A LOW STAGE (render/low_stage.hpp) on the software adapter: a 2D yard of
// palette pictures drawn at 320 by 200 and shown enlarged in three windows (four to three, whole
// multiples of a square pixel, whole multiples of a tall one with its columns doubled); its
// pictures moved by runs (loop/picture_run.hpp) at 35 and at 60 ticks a second; and the melt
// (ui/melt.hpp) from the yard by day to the yard by night. Every picture is held byte for byte to
// its CPU twin, and the pictures each run shows are in the digest. Without an adapter the twins
// alone are drawn.
//
// ge:summary Lab: a 2D scene at 320 by 200 enlarged three ways, runs of pictures, the melt
// ge:keywords lab gpu low stage pixel-art enlarge integer-scale aspect picture runs melt ticks
// ge:keywords 320x200 byte-identical twin 2d-game
// ge:skill render ui labs
// ge:test tests/render_low_stage_test.cpp
#include <cstdint>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/low_stage_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/low_stage.hpp"
#include "render/palette_frame.hpp"
#include "render/ui_pass.hpp"
#include "ui/melt.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace ls = ge::lab::low_stage_scene;
namespace ui = ge::ui;
using ge::lab::explosion_scene::sheet_of;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

struct Window {
  const char* name;
  uint32_t w, h;
  gr::StageShape shape;
};
const std::vector<Window>& windows() {
  static const std::vector<Window> all = {
      {"FOUR TO THREE, 800 X 600", 800, 600, {ls::kWidth, ls::kHeight, 1.2, false, false}},
      {"SQUARE, WHOLE TWOS, 800 X 600", 800, 600, {ls::kWidth, ls::kHeight, 1, true, false}},
      {"TALL, 2 BY 2, COLUMNS DOUBLED", 800, 600, {ls::kWidth, ls::kHeight, 1.2, true, true}},
  };
  return all;
}

ui::Melt melt() {
  ui::Melt m;
  m.waits = ui::uneven_waits(5, 160, 16);
  m.falls = {1, 2, 3, 4, 5, 6, 7, 8};
  return m;
}

struct Drawn {
  ge::gpu::PipelineSet pipelines;
  gr::Sprites sprites;
  gr::PaletteFrame frame;
  gr::PaletteSurfaces none;
  gr::LowStage stage;
  gr::UiPass over;
  gr::FrameRecorder rec;
  ge::gpu::Target out;
};

bool make(ge::gpu::Device& d, Drawn& s, const ls::Scene& scene) {
  std::vector<gr::SpriteFrame> frames;
  frames.reserve(scene.pictures.size());
  for (const ge::vfs::HoledPicture& p : scene.pictures) frames.push_back(gr::number_frame(p));
  if (!gr::create_sprites(d, s.pipelines, s.sprites, gr::frame_layout(d), frames)) return false;
  const auto format = wgpu::TextureFormat::RGBA8Unorm;
  gr::create_palette_frame(d, s.pipelines, s.frame, s.sprites, ls::kWidth, ls::kHeight, format);
  gr::set_palettes(d, s.frame, scene.palettes);
  gr::create_low_stage(d, s.pipelines, s.stage, windows()[0].shape, format, format);
  s.stage.border[2] = 0.2f;
  gr::create_ui_pass(d, s.pipelines, s.over, format);
  if (!s.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  s.rec.init(d, "gpu-low-stage.timer", 8);
  s.out = ge::gpu::create_target(d, "gpu-low-stage.final", windows()[0].w, windows()[0].h);
  return true;
}

// The yard at `ticks` in `palette`, `over` laid on it at the stage's own size, in the window.
gl::Picture draw(ge::gpu::Device& d, Drawn& s, const ls::Scene& scene, uint64_t ticks,
                 uint32_t palette, const Window& window, const ui::DrawList* over = nullptr) {
  s.stage.shape = window.shape;
  gr::set_low_stage_window(d, s.stage, window.w, window.h);
  s.rec.begin_frame(d);
  gr::FrameView view;
  gr::PaletteSight sight;
  sight.palette = palette;
  gr::prepare_sprites(d, s.sprites, ls::draws(scene, ticks), view,
                      {static_cast<float>(ls::kWidth), static_cast<float>(ls::kHeight)});
  gr::prepare_palette_frame(d, s.frame, view, sight);
  if (over != nullptr) gr::prepare_ui(d, s.over, *over, ls::kWidth, ls::kHeight);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  gr::encode_palette_frame(s.frame, s.none, s.sprites, s.pipelines, s.rec, e);
  gr::encode_palette_show(s.frame, s.pipelines, s.rec, e, s.stage.view);
  if (over != nullptr) gr::encode_ui(s.over, s.pipelines, s.rec, e, s.stage.view);
  gr::encode_low_stage(s.stage, s.pipelines, s.rec, e, s.out.view);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, s.out);
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

// A stage's picture in a window, pixel by pixel.
gl::Picture enlarged(const std::vector<uint8_t>& stage, const Window& window) {
  gl::Picture out =
      gl::create_picture(static_cast<int>(window.w), static_cast<int>(window.h), {0, 0, 51});
  const gr::StageRect rect = gr::fit_stage(window.shape, window.w, window.h);
  for (uint32_t y = 0; y < window.h; ++y) {
    for (uint32_t x = 0; x < window.w; ++x) {
      uint32_t sx = 0, sy = 0;
      if (!gr::stage_pixel(window.shape, rect, x, y, &sx, &sy)) continue;
      for (size_t k = 0; k < 4; ++k) {
        out.rgba[(size_t{y} * window.w + x) * 4 + k] =
            stage[(size_t{sy} * ls::kWidth + sx) * 4 + k];
      }
    }
  }
  return out;
}

// `old` run down over `next` at `tick`, a strip at a time.
std::vector<uint8_t> melted(const std::vector<uint8_t>& old, std::vector<uint8_t> next,
                            const ui::Melt& m, uint32_t tick) {
  for (uint32_t x = 0; x < ls::kWidth; ++x) {
    const auto drop = static_cast<uint32_t>(ui::melt_drop(m, x / m.strip, tick));
    for (uint32_t y = drop; y < ls::kHeight; ++y) {
      for (size_t k = 0; k < 4; ++k) {
        next[(size_t{y} * ls::kWidth + x) * 4 + k] =
            old[(size_t{y - drop} * ls::kWidth + x) * 4 + k];
      }
    }
  }
  return next;
}

// What one of the lab's pictures is: the scene's tick and palette, the window, the melt's tick.
struct Frame {
  uint64_t ticks = 0;
  uint32_t palette = 0;
  size_t window = 0;
  int melt = -1;  // below 0: none
};

void run(gl::Lab& lab) {
  const ls::Scene scene = ls::yard();
  const ui::Melt m = melt();
  const uint32_t whole = ui::melt_ticks(m);
  lab.metric("melt.ticks", whole, "ticks");
  constexpr uint64_t kTurn = 70;  // the tick the yard turns to night
  const std::vector<uint8_t> day = ls::shown(scene, ls::painted(scene, ls::draws(scene, kTurn)), 0);

  // What each run shows a tenth of a second apart, at 35 and at 60 ticks a second.
  for (const uint32_t rate : {35u, 60u}) {
    for (const uint32_t which : {ls::kWalk, ls::kFlame, ls::kGate}) {
      uint32_t sum = 0;
      for (uint32_t tenth = 0; tenth < 30; ++tenth) {
        const uint32_t ticks = tenth * rate / 10;
        sum = sum * 31 + ge::loop::picture_at(scene.runs, which, ticks).picture;
      }
      lab.metric("run-" + std::to_string(which) + ".at-" + std::to_string(rate), sum % 1000003,
                 "sum");
    }
  }

  auto twin = [&](const Frame& f) {
    std::vector<uint8_t> stage =
        ls::shown(scene, ls::painted(scene, ls::draws(scene, f.ticks)), f.palette);
    if (f.melt >= 0) stage = melted(day, std::move(stage), m, static_cast<uint32_t>(f.melt));
    return enlarged(stage, windows()[f.window]);
  };
  auto device = ge::gpu::create_device({.label = "gpu-low-stage", .validation = 1});
  if (!device && gpu_required()) {
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
  }
  lab.shot(
      {"twin", "THE YARD ON THE CPU", "The twin of the first window.", "a yard with hills", {}},
      twin({40, 0, 0}));
  const std::vector<std::string> ids = {"windows", "runs", "melt"};
  if (!device) {
    placeholders(lab, ids, windows()[0].w, windows()[0].h);
    return;
  }
  Drawn s;
  if (!make(*device, s, scene)) {
    lab.fail("the low stage's pipelines did not build or its pictures did not fit",
             "Read the gpu: lines above. Skill: render.");
    return;
  }
  ui::Image old;
  old.width = static_cast<int>(ls::kWidth);
  old.height = static_cast<int>(ls::kHeight);
  old.rgba = day;
  auto held = [&](const std::string& id, const Frame& f) {
    ui::DrawList list;
    list.begin(old.width, old.height);
    if (f.melt >= 0) {
      ui::draw_melt(list, old, m, f.melt,
                    {0, 0, static_cast<float>(old.width), static_cast<float>(old.height)});
    }
    gl::Picture got = draw(*device, s, scene, f.ticks, f.palette, windows()[f.window],
                           f.melt >= 0 ? &list : nullptr);
    const gl::Picture want = twin(f);
    int off = 0;
    for (size_t i = 0; i < got.rgba.size(); i += 4) {
      bool same = true;
      for (size_t k = 0; k < 4; ++k) same = same && got.rgba[i + k] == want.rgba[i + k];
      off += same ? 0 : 1;
    }
    lab.metric(id + ".pixels-off-the-twin", off, "px", Det::measured);
    if (off != 0) {
      lab.fail(id + ": " + std::to_string(off) + " pixels differ from the CPU twin's",
               "Compare engine/render/low_stage.wgsl with stage_pixel, and draw_melt with "
               "melt_drop. Skill: render.");
    }
    return got;
  };

  std::vector<gl::Picture> pics;
  std::vector<std::string> names;
  for (size_t w = 0; w < windows().size(); ++w) {
    pics.push_back(held("window-" + std::to_string(w), {40, 0, w}));
    names.emplace_back(windows()[w].name);
  }
  lab.shot({"windows",
            "ONE PICTURE OF 320 BY 200 IN THREE WINDOWS",
            "A 2D yard of palette pictures drawn at 320 by 200 and enlarged pixel by pixel.",
            "the first fills its window, taller than the others; the second and third have a blue "
            "border and every pixel alike; the third's pixels twice as wide",
            {{"stage", "320 x 200"}}},
           sheet_of(pics, names, 3), Det::measured);

  pics.clear();
  names.clear();
  for (const uint32_t rate : {35u, 60u}) {
    for (const uint32_t tenth : {2u, 7u, 9u, 12u}) {
      const uint32_t ticks = tenth * rate / 10;
      pics.push_back(
          held("run-" + std::to_string(rate) + "-" + std::to_string(tenth), {ticks, 0, 1}));
      names.push_back(std::to_string(rate) + " A SECOND, TICK " + std::to_string(ticks));
    }
  }
  lab.shot({"runs",
            "PICTURES THAT MOVE IN THE GAME'S TICKS",
            "The yard at the same four moments, its clock at 35 ticks a second and at 60.",
            "the gate rising and then standing open, sooner in the lower row; two torches alike, "
            "the left one not; the walkers stepping",
            {{"rates", "35, 60"}}},
           sheet_of(pics, names, 4), Det::measured);

  pics.clear();
  names.clear();
  for (const uint32_t tick : {0u, 8u, 16u, 24u, 32u, whole}) {
    pics.push_back(held("melt-" + std::to_string(tick), {kTurn, 1, 0, static_cast<int>(tick)}));
    names.push_back("TICK " + std::to_string(tick));
  }
  lab.shot({"melt",
            "THE OLD SCREEN RUNS DOWN OVER THE NEXT",
            "The yard by day gives way to the yard by night in strips two pixels wide, each with a "
            "start of its own.",
            "the first all day, the last all night; between them a ragged edge, the day's picture "
            "moved down whole in each strip",
            {{"ticks", std::to_string(whole)}}},
           sheet_of(pics, names, 3), Det::measured);

  const uint32_t errors = device->errors.load();
  const uint32_t late = device->pipelines_after_load;
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0 || late != 0) {
    lab.fail(std::to_string(errors) + " GPU errors, " + std::to_string(late) +
                 " pipelines made after the load",
             "Read the gpu: lines above. Skill: render.");
  }
}

const gl::LabSpec kSpec{
    "gpu-low-stage",
    gl::LabKind::picture,
    "engine",
    "engine/render/low_stage.hpp",
    "render",
    "Is a small picture enlarged pixel for pixel, does each run show the picture its tick says, "
    "and "
    "does the melt leave what its drops say?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
