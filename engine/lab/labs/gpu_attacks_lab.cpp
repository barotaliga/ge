// LAB `gpu-attacks`: A CREATURE'S OWN HANDS, on the explosion labs' yard: the wind-up before it
// strikes (render/gather.hpp), the sheet its blade or claws sweep (render/swipe.hpp), and the
// tongue or the cable it holds another by (render/tether.hpp). Named views: every wind-up a
// quarter, a half, all the way and letting go; every swing as it begins, at its fastest and after;
// every tether as it leaps, holding, and letting go. Measured: the GPU time of four of each. It
// fails on a GPU error or a pipeline made after the load. Without an adapter it notes that, with
// grey cards.
//
// ge:summary Lab: wind-ups, swings and tethers of creatures' attacks: every look and the cost
// ge:keywords lab gpu gathers gather swipes swipe tethers tether wind-up melee claw sword tongue
// ge:keywords cable monster attack picture cost
// ge:skill render labs
// ge:test tests/render_swipe_test.cpp
#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "render/gather.hpp"
#include "render/swipe.hpp"
#include "render/tether.hpp"

namespace {

namespace libm = ge::core::libm;
namespace gl = ge::lab;
namespace gr = ge::render;
namespace es = ge::lab::explosion_scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

constexpr double kNight = -0.05, kDay = 0.6, kMid = es::kMid;

float light_of(double sun) { return sun < 0 ? 0.35f : 0.9f; }

// Two hands a stride apart, a blade standing in a fist, or one point.
gr::Gather charging(const char* look, double x, float age) {
  gr::Gather g;
  g.look = gr::gather_look(look);
  g.age_s = age;
  g.lasts_s = 0.6f;
  g.seed = 5;
  const double wide = g.look->arcs > 0 ? 0.45 : 0;
  g.a[0] = x - wide, g.b[0] = x + wide;
  g.a[1] = 1.6, g.b[1] = g.look->arcs > 0 ? 1.75 : 1.6;
  g.a[2] = g.b[2] = 134;
  if (g.look->climbs > 0) g.a[1] = 1.1, g.b[1] = 2.2, g.b[0] = x + 0.35;
  return g;
}

// A swing from right to left, begun at 0 and done at 0.2 s, laid at 40 frames a second to `t`: over
// the head, or `level` as the one it is meant for sees it, nearly edge on.
void swing(es::Scene& s, const char* look, double x, double t, double sun, uint32_t seed,
           bool level, double spread = 0.16, double lamp = 0) {
  const uint32_t id = gr::begin_swipe(s.swipes, *gr::swipe_look(look), seed);
  const bool claws = gr::swipe_look(look)->lines > 0;
  for (int i = 0; i / 40.0 <= std::min(t, 0.2) + 1e-9; ++i) {
    const double at = i / 40.0;
    const double k = at / 0.2, a = -1.3 + 2.6 * k * k * (3 - 2 * k);
    gr::SwipeNode n;
    n.t_s = at;
    const double way[3] = {-libm::sin(a), level ? 0.55 - 0.8 * k : 0.9 * libm::cos(a),
                           -libm::cos(a) * (level ? 1 : 0.45)};
    const double side[3] = {0.12, 1, 0.1};
    for (int c = 0; c < 3; ++c) {
      const double hand = std::array<double, 3>{x, 1.35, 134.9}[static_cast<size_t>(c)];
      n.root[c] = claws ? hand + 1.0 * way[c] - spread * side[c] : hand + 0.3 * way[c];
      n.tip[c] = claws ? hand + 1.0 * way[c] + spread * side[c] : hand + 1.35 * way[c];
    }
    for (float& c : n.light) c = light_of(sun) + static_cast<float>(lamp);
    gr::lay_swipe(s.swipes, id, n);
  }
}

gr::Tether holding(const char* look, double x, float age, float gone, double sun) {
  gr::Tether t;
  t.look = gr::tether_look(look);
  t.from[0] = x - 1.5, t.from[1] = 1.1, t.from[2] = 134.6;
  t.to[0] = x + 1.6, t.to[1] = 1.7, t.to[2] = 133.6;
  t.age_s = age;
  t.gone_s = gone;
  t.seed = 9;
  for (float& c : t.light) c = light_of(sun);
  t.toward[0] = -0.4f, t.toward[1] = 0.62f, t.toward[2] = -0.35f;
  return t;
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=480.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "gpu-attacks", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"wind-ups", "swings", "claws", "tethers"}, w, h);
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
  const auto take = [&](double back, double sun, double t, std::string label) {
    gr::FrameView v = es::eye_at(kMid, 1.65, 134 - back, 0, sun, t, 0);
    pics.push_back(es::draw(d, s, v, {}, 0).pic);
    labels.push_back(std::move(label));
  };
  const auto show = [&](const char* id, const char* title, const char* what, const char* look,
                        int cols) {
    lab.shot({id, title, what, look, {}}, es::sheet_of(pics, labels, cols), Det::measured);
    pics.clear();
    labels.clear();
  };

  for (const gr::GatherLook& l : gr::gather_looks())
    for (const float t : {0.15f, 0.35f, 0.58f, 0.63f}) {
      s.charging = {charging(l.id.data(), kMid, t)};
      take(2.2, kNight, 1, std::string(l.id.substr(7)) + " " + fixed(t, 2) + " S");
    }
  show("wind-ups", "THE WIND-UP", "Each over 0.6 s, then letting go.",
       "motes winding in, faster and thicker; the light swelling; arcs between the hands", 4);
  s.charging.clear();

  for (const double sun : {kNight, kDay})
    for (const gr::SwipeLook& l : gr::swipe_looks())
      for (const double t : {0.075, 0.125, 0.175, 0.24}) {
        gr::clear_swipes(s.swipes);
        swing(s, l.id.data(), kMid, t, sun, 3, sun > 0);
        take(2.6, sun, t, std::string(l.id.substr(6)) + " " + fixed(t, 3) + " S");
      }
  show("swings", "THE SWING", "Over the head at night, then level by day: a fifth of a second.",
       "one unbroken arc, streaks along it, a bright edge; claws as separate lines", 4);
  for (const double spread : {0.16, 0.38})
    for (const double t : {0.1, 0.15, 0.2, 0.28}) {
      gr::clear_swipes(s.swipes);
      swing(s, "swipe.claws", kMid, t, kNight, 3, true, spread, 0.35);
      take(1.1, kNight, t, (spread > 0.2 ? "BIG " : "SMALL ") + fixed(t, 2) + " S");
    }
  show("claws", "CLAWS CLOSE BY", "A fiend's hand and a shambler's, under a lamp.",
       "each claw a blur as wide as itself, drawn out to nothing behind; no white thread", 4);
  gr::clear_swipes(s.swipes);

  for (const gr::TetherLook& l : gr::tether_looks())
    for (const float t : {0.05f, 0.14f, 0.8f, 1.0f, 1.08f}) {
      s.held = {holding(l.id.data(), kMid, t, std::max(t - 1.0f, 0.0f), kDay)};
      take(2.4, kDay, 1, std::string(l.id.substr(7)) + " " + fixed(t, 2) + " S");
    }
  show("tethers", "THE HOLD", "Leaping out, holding, and from 1 s letting go.",
       "a round lit tube, a wave running down it as it leaps, swellings or light passing through",
       5);
  s.held.clear();

  const auto cost = [&](const char* pass, double t) {
    std::vector<double> ms;
    const gr::FrameView v = es::eye_at(kMid, 1.65, 131.4, 0, kNight, t, 0);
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
  for (uint32_t k = 0; k < 4; ++k) {
    s.charging.push_back(charging("gather.storm", kMid - 1.5 + k, 0.5f));
    s.held.push_back(holding("tether.tongue", kMid - 0.3 + 0.2 * k, 0.8f, 0, kNight));
    swing(s, "swipe.blade", kMid - 1.5 + k, 0.15, kNight, k, false);
  }
  lab.metric("pass.gathers", cost("gathers", 0.15), "ms", Det::measured);
  lab.metric("pass.swipes", cost("swipes", 0.15), "ms", Det::measured);
  lab.metric("pass.tethers", cost("tethers", 0.15), "ms", Det::measured);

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
             "Add it to the pass's create function. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-attacks",
    gl::LabKind::picture,
    "engine",
    "engine/render/gather.hpp",
    "render",
    "Can a creature's attack be read before it comes, and does its blade cut the air?",
    {
        {"width", "320", "each view's width, px"},
        {"height", "180", "each view's height, px"},
    },
    "--width=64 --height=36",
    run,
};

GE_LAB(kSpec);

}  // namespace
