// LAB `gpu-globes`: A BLAST UNDER WATER (render/gas_globe.hpp) on the software adapter, over the
// explosion labs' yard at dusk. One view, twelve moments of one blast in front of a wall: the flash
// inside the globe, the two beats, the tear, the bubbles rising to a surface 2.4 m up. Measured:
// the pass with sixteen globes about. It fails on a GPU error or a pipeline made after the load.
// Without an adapter it notes that, with a grey card.
//
// ge:summary Lab: a blast under water: the gas globe's flash, its beats, its bubbles, its cost
// ge:keywords lab gpu gas globe underwater explosion bubble bubbles blast picture cost
// ge:skill render labs
// ge:test tests/render_gas_globe_test.cpp
#include <algorithm>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "render/gas_globe.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace es = ge::lab::explosion_scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

gr::GasGlobe blast(double x, double z, uint32_t seed, double born_s) {
  gr::GasGlobe g;
  g.at[0] = x;
  g.at[1] = 0.8;
  g.at[2] = z;
  g.surface_y = 2.4;
  g.seed = seed;
  g.born_s = born_s;
  for (float& c : g.light) c = 0.8f;
  return g;
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=400.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "gpu-globes", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(lab, {"life"}, w, h);
    return;
  }
  ge::gpu::Device& d = *device;
  es::Scene s;
  if (!es::make_scene(d, s, w, h, 8)) {
    lab.fail("the scene's pipelines did not build", "Read the gpu: lines above. Skill: gpu.");
    return;
  }
  gr::FrameView v = es::eye_at(es::kMid, 1.1, 134, 0.02, -0.02, 0, 0);
  std::vector<gl::Picture> pics;
  std::vector<std::string> labels;
  for (const double t : {0.012, 0.04, 0.09, 0.15, 0.19, 0.24, 0.31, 0.4, 0.55, 0.8, 1.2, 2.0}) {
    gr::clear_globes(s.globes);
    gr::add_globe(s.globes, blast(es::kMid, 137.4, 5, 0));
    v.time_s = t;
    pics.push_back(es::draw(d, s, v, {}, 0).pic);
    labels.push_back(fixed(t, 3) + " S");
  }
  lab.shot({"life",
            "A BLAST UNDER WATER",
            "One rocket's gas globe, 80 cm at its widest, 3.4 m off, at twelve moments.",
            "white fire inside a bright-rimmed globe, crushed small at 0.19 s with a blue spark, "
            "swelling again, then a few big bubbles wobbling up and gone at the surface",
            {}},
           es::sheet_of(pics, labels, 4), Det::measured);

  gr::clear_globes(s.globes);
  for (uint32_t k = 0; k < gr::kMaxGlobes; ++k) {
    gr::add_globe(s.globes, blast(es::kMid - 2 + 0.26 * k, 136.5 + 0.2 * (k % 5), k + 1, 0.05 * k));
  }
  std::vector<double> ms;
  v.time_s = 0.9;
  for (int k = 0; k < 9; ++k) {
    es::draw(d, s, v, {}, 0);
    for (int i = 0; i < s.rec.stats.count; ++i) {
      const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
      if (p.name == "globes" && p.gpu_ms == p.gpu_ms) ms.push_back(p.gpu_ms);
    }
  }
  std::sort(ms.begin(), ms.end());
  lab.metric("pass.sixteen", ms.empty() ? 0.0 : ms[ms.size() / 2], "ms", Det::measured);

  const uint32_t errors = d.errors.load();
  const uint32_t late = d.pipelines_after_load;
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0) {
    lab.fail(std::to_string(errors) + " GPU errors while drawing",
             "Read the gpu: lines above (each names its object's label). Skill: render.");
  }
  if (late != 0) {
    lab.fail("a pipeline was made after the load",
             "Add it to create_globes' manifest. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-globes",
    gl::LabKind::picture,
    "engine",
    "engine/render/gas_globe.hpp",
    "render",
    "Does a blast under water read as gas in water, and what does it cost?",
    {
        {"width", "400", "each view's width, px"},
        {"height", "260", "each view's height, px"},
    },
    "--width=64 --height=48",
    run,
};

GE_LAB(kSpec);

}  // namespace
