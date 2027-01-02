// LAB `gpu-palette`: A PALETTE FRAME (render/palette_frame.hpp) on the software adapter: a hall of
// palette numbers with figures in it, each pixel's number taken through a light table's row by its
// surface's light and its distance, shown in a palette picked each frame. Held BYTE FOR BYTE to a
// twin drawn by rays on the CPU (palette_scene.cpp): the hall, the hall with its far half's light
// turned down and its floor moved on, the whole view in one row, and the palette changed from one
// frame to the next with nothing drawn again. A pixel that stands within 1/512 of a pixel of a
// texel's or a band's edge is counted apart: there the GPU's rounding may pick the neighbour.
// Measured: the frame's GPU time. Without an adapter the twin alone is drawn.
//
// ge:summary Lab: a hall of palette numbers in bands of light, byte for byte with a CPU twin
// ge:keywords lab gpu palette frame numbers light-table colormap bands twin tint palette-swap
// ge:keywords indexed walls floors sprites shadow byte-identical
// ge:skill render labs
// ge:test tests/render_palette_light_test.cpp
#include <cstdint>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/palette_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/palette_frame.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace ps = ge::lab::palette_scene;
using ge::lab::explosion_scene::sheet_of;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

gr::FrameView hall_eye() {
  gr::FrameView v;
  v.eye[0] = 0.313;
  v.eye[1] = 1.427;
  v.eye[2] = 0.871;
  v.heading = -0.0437;
  v.pitch = -0.0613;
  v.fov_y = 0.93;
  return v;
}

struct Drawn {
  ge::gpu::PipelineSet pipelines;
  gr::Sprites sprites;
  gr::PaletteFrame frame;
  gr::PaletteSurfaces faces;
  gr::FrameRecorder rec;
  ge::gpu::Target out;
  double ms = 0;
};

bool make(ge::gpu::Device& d, Drawn& s, const ps::Scene& scene, uint32_t w, uint32_t h) {
  std::vector<gr::SpriteFrame> frames;
  frames.reserve(scene.pictures.size());
  for (const ge::vfs::HoledPicture& p : scene.pictures) frames.push_back(gr::number_frame(p));
  if (!gr::create_sprites(d, s.pipelines, s.sprites, gr::frame_layout(d), frames)) return false;
  gr::set_sprite_colours(d, s.sprites, scene.palettes, scene.tables);
  gr::set_sprite_shadow(d, s.sprites, scene.shadow);
  gr::bind_sprite_targets(d, s.sprites, w, h);
  gr::create_palette_frame(d, s.pipelines, s.frame, s.sprites, w, h,
                           wgpu::TextureFormat::RGBA8Unorm);
  gr::set_palette_light(d, s.frame, scene.light, scene.rules);
  gr::set_palettes(d, s.frame, scene.palettes);
  const std::vector<gr::PaletteVertex> v = ps::vertices(scene);
  gr::create_palette_surfaces(d, s.faces, static_cast<uint32_t>(v.size()),
                              static_cast<uint32_t>(scene.surfaces.size()));
  gr::write_palette_vertices(d, s.faces, 0, v);
  if (!s.pipelines.finish(d)) return false;
  ge::gpu::end_load(d);
  s.rec.init(d, "gpu-palette.timer", 8);
  s.out = ge::gpu::create_target(d, "gpu-palette.final", w, h);
  return true;
}

// The frame drawn and shown; `redraw` false shows the numbers of the frame before.
gl::Picture draw(ge::gpu::Device& d, Drawn& s, const ps::Scene& scene, const gr::FrameView& view,
                 const std::vector<gr::SpriteDraw>& sprites, const gr::PaletteSight& sight,
                 bool redraw = true) {
  s.rec.begin_frame(d);
  gr::write_palette_surfaces(d, s.faces, 0, scene.surfaces);
  gr::prepare_sprites(d, s.sprites, sprites, view, {ps::kStageWidth, ps::kStageHeight});
  gr::prepare_palette_frame(d, s.frame, view, sight);
  wgpu::CommandEncoder e = d.device.CreateCommandEncoder();
  if (redraw) gr::encode_palette_frame(s.frame, s.faces, s.sprites, s.pipelines, s.rec, e);
  gr::encode_palette_show(s.frame, s.pipelines, s.rec, e, s.out.view);
  s.rec.end_frame(e);
  wgpu::CommandBuffer c = e.Finish();
  d.queue.Submit(1, &c);
  s.rec.after_submit(d);
  const ge::gpu::Image img = ge::gpu::read_now(d, s.out);
  s.rec.wait(d);
  if (s.rec.timed) {
    s.ms = 0;
    for (int i = 0; i < s.rec.stats.count; ++i) {
      s.ms += s.rec.stats.passes[static_cast<size_t>(i)].gpu_ms;
    }
  }
  return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
}

struct Kind {
  const char* id;
  const char* title;
  const char* caption;
  const char* look_for;
  gr::PaletteSight sight;
  bool stirred = false;
};

