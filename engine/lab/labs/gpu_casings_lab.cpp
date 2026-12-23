// LAB `gpu-casings`: SPENT CASES (render/casing.hpp) on the explosion labs' yard. Named views:
// every look lying close by; one case and one hull followed down to where they lie, at seven
// moments; a burst's brass seen from the shooter's eye; what a hundred leave on the floor.
// Measured: the pass's GPU time with a hundred lying in view, and the CPU's to solve one throw. It
// fails on a GPU error or a pipeline made after the load. Without an adapter: grey cards.
//
// ge:summary Lab: spent cases close up, one's flight by moments, a burst's brass, a hundred lying
// ge:keywords lab gpu casings casing brass shell hull shotgun eject bounce rest picture cost
// ge:skill render labs
// ge:test tests/render_casing_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "render/casings.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace es = ge::lab::explosion_scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

// The yard as a case meets it: its floor at y 0 and its wall, leaning a little.
bool yard(void* /*world*/, const double from[3], const double to[3], gr::CasingTouch& touch) {
  double best = 2;
  if (from[1] > 0 && to[1] <= 0) {
    best = from[1] / (from[1] - to[1]);
    touch.normal[0] = touch.normal[2] = 0;
    touch.normal[1] = 1;
    touch.face = 1;
  }
  const auto wall = [](const double p[3]) { return 139 + p[1] / es::kWallH - p[2]; };
  const double a = wall(from), b = wall(to);
  if (a > 0 && b <= 0 && a / (a - b) < best) {
    best = a / (a - b);
    const double n = std::sqrt(1 + es::kWallH * es::kWallH);
    touch.normal[0] = 0;
    touch.normal[1] = 1 / n;
    touch.normal[2] = -es::kWallH / n;
    touch.face = 2;
  }
  if (best > 1) return false;
  for (int k = 0; k < 3; ++k) touch.at[k] = from[k] + (to[k] - from[k]) * best;
  return true;
}

