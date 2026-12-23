// LAB `gpu-glows`: LAMP GLOWS (render/glows.hpp) on the software adapter. A street at the bottom
// of a moonless night: four pairs of lamps running away from the eye, a wall across half of it and
// a figure that walks. Shots: the street without its glows and with them; the eye stepped behind
// the wall; the figure before the nearest lamp; a lamp's glow every twentieth of a second as the
// figure crosses it; the far lamps through a scope, where the lamps grow and their glows do not;
// and a searchlight turned past the eye. The walls and the figure that hide a lamp are the same
// boxes the picture draws. It holds each lamp to being seen or hidden as staged, a hidden lamp's
// glow to adding nothing, and measures a frame of 1000 lamps on the CPU.
//
// ge:summary Lab: lamp glows in a night street: seen, behind a wall, behind a body, scoped, a beam
// ge:keywords lab gpu glow lamp street night occlusion wall body fade filmstrip scope searchlight
// ge:keywords beam budget cost
// ge:skill render labs
// ge:test tests/render_glows_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/lit_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "lab/raster.hpp"
#include "render/glows.hpp"
#include "render/lights.hpp"
#include "render/sprite_shapes.hpp"
#include "render/sprites.hpp"
#include "render/surface.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace ls = ge::lab::lit_scene;
namespace libm = ge::core::libm;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::paste;
using ge::lab::water_scene::placeholders;
using gl::Det;
using ls::at;
using ls::kCx;
using ls::kCz;

constexpr double kAspect = 16.0 / 9;
constexpr uint32_t kTexels = 128;
constexpr float kBrightness = 1.2f;  // of the scene's white, in a glow's middle

enum Mat : uint8_t { kStone, kIron, kCoat, kSkin, kWarmBulb, kColdBulb };

std::vector<gr::Surface> surfaces() {
  const float stone[3] = {0.32f, 0.30f, 0.27f}, iron[3] = {0.4f, 0.4f, 0.4f};
  const float coat[3] = {0.10f, 0.12f, 0.16f}, skin[3] = {0.55f, 0.38f, 0.29f};
  const float warm[3] = {1.0f, 0.76f, 0.45f}, cold[3] = {0.75f, 0.88f, 1.0f};
  return {gr::stone_surface(stone), gr::metal_surface(iron, 0.5f), gr::matte_surface(coat),
          gr::matte_surface(skin),  gr::lamp_surface(warm, 4e3f),  gr::lamp_surface(cold, 8e3f)};
}

// ── The street ──

constexpr double kLampY = 3.4, kSide = 3.2;
constexpr double kRows[4] = {7, 13, 21, 32};
constexpr uint64_t kSearch = 100;  // the searchlight's key

std::vector<gr::Glow> street_lamps() {
  std::vector<gr::Glow> v;
  for (int row = 0; row < 4; ++row) {
    for (int side = -1; side <= 1; side += 2) {
      gr::Glow g;
      g.key = v.size() + 1;  // odd on the left, even on the right, near to far
      g.position[0] = kCx + side * kSide;
      g.position[1] = kLampY;
      g.position[2] = kCz + kRows[row];
      const float warm[3] = {1.0f, 0.72f, 0.40f}, cold[3] = {0.70f, 0.85f, 1.0f};
      for (int c = 0; c < 3; ++c) g.colour[c] = row == 2 ? cold[c] : warm[c];
      v.push_back(g);
    }
  }
  return v;
}

// The wall on the street's left, from the eye's side to past the second lamp.
constexpr gr::GlowBody kWall{{kCx - 3.9, 2.2, kCz + 3.2}, {2.7, 2.2, 0.2}};

std::vector<gr::Instance> street() {
  std::vector<gr::Instance> v;
  v.push_back(at(kCx, 0, kCz + 40, 24, 7, 1, 0, kStone));  // the street's end
  v.push_back(at(kCx - 6.6, 0, kCz + 22, 1, 6, 36, 0, kStone));
  v.push_back(at(kCx + 6.6, 0, kCz + 22, 1, 6, 36, 0, kStone));
  v.push_back(at(kWall.middle[0], 0, kWall.middle[2], static_cast<float>(2 * kWall.half[0]),
                 static_cast<float>(2 * kWall.half[1]), static_cast<float>(2 * kWall.half[2]), 0,
                 kStone));
  for (const gr::Glow& g : street_lamps()) {
    v.push_back(at(g.position[0], 0, g.position[2], 0.12f, static_cast<float>(kLampY - 0.12), 0.12f,
                   2, kIron));
  }
  return v;
}

std::vector<gr::Instance> bulbs() {
  std::vector<gr::Instance> v;
  int i = 0;
  for (const gr::Glow& g : street_lamps()) {
    v.push_back(at(g.position[0], g.position[1], g.position[2], 0.12f, 0.12f, 0.12f, 1,
                   i++ / 2 == 2 ? kColdBulb : kWarmBulb));
  }
  return v;
}

