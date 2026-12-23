// LAB `gpu-globs`: WHAT CREATURES THROW (render/glob.hpp) and what it does where it lands
// (render/splat.hpp), on the explosion labs' yard. Named views: every body close by at night and by
// day; one through a second of its flight; every landing on the wall and on the floor from the
// moment it bursts until it has dried. Measured: the GPU time of six in the air, of a body filling
// a third of the view, and of twelve landings at once. It fails on a GPU error or a pipeline made
// after the load. Without an adapter it notes that, with grey cards.
//
// ge:summary Lab: living projectiles and their landings: every look, the flight, the ageing, cost
// ge:keywords lab gpu globs glob splats splat acid lava flesh void phlegm monster projectile
// ge:keywords landing picture cost
// ge:skill render labs
// ge:test tests/render_glob_test.cpp
#include <algorithm>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "render/glob.hpp"
#include "render/splat.hpp"

namespace {

namespace libm = ge::core::libm;
namespace gl = ge::lab;
namespace gr = ge::render;
namespace es = ge::lab::explosion_scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

constexpr double kNight = -0.05, kDay = 0.6;
constexpr double kMid = es::kMid;

float light_of(double sun) { return sun < 0 ? 0.35f : 0.9f; }

gr::Glob flying(const char* look, double x, double y, double z, float speed, float age, double sun,
                uint32_t seed) {
  gr::Glob g;
  g.look = gr::glob_look(look);
  g.at[0] = x, g.at[1] = y, g.at[2] = z;
  g.speed = speed;
  g.age_s = age;
  g.seed = seed;
  for (float& c : g.light) c = light_of(sun);
  g.toward[0] = -0.4f, g.toward[1] = 0.62f, g.toward[2] = -0.35f;
  return g;
}

// On the wall's face (`y` up it) or on the floor before it.
gr::Splat landed(const char* look, bool wall, double x, double y, double sun, uint32_t seed) {
  gr::Splat s;
  s.look = gr::splat_look(look);
  s.at[0] = x;
  s.seed = seed;
  s.floor_y = 0;
  if (wall) {
    s.at[1] = y, s.at[2] = es::kWallZ - 1 + y / es::kWallH;
    s.normal[1] = 0.2425, s.normal[2] = -0.9701;
    s.way[0] = 0.35, s.way[1] = -0.2, s.way[2] = 0.915;
  } else {
    s.at[2] = y;
    s.way[0] = 0.5, s.way[1] = -0.6, s.way[2] = 0.62;
  }
  for (float& c : s.light) c = light_of(sun);
  s.toward[0] = -0.4f, s.toward[1] = 0.62f, s.toward[2] = -0.35f;
  return s;
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=480.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "gpu-globs", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"bodies", "flight", "wall", "floor", "lamp"}, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  es::Scene s;
  if (!es::make_scene(d, s, w, h, 8)) {
    lab.fail("the scene's pipelines did not build", "Read the gpu: lines above. Skill: gpu.");
    return;
  }
  std::vector<gl::Picture> pics;
  std::vector<std::string> labels;
  const auto take = [&](gr::FrameView v, double t, std::string label) {
    v.time_s = t;
    pics.push_back(es::draw(d, s, v, {}, 0).pic);
    labels.push_back(std::move(label));
  };
  const auto show = [&](const char* id, const char* title, const char* what, const char* look,
                        int cols) {
    lab.shot({id, title, what, look, {}}, es::sheet_of(pics, labels, cols), Det::measured);
    pics.clear();
    labels.clear();
  };

  for (const double sun : {kNight, kDay})
    for (const gr::GlobLook& l : gr::glob_looks()) {
      s.thrown = {flying(l.id.data(), kMid + 0.12, 1.6, 134, 9, 0.62f, sun, 11)};
      take(es::eye_at(kMid, 1.62, 134 - 7.5 * double{l.radius_m}, 0, sun, 0, 0), 1,
           std::string(l.id.substr(5)));
    }
  show("bodies", "EVERY BODY", "Each passing close by, at night and by day.",
       "a body with a lit side, a wet glint and light through its thin parts; drops left behind it",
       static_cast<int>(gr::glob_looks().size()));

  for (const char* n : {"glob.acid", "glob.lava", "glob.void"})
    for (const float t : {0.1f, 0.3f, 0.5f, 0.7f}) {
      s.thrown = {flying(n, kMid - 1.4 + 4.0 * double{t}, 1.5, 134, 6, t, kNight, 5)};
      take(es::eye_at(kMid, 1.6, 132, 0, kNight, 0, 0), 1, fixed(t, 1) + " S");
    }
  show("flight", "IN FLIGHT", "Acid, lava and the dark pod crossing at 6 m/s.",
       "never the same shape twice; the drops hang and fall behind", 4);
  s.thrown.clear();