gr::CasingThrow throw_of(const char* look, double x, double y, double z, double born_s,
                         uint32_t seed) {
  ge::core::Rng rng = ge::core::make_rng(seed * 7919 + 1);
  const auto dealt = [&](double lo, double hi) { return ge::core::range(rng, lo, hi); };
  gr::CasingThrow t;
  t.look = gr::casing_look(look);
  t.at[0] = x;
  t.at[1] = y;
  t.at[2] = z;
  t.vel[0] = dealt(1.6, 2.6);
  t.vel[1] = dealt(1.2, 2.2);
  t.vel[2] = dealt(-0.6, 0.2);
  t.way[0] = 0.2;
  t.way[2] = 1;
  t.spin[0] = dealt(-6, 6);
  t.spin[1] = dealt(-32, -14);
  t.spin[2] = dealt(-6, 6);
  t.born_s = born_s;
  t.life_s = 30;
  t.seed = seed;
  for (float& lit : t.light) lit = 1.6f;
  t.toward[0] = -0.3;
  t.toward[1] = 0.6;
  t.toward[2] = -0.35;
  return t;
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=400.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "gpu-casings", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"looks", "fall", "burst"}, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  es::Scene s;
  if (!es::make_scene(d, s, w, h, 8)) {
    lab.fail("the scene's pipelines did not build", "Read the gpu: lines above. Skill: gpu.");
    return;
  }
  const double m = es::kMid;
  std::vector<gl::Picture> pics;
  std::vector<std::string> labels;
  const auto take = [&](const std::vector<gr::CasingThrow>& all, gr::FrameView v, double t,
                        std::string label) {
    gr::clear_casings(s.casings);
    for (const gr::CasingThrow& c : all)
      if (c.born_s <= t) gr::add_casing(s.casings, c, yard, nullptr);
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

  for (const gr::CasingLook& l : gr::casing_looks()) {
    const std::string id(l.id);
    gr::CasingThrow t = throw_of(id.c_str(), m - 0.05, 0.03, 134, 0, 5);
    t.vel[0] = 0.2;
    t.vel[1] = 0;
    t.vel[2] = 0;
    t.way[0] = 1;
    t.way[2] = 0.35;
    const gr::CasingFlight f = gr::fly_casing(t, yard, nullptr);
    double at[3], way[3];
    gr::casing_at(f.record, 3, at, way);
    gr::FrameView v = es::eye_at(at[0], at[1] + 0.11, at[2] - 0.2, -0.48, 0.6, 0, 0);
    v.fov_y = 0.42;
    v.near_m = 0.02;
    take({t}, v, 3, id.substr(5));
  }
  show("looks", "EVERY CASE", "Each lying on the floor, from 23 cm.",
       "turned brass with a rim, a groove and a shoulder; the hull red over a brass base; a shade "
       "tight under each",
       3);

  for (const char* n : {"case.rifle", "case.shell"}) {
    gr::CasingThrow t = throw_of(n, m - 0.75, 0.7, 134, 0, 3);
    t.scale = 1.6f;
    for (const double at : {0.03, 0.15, 0.4, 0.62, 0.8, 1.1, 2.5}) {
      gr::FrameView v = es::eye_at(m + 0.05, 0.75, 132.3, -0.25, 0.6, 0, 0);
      v.fov_y = 0.8;
      take({t}, v, at, std::string(n + 5) + " " + fixed(at, 2) + " S");
    }
  }
  show("fall", "ONE FALL", "A rifle's case and a shotgun's hull, 1.6 times life, from 1.8 m.",
       "it tumbles, hits the floor, hops lower each time, slides and lies flat; its shade closes "
       "in as it lands",
       7);

  std::vector<gr::CasingThrow> burst;
  for (uint32_t k = 0; k < 100; ++k) {
    burst.push_back(throw_of(k % 3 == 2 ? "case.shell" : "case.rifle", m + 0.15, 1.35, 100.35,
                             0.08 * k, 100 + k));
    burst.back().vel[2] += 1.4;
    burst.back().scale = 1.6f;
  }
  const gr::FrameView eye = es::eye_at(m, 1.6, 100, -0.32, 0.6, 0, 0);
  take(burst, eye, 1.0, "IN THE BURST");
  gr::FrameView down = es::eye_at(m + 1.5, 1.3, 100.2, -0.75, 0.6, 0, 0);
  take(burst, down, 10, "AFTER IT");
  show("burst", "A BURST'S BRASS", "A hundred cases at twelve a second, from the shooter's eye.",
       "separate glinting cases in the air, no two alike; a scatter of them lying about", 2);

  std::vector<double> ms;
  for (int k = 0; k < 9; ++k) {
    down.time_s = 10;
    es::draw(d, s, down, {}, 0);
    for (int i = 0; i < s.rec.stats.count; ++i) {
      const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
      if (p.name == "casings" && p.gpu_ms == p.gpu_ms) ms.push_back(p.gpu_ms);
    }
  }
  std::sort(ms.begin(), ms.end());
  lab.metric("pass.hundred", ms.empty() ? 0.0 : ms[ms.size() / 2], "ms", Det::measured);
  const auto t0 = std::chrono::steady_clock::now();
  uint64_t heard = 0;
  for (int k = 0; k < 20; ++k)
    for (const gr::CasingThrow& t : burst) heard += gr::fly_casing(t, yard, nullptr).landing_count;
  const std::chrono::duration<double, std::micro> took = std::chrono::steady_clock::now() - t0;
  lab.metric("cpu.throw", took.count() / (20.0 * static_cast<double>(burst.size())), "us",
             Det::measured);
  lab.metric("landings", static_cast<double>(heard) / 2000, "each", Det::measured);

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
             "Add it to create_casings' manifest. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-casings",
    gl::LabKind::picture,
    "engine",
    "engine/render/casing.hpp",
    "render",
    "Does a spent case fall, hop and lie like brass, and what do a hundred cost?",
    {
        {"width", "400", "each view's width, px"},
        {"height", "300", "each view's height, px"},
    },
    "--width=64 --height=48",
    run,
};

GE_LAB(kSpec);

}  // namespace