const std::vector<Kind>& kinds() {
  static const std::vector<Kind> all = {
      {"hall",
       "A HALL OF PALETTE NUMBERS IN BANDS OF LIGHT",
       "Walls, floor, ceiling, a grating and figures, each pixel its picture's own number taken "
       "through a light table's row by its surface's light and its distance.",
       "the light falling off in steps; the far half darker from a clean line; lamps at full "
       "light; the far walker seen through the grating; a shadow standing on the right; a lantern "
       "before the eye",
       {}},
      {"stirred",
       "THE SAME HALL, ITS FAR HALF TURNED DOWN",
       "Only the surfaces' own numbers were written again: the far half's light, and the near "
       "floor's picture moved on.",
       "the far half nearly black but for its lamp; the near floor's joints shifted sideways",
       {},
       true},
      {"one-row",
       "THE WHOLE VIEW IN ONE ROW",
       "Every pixel through one row of the light table, whatever its light and distance: greys "
       "turned over.",
       "a picture in greys only, dark where it was bright, no bands and no darker half",
       {ps::kOddRow, 0, 0}},
  };
  return all;
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  const gr::FrameView view = hall_eye();
  ps::Scene scene = ps::hall();
  const std::vector<gr::SpriteDraw> sprites = ps::figures(scene, view);
  std::vector<ps::Twin> twins;
  for (const Kind& k : kinds()) {
    ps::Scene is = scene;
    if (k.stirred) ps::stir(is);
    twins.push_back(ps::twin(is, sprites, view, k.sight, w, h));
    size_t edges = 0;
    for (uint8_t e : twins.back().edge) edges += e;
    lab.metric(std::string(k.id) + ".twin-edges", static_cast<double>(edges), "px");
  }
  auto picture = [&](const std::vector<uint8_t>& numbers, uint32_t palette) {
    return gl::Picture{static_cast<int>(w), static_cast<int>(h),
                       ps::shown(scene, numbers, palette)};
  };
  lab.shot({"twin",
            "THE HALL DRAWN ON THE CPU",
            "The twin the GPU's frame is held to: a ray a pixel.",
            "the same picture as the next",
            {}},
           picture(twins[0].numbers, 0));

  auto device = ge::gpu::create_device({.label = "gpu-palette", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    std::vector<std::string> ids;
    for (const Kind& k : kinds()) ids.emplace_back(k.id);
    ids.emplace_back("palettes");
    placeholders(lab, ids, w, h);
    return;
  }
  Drawn s;
  if (!make(*device, s, scene, w, h)) {
    lab.fail("the palette frame's pipelines did not build or its pictures did not fit",
             "Read the gpu: lines above. Skill: render.");
    return;
  }

  auto hold = [&](const std::string& id, const gl::Picture& got, const ps::Twin& want,
                  uint32_t palette) {
    const std::vector<uint8_t> colours = ps::shown(scene, want.numbers, palette);
    int off = 0, near = 0;
    for (size_t i = 0; i < want.numbers.size(); ++i) {
      bool same = true;
      for (size_t k = 0; k < 4; ++k) same = same && got.rgba[i * 4 + k] == colours[i * 4 + k];
      if (!same) ++(want.edge[i] != 0 ? near : off);
    }
    lab.metric(id + ".pixels-off-the-twin", off, "px", Det::measured);
    lab.metric(id + ".edge-pixels-off-the-twin", near, "px", Det::measured);
    if (off != 0) {
      lab.fail(id + ": " + std::to_string(off) + " pixels differ from the CPU twin's",
               "Compare the shots `twin` and `" + id +
                   "`, then engine/render/wgsl/palette_light.wgsl with palette_light.cpp. "
                   "Skill: render.");
    }
  };
  for (size_t k = 0; k < kinds().size(); ++k) {
    const Kind& kind = kinds()[k];
    ps::Scene is = scene;
    if (kind.stirred) ps::stir(is);
    const gl::Picture got = draw(*device, s, is, view, sprites, kind.sight);
    hold(kind.id, got, twins[k], 0);
    lab.shot({kind.id, kind.title, kind.caption, kind.look_for, {}}, got, Det::measured);
  }
  {
    std::vector<gl::Picture> pics = {draw(*device, s, scene, view, sprites, {})};
    for (uint32_t p = 1; p < ps::kPalettes; ++p) {
      gr::PaletteSight sight;
      sight.palette = p;
      pics.push_back(draw(*device, s, scene, view, sprites, sight, false));
      hold("palette-" + std::to_string(p), pics.back(), twins[0], p);
    }
    lab.shot({"palettes",
              "THE SAME NUMBERS IN FOUR PALETTES",
              "One frame drawn once, then shown three times more with another palette picked.",
              "one picture plain, red, gold and green; nothing else differs",
              {{"palettes", "4"}}},
             sheet_of(pics, {"PLAIN", "RED", "GOLD", "GREEN"}, 2), Det::measured);
  }
  for (int i = 0; i < 3; ++i) draw(*device, s, scene, view, sprites, {});
  lab.metric("frame-gpu-ms", s.ms, "ms", Det::measured);

  const uint32_t errors = device->errors.load();
  const uint32_t late = device->pipelines_after_load;
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0) {
    lab.fail(std::to_string(errors) + " GPU errors while drawing",
             "Read the gpu: lines above. Skill: render.");
  }
  if (late != 0) {
    lab.fail(std::to_string(late) + " pipelines made after the load",
             "Every pipeline belongs in create_palette_frame. Skill: render.");
  }
}

const gl::LabSpec kSpec{
    "gpu-palette",
    gl::LabKind::picture,
    "engine",
    "engine/render/palette_frame.hpp",
    "render",
    "Is a picture of palette numbers drawn through a light table exactly what its rule says, and "
    "does another palette change the whole screen in one frame?",
    {
        {"width", "640", "the frame's width, px"},
        {"height", "400", "the frame's height, px"},
    },
    "--width=320 --height=200",
    run,
};
GE_LAB(kSpec);

}  // namespace
