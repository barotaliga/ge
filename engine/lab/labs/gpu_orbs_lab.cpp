// LAB `gpu-orbs`: ENERGY BALLS (render/orb.hpp) with the trails they leave, on the explosion
// labs' yard. Named views: every look close by at night and by day; a plasma stream as who fires
// it sees it and from the side; the great ball coming, passing and going. Measured: the pass's GPU
// time for a stream of twenty and for the great ball filling a third of the view. It fails on a
// GPU error or a pipeline made after the load. Without an adapter it notes that, with grey cards.
//
// ge:summary Lab: energy balls in flight: every look, a plasma stream, the great ball, the cost
// ge:keywords lab gpu orbs orb plasma blaster bolt bfg cannon ball stream trail picture cost
// ge:skill render labs
// ge:test tests/render_orb_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "render/orb.hpp"
#include "render/strands.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace es = ge::lab::explosion_scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

struct Shot {
  const char* look = "orb.plasma";
  const char* trail = "strand.plasma";
  double from[3]{}, v[3]{};
  double born = 0;
  uint32_t tint = 0;
};

// The yard's balls and their trails at `now`, laid at 72 frames a second.
void fly(es::Scene& s, const std::vector<Shot>& shots, double now) {
  gr::clear_strands(s.strands);
  s.balls.clear();
  uint32_t seed = 3;
  for (const Shot& f : shots) {
    seed += 7;
    if (now < f.born) continue;
    gr::Orb b;
    b.look = gr::orb_look(f.look);
    b.age_s = static_cast<float>(now - f.born);
    b.seed = seed;
    b.tint = f.tint;
    const double l = std::sqrt(f.v[0] * f.v[0] + f.v[1] * f.v[1] + f.v[2] * f.v[2]);
    for (int k = 0; k < 3; ++k) {
      b.at[k] = f.from[k] + f.v[k] * (now - f.born);
      b.way[k] = static_cast<float>(f.v[k] / l);
    }
    s.balls.push_back(b);
    if (f.trail == nullptr) continue;
    const uint32_t id = gr::begin_strand(s.strands, *gr::strand_look(f.trail), seed);
    for (int i = 0; f.born + i / 72.0 <= now + 1e-9; ++i) {
      const double t = f.born + i / 72.0;
      gr::StrandPoint p;
      p.t_s = t;
      p.tint = f.tint;
      for (int k = 0; k < 3; ++k) p.at[k] = f.from[k] + f.v[k] * (t - f.born);
      gr::lay_strand(s.strands, id, p);
    }
  }
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=480.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "gpu-orbs", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"looks", "stream", "cannon"}, w, h);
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
  const auto take = [&](const std::vector<Shot>& f, const gr::FrameView& v0, double t,
                        std::string label) {
    fly(s, f, t);
    gr::FrameView v = v0;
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

  for (const double sun : {-0.05, 0.6})
    for (const char* n : {"orb.plasma", "orb.bolt", "orb.cannon", "orb.spit", "orb.fire"}) {
      const std::string id = n;
      const double back = id == "orb.cannon" ? 2.2 : 0.8;
      gr::FrameView v = es::eye_at(m, 1.6, 134 - back, 0, sun, 0, 0);
      take({{.look = n,
             .trail = id == "orb.bolt"     ? "strand.bolt"
                      : id == "orb.plasma" ? "strand.plasma"
                      : id == "orb.fire"   ? "strand.fire"
                                           : nullptr,
             .from = {m - 12.4, 1.55, 134},
             .v = {25, 0, 0}}},
           v, 0.5, id.substr(4));
    }
  show("looks", "EVERY BALL", "Each passing close by, at night and by day.",
       "a white heart in a coloured body of crawling veins with arcs past its edge; the bolt long",
       5);

  std::vector<Shot> stream;
  stream.reserve(20);
  for (int k = 0; k < 20; ++k)
    stream.push_back({.from = {m + 0.2, 1.4, 100.6}, .v = {0.6, 0.35, 40}, .born = 0.1 * k * 0.5});
  std::vector<Shot> across;
  across.reserve(20);
  for (int k = 0; k < 20; ++k)
    across.push_back({.from = {m - 12, 1.4, 134}, .v = {40, 0, 0}, .born = 0.05 * k});
  const gr::FrameView eye = es::eye_at(m, 1.6, 100, 0, -0.05, 0, 0);
  take(stream, eye, 0.96, "WHO FIRES IT");
  take(across, es::eye_at(m, 1.6, 130, 0, -0.05, 0, 0), 0.5, "FROM THE SIDE");
  show("stream", "A PLASMA STREAM", "Twenty a second at 40 m/s.",
       "separate balls on one another's fading trails", 2);

  for (const double t : {0.05, 0.3, 0.6, 1.2})
    take({{.look = "orb.cannon",
           .trail = nullptr,
           .from = {m + 0.25, 1.4, 100.9},
           .v = {0, 0, 9.5}}},
         eye, t, fixed(t, 2) + " S");
  show("cannon", "THE GREAT BALL", "Fired straight ahead at 9.5 m/s.",
       "a green sun crossed by bright veins, arcs standing off its edge, turning as it goes", 2);

  const auto cost = [&](const std::vector<Shot>& f, double t) {
    std::vector<double> ms;
    fly(s, f, t);
    gr::FrameView v = eye;
    v.time_s = t;
    for (int k = 0; k < 9; ++k) {
      es::draw(d, s, v, {}, 0);
      for (int i = 0; i < s.rec.stats.count; ++i) {
        const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
        if (p.name == "orbs" && p.gpu_ms == p.gpu_ms) ms.push_back(p.gpu_ms);
      }
    }
    if (ms.empty()) return 0.0;
    std::sort(ms.begin(), ms.end());
    return ms[ms.size() / 2];
  };
  lab.metric("pass.stream", cost(stream, 0.96), "ms", Det::measured);
  lab.metric("pass.cannon",
             cost({{.look = "orb.cannon",
                    .trail = nullptr,
                    .from = {m + 0.1, 1.55, 101.4},
                    .v = {0, 0, 9.5}}},
                  0.1),
             "ms", Det::measured);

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
             "Add it to create_orbs' manifest. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-orbs",
    gl::LabKind::picture,
    "engine",
    "engine/render/orb.hpp",
    "render",
    "Does a ball of plasma read as a live thing with a heart and a skin, and at what cost?",
    {
        {"width", "480", "each view's width, px"},
        {"height", "270", "each view's height, px"},
    },
    "--width=64 --height=36",
    run,
};

GE_LAB(kSpec);

}  // namespace