// A figure standing at (x, z), and the box that stands for it.
void add_figure(std::vector<gr::Instance>& v, double x, double z) {
  for (int side = -1; side <= 1; side += 2) {
    v.push_back(at(x + side * 0.11, 0, z, 0.17f, 0.85f, 0.19f, 2, kCoat));
    v.push_back(at(x + side * 0.29, 0.8, z, 0.12f, 0.65f, 0.13f, 2, kCoat));
  }
  v.push_back(at(x, 0.8, z, 0.46f, 0.70f, 0.28f, 2, kCoat));
  v.push_back(at(x, 1.65, z, 0.12f, 0.16f, 0.13f, 1, kSkin));
}
gr::GlowBody figure_box(double x, double z) { return {{x, 0.9, z}, {0.4, 0.9, 0.4}}; }

bool street_clear(const void*, const double eye[3], const double lamp[3]) {
  return !gr::glow_body_hides(kWall, eye, lamp);
}

gr::FrameView look(double x, double y, double z, double heading, double pitch, double fov = 1.0) {
  gr::FrameView v = ls::view_at(kCx + x, y, kCz + z, heading, pitch, true, 1.0);
  v.fov_y = fov;
  v.lamp_lux = 6;  // an eye a little less open than the street asks for
  return v;
}

constexpr double kBodyX = kCx + 1.45, kBodyZ = kCz + 2.3;
constexpr double kNoBody[2] = {kCx, kCz - 60};  // far behind the eye

// ── What the staging must give, with no picture: which lamps show ──

struct Case {
  const char* id;
  gr::FrameView view;
  std::vector<gr::GlowBody> bodies;
  uint32_t seen;  // a bit a lamp, the nearest left one lowest
};

std::vector<Case> cases() {
  std::vector<Case> v;
  v.push_back({"street", look(1.2, 1.7, 0, 0, 0.09), {}, 0xFF});
  v.push_back({"wall", look(-2.6, 1.7, 0, 0.12, 0.09), {}, 0x02});
  // The figure stands where the lines to the three far lamps on the right run through its box.
  v.push_back({"body", look(1.2, 1.3, 0, 0, 0.09), {figure_box(kBodyX, kBodyZ)}, 0x57});
  return v;
}

uint32_t seen_bits(const gr::Glows& g) {
  uint32_t bits = 0;
  for (const gr::KnownGlow& k : g.known) {
    if (k.seen && k.lamp.key <= 8) bits |= 1u << (k.lamp.key - 1);
  }
  return bits;
}

gr::Glows settled(const Case& c, std::span<const gr::Glow> lamps) {
  gr::Glows g;
  gr::reset_glows(g);
  gr::update_glows(g, {c.view, kAspect, 1}, {}, {nullptr, street_clear, c.bodies}, lamps);
  return g;
}

std::string count_text(uint32_t bits) {
  int n = 0;
  for (; bits != 0; bits &= bits - 1) ++n;
  return std::to_string(n) + " of 8 lamps seen";
}

double mean_luma(const gl::Picture& p) {
  double sum = 0;
  for (size_t i = 0; i < p.rgba.size(); i += 4) {
    sum += 0.2126 * p.rgba[i] + 0.7152 * p.rgba[i + 1] + 0.0722 * p.rgba[i + 2];
  }
  return sum / (static_cast<double>(p.rgba.size()) / 4);
}