  for (const bool wall : {true, false}) {
    for (const gr::SplatLook& l : gr::splat_looks())
      for (const double part : {0.0, 0.06, 0.35, 0.8, 1.2}) {
        const double t = part == 0.0 ? 0.09 : part * double{l.wet_s};
        gr::clear_splats(s.splats);
        const double back = 1.3 + 2.4 * double{l.radius_m};
        gr::add_splat(s.splats, wall ? landed(l.id.data(), true, kMid, 1.8, kDay, 9)
                                     : landed(l.id.data(), false, kMid, 134, kDay, 9));
        const gr::FrameView v = wall ? es::eye_at(kMid, 1.7, es::kWallZ - 0.6 - back, 0, kDay, 0, 0)
                                     : es::eye_at(kMid, 1.5, 134 - back * 0.8,
                                                  -libm::atan2(1.5, back * 0.8), kDay, 0, 0);
        take(v, t, std::string(l.id.substr(6)) + " " + fixed(t, 2) + " S");
      }
    if (wall) {
      show("wall", "LANDED ON A WALL", "Each from the moment it bursts until it has dried.",
           "round wet edges that catch the light; drops that run and slow; acid froths and eats",
           5);
    } else {
      show("floor", "LANDED ON THE FLOOR", "The same, looked down on.",
           "fingers thrown the way it came; lava closing under its crust; the dark one drawing in",
           5);
    }
  }

  // A lamp behind the eye, a dark room: every way a film can turn its side to it.
  for (const char* n : {"splat.flesh", "splat.acid", "splat.void"})
    for (const double aside : {-1.6, -0.5, 0.5, 1.6}) {
      gr::clear_splats(s.splats);
      gr::Splat x = landed(n, true, kMid, 1.8, kNight, 9);
      x.light[0] = 1.2f, x.light[1] = 0.8f, x.light[2] = 0.5f;
      x.toward[0] = 0.08f, x.toward[1] = 0.1f, x.toward[2] = -0.63f;
      gr::add_splat(s.splats, x);
      gr::FrameView v = es::eye_at(kMid + aside, 1.7, es::kWallZ - 2.2, 0, kNight, 0, 0);
      v.heading = -libm::atan2(aside, 1.6);
      take(v, 0.7, std::string(n + 6) + " " + fixed(aside, 1) + " M ASIDE");
    }
  show("lamp", "A LAMP BEHIND THE EYE", "Each under a strong lamp in a dark room, from four sides.",
       "small spots of glint, never a whole side of it white", 4);
  gr::clear_splats(s.splats);

  const auto cost = [&](const char* pass, const gr::FrameView& v0, double t) {
    std::vector<double> ms;
    gr::FrameView v = v0;
    v.time_s = t;
    for (int k = 0; k < 9; ++k) {
      es::draw(d, s, v, {}, 0);
      for (int i = 0; i < s.rec.stats.count; ++i) {
        const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
        if (p.name == pass && p.gpu_ms == p.gpu_ms) ms.push_back(p.gpu_ms);
      }
    }
    if (ms.empty()) return 0.0;
    std::sort(ms.begin(), ms.end());
    return ms[ms.size() / 2];
  };
  const gr::FrameView eye = es::eye_at(kMid, 1.6, 130, 0, kNight, 0, 0);
  for (uint32_t k = 0; k < 6; ++k)
    s.thrown.push_back(flying(gr::glob_looks()[k % gr::glob_looks().size()].id.data(),
                              kMid - 2.5 + k, 1.6, 135, 9, 0.6f, kNight, 3 + k));
  lab.metric("pass.six", cost("globs", eye, 1), "ms", Det::measured);
  s.thrown = {flying("glob.lava", kMid, 1.6, 131.2, 9, 0.6f, kNight, 3)};
  lab.metric("pass.near", cost("globs", eye, 1), "ms", Det::measured);
  s.thrown.clear();
  for (uint32_t k = 0; k < 12; ++k)
    gr::add_splat(s.splats, landed(k % 2 == 0 ? "splat.acid" : "splat.flesh", true,
                                   kMid - 3.3 + 0.6 * k, 1.2 + 0.4 * (k % 3), kNight, 20 + k));
  lab.metric("pass.landings", cost("splats.film", eye, 1), "ms", Det::measured);

  const uint32_t errors = device->errors.load();
  const uint32_t late = device->pipelines_after_load;
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0) {
    lab.fail(std::to_string(errors) + " GPU errors while drawing",
             "Read the gpu: lines above (each names its object's label). Skill: render.");
  }
  if (late != 0) {
    lab.fail("a pipeline was made after the load",
             "Add it to create_globs' or create_splats' manifest. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-globs",
    gl::LabKind::picture,
    "engine",
    "engine/render/glob.hpp",
    "render",
    "Does what a creature throws read as a wet or burning body, and as the same stuff on the wall?",
    {
        {"width", "320", "each view's width, px"},
        {"height", "180", "each view's height, px"},
    },
    "--width=64 --height=36",
    run,
};

GE_LAB(kSpec);

}  // namespace