// The cost of a frame of 1000 lamps in view, on the CPU.
void cost(gl::Lab& lab) {
  std::vector<gr::Glow> many;
  for (uint64_t i = 0; i < 1000; ++i) {
    gr::Glow g;
    g.key = i * 7919 % 1009;
    g.position[0] = kCx + static_cast<double>(i % 20) * 0.5 - 5;
    g.position[1] = 1 + static_cast<double>(i / 20 % 5);
    g.position[2] = kCz + 10 + static_cast<double>(i / 100) * 2;
    many.push_back(g);
  }
  gr::Glows g;
  gr::reset_glows(g);
  const gr::FrameView v = look(0, 1.7, 0, 0, 0.09);
  constexpr int kFrames = 100;
  const auto t0 = std::chrono::steady_clock::now();
  for (int f = 0; f < kFrames; ++f) {
    gr::update_glows(g, {v, kAspect, f / 60.0}, {}, {nullptr, street_clear, {}}, many);
  }
  const std::chrono::duration<double, std::micro> took = std::chrono::steady_clock::now() - t0;
  lab.metric("thousand.lines", g.lines, "count");
  lab.metric("thousand.cost", took.count() / kFrames, "us", Det::measured);
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const uint32_t h = w * 9 / 16;
  const std::vector<gr::Glow> lamps = street_lamps();
  const std::vector<Case> staged = cases();
  for (const Case& c : staged) {
    const gr::Glows g = settled(c, lamps);
    const uint32_t bits = seen_bits(g);
    lab.metric(std::string(c.id) + ".seen", bits, "lamps, a bit each");
    if (bits != c.seen) {
      lab.fail(std::string(c.id) + ": lamps " + std::to_string(bits) + " are seen, not " +
                   std::to_string(c.seen) + " (a bit a lamp)",
               "Run tests/render_glows_test.cpp: the box test or the cone moved. Skill: render.");
    }
  }
  cost(lab);

  const std::vector<std::string> ids = {"street-off", "street", "wall", "body",
                                        "fade",       "scope",  "beam"};
  auto device = ge::gpu::create_device({.label = "gpu-glows", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, ids, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  ls::Scene s;
  gr::Sprites sprites;
  const std::vector<gr::SpriteFrame> frames = {gr::flare_frame(kTexels)};
  const std::vector<gr::Surface> surf = surfaces();
  if (!ls::make_scene(
          d, s, surf, street(), w, h, "gpu-glows",
          [&] { return gr::create_sprites(d, s.pipelines, sprites, s.layout, frames); }, 0,
          bulbs())) {
    lab.fail("the scene's pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }
  s.last = [&](wgpu::CommandEncoder& e) {
    gr::encode_sprites(sprites, s.pipelines, s.rec, e, s.targets, s.frame);
  };
  std::vector<gr::LocalLight> lights;
  for (const gr::Glow& g : lamps) {
    gr::LocalLight l;
    for (int k = 0; k < 3; ++k) {
      l.position[k] = g.position[k];
      l.colour[k] = g.colour[k];
    }
    l.candela = 60;
    l.range_m = 12;
    lights.push_back(l);
  }
  // And one behind the eye with no glow of its own, so the wall's near side and the figure show.
  gr::LocalLight fill;
  fill.position[0] = kCx;
  fill.position[1] = 3;
  fill.position[2] = kCz - 3;
  fill.candela = 40;
  fill.range_m = 14;
  lights.push_back(fill);
  // One frame: the street, a figure in it or none, and the glows as they stand.
  std::vector<gr::SpriteDraw> draws;
  auto shoot = [&](const gr::FrameView& v, const gr::Glows* g, const double* figure) {
    std::vector<gr::Instance> props = street();
    if (!figure) figure = kNoBody;
    add_figure(props, figure[0], figure[1]);
    gr::set_instances(d, s.props, 0, props);
    draws.clear();
    if (g) gr::glow_sprites(*g, {v, kAspect}, {0, kTexels, kBrightness}, draws);
    gr::prepare_sprites(d, sprites, draws, v);
    return ls::draw(d, s, v, lights);
  };

  // The street, the wall and the body: the glows that show, as staged.
  const double chest[2] = {kBodyX, kBodyZ};
  const gl::Picture off = shoot(staged[0].view, nullptr, nullptr);
  lab.shot({"street-off",
            "A STREET'S LAMPS WITH NO GLOW",
            "Four pairs of lamps 7, 13, 21 and 32 m away at night, their bulbs and their light on "
            "the ground drawn, their glows left out.",
            "small bright bulbs on their posts, pools of light under them, nothing round them",
            {}},
           off, Det::measured);
  const gr::Glows open = settled(staged[0], lamps);
  const gl::Picture on = shoot(staged[0].view, &open, nullptr);
  lab.shot(
      {"street",
       "THE SAME STREET, EACH LAMP GLOWING",
       "The same frame with the glows (render/glows.hpp): " + count_text(seen_bits(open)) + ".",
       "a soft round glow in each visible lamp's colour, the far ones smaller but not in "
       "proportion to their distance",
       {}},
      on, Det::measured);
  lab.metric("street.mean-gain", mean_luma(on) - mean_luma(off), "levels", Det::measured);
  if (mean_luma(on) <= mean_luma(off) + 0.2) {
    lab.fail("the glows did not brighten the street",
             "Check glow_sprites and the sprites pass's on-top draw. Skill: render.");
  }
  const gr::Glows walled = settled(staged[1], lamps);
  lab.shot({"wall",
            "THE EYE STEPPED BEHIND THE WALL",
            "The eye 3.8 m to the left, the wall 3 m ahead of it: " +
                count_text(seen_bits(walled)) + ".",
            "no glow anywhere on the wall, though seven lamps stand behind it. The one past "
            "its right end glows whole",
            {}},
           shoot(staged[1].view, &walled, nullptr), Det::measured);
  const gr::Glows blocked = settled(staged[2], lamps);
  lab.shot({"body",
            "A FIGURE BEFORE THE LAMPS",
            "A figure 2.3 m ahead, its box 0.8 m wide and 1.8 m high: " +
                count_text(seen_bits(blocked)) + ".",
            "no glow shining through the figure's head or chest, where the three far lamps on "
            "the right stand. The other five glow as before",
            {}},
           shoot(staged[2].view, &blocked, chest), Det::measured);

  // A figure walks across the way to the nearest right lamp of the second pair.
  {
    gl::Picture sheet =
        gl::create_picture(static_cast<int>(w) * 2, static_cast<int>(h) * 2, {0, 0, 0});
    gr::Glows g;
    gr::reset_glows(g);
    const gr::FrameView v = look(1.2, 0.9, 0, 0.15, 0.16, 0.5);
    std::string strengths;
    int cell = 0;
    for (int f = 0; f < 22; ++f) {
      const double x = kCx + 0.55 + 0.11 * f, z = kCz + 3.6;
      const gr::GlowBody box = figure_box(x, z);
      gr::update_glows(g, {v, kAspect, 1 + f * 0.05}, {}, {nullptr, street_clear, {&box, 1}},
                       lamps);
      if (f != 6 && f != 11 && f != 14 && f != 21) continue;
      const double figure[2] = {x, z};
      paste(sheet, shoot(v, &g, figure), (cell % 2) * static_cast<int>(w),
            (cell / 2) * static_cast<int>(h));
      ++cell;
      strengths += (strengths.empty() ? "" : ", ") + fixed(g.known[3].strength, 2);
    }
    lab.shot(
        {"fade",
         "THE GLOWS AS A FIGURE CROSSES",
         "A figure walks left to right before the lamps, 0.3, 0.55, 0.7 and 1.05 s in (left to "
         "right, top to bottom). The second right lamp's glow stands at " +
             strengths + " of its whole.",
         "a glow dimming as the figure's head meets its lamp and coming back once it has "
         "passed. No glow is cut by the figure's outline",
         {}},
        sheet, Det::measured);
  }

  // A scope: the picture's middle fifth.
  {
    const gr::FrameView v = look(1.2, 1.7, 0, 0.06, 0.05, 0.2);
    const Case c{"scope", v, {}, 0};
    const gr::Glows g = settled(c, lamps);
    lab.shot({"scope",
              "THE FAR LAMPS THROUGH A SCOPE",
              "The same street with a view of 11 degrees instead of 57: the lamps five times as "
              "large.",
              "the posts and bulbs large, each glow about the share of the picture it had without "
              "the scope",
              {}},
             shoot(v, &g, nullptr), Det::measured);
  }

  // A searchlight turned past the eye: 0, 8, 16 and 24 degrees off.
  {
    gl::Picture sheet =
        gl::create_picture(static_cast<int>(w) * 2, static_cast<int>(h) * 2, {0, 0, 0});
    const gr::FrameView v = look(1.2, 1.7, 0, 0, 0.09);
    for (int i = 0; i < 4; ++i) {
      gr::Glow g;
      g.key = kSearch;
      g.position[0] = kCx + 1.2;
      g.position[1] = 3.2;
      g.position[2] = kCz + 18;
      g.size = 4;
      const double off_axis = i * 8 * 0.017453292519943295;
      g.beam[0] = static_cast<float>(libm::sin(off_axis));
      g.beam[2] = static_cast<float>(-libm::cos(off_axis));
      g.beam_rad = 0.5f;
      const Case c{"beam", v, {}, 0};
      const gr::Glows one = settled(c, {&g, 1});
      paste(sheet, shoot(v, &one, nullptr), (i % 2) * static_cast<int>(w),
            (i / 2) * static_cast<int>(h));
    }
    lab.shot({"beam",
              "A SEARCHLIGHT TURNED PAST THE EYE",
              "A light 18 m off that shines one way, its beam 0, 8, 16 and 24 degrees off the eye "
              "(left to right, top to bottom). Its glare is gone at 29 degrees.",
              "a great glare at first, smaller in each picture",
              {}},
             sheet, Det::measured);
  }
  lab.metric("gpu-errors", static_cast<double>(d.errors.load()), "count");
  lab.metric("pipelines-after-load", static_cast<double>(d.pipelines_after_load), "count");
  if (d.errors.load() != 0 || d.pipelines_after_load != 0) {
    lab.fail("GPU errors, or a pipeline made after the load",
             "Read the gpu: lines above. "
             "Skill: gpu.");
  }
}

const gl::LabSpec kSpec{
    "gpu-glows",
    gl::LabKind::picture,
    "engine",
    "engine/render/glows.hpp",
    "render",
    "Does each lamp in view glow, whole over the picture, and does its glow go as a wall or a body "
    "comes between it and the eye?",
    {{"width", "640", "a view's width, px (16:9)"}},
    "--width=192",
    run};
GE_LAB(kSpec);

}  // namespace
