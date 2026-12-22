// The living light's lamps, its worker and the hand over to the renderer (world_living.hpp).
//
// ge:summary Defines the window's living light: living_input, start_living, step_living
// ge:keywords r_living r_living_mood living-light worker lamps light-style sourced
// ge:skill brush shooter
// ge:test tests/shooters_edge_living_test.cpp
#include "shooters_edge/client/world_living.hpp"

#include <chrono>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "brush/app/bsp_living.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/light_sources.hpp"
#include "brush/lights.hpp"
#include "core/output.hpp"
#include "prof/zones.hpp"

namespace shooters_edge::client {

namespace gb = ge::brush;

namespace {

double now_ms() {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

}  // namespace

std::optional<gb::LivingInput> living_input(const gb::app::Scene& scene) {
  const gb::Map& map = scene.map;
  if (map.family != gb::Family::v29 && map.family != gb::Family::bsp2) return std::nullopt;
  gb::LivingInput in;
  in.light.lights = gb::sourced_bake_lights(map, gb::app::atlas_glows(scene));
  if (in.light.lights.empty()) return std::nullopt;
  in.light.albedo = gb::app::texture_means(scene);
  for (const gb::LightEntity& l : gb::light_entities(map)) in.style.push_back(l.style);
  return in;
}

void start_living(Living& living, const gb::app::Scene& scene, double mood) {
  living.mood = mood;
  living.job =
      std::async(std::launch::async, [&scene, mood]() -> std::shared_ptr<const gb::LivingLight> {
        GE_ZONE("load.living");
        const std::optional<gb::LivingInput> in = living_input(scene);
        if (!in) return nullptr;
        ge::relight::Spec spec;
        spec.mood = mood;
        const double from = now_ms();
        auto light =
            std::make_shared<const gb::LivingLight>(gb::living_light(scene.map, *in, spec, now_ms));
        ge::core::output::status("shooters_edge: the living light of " + scene.name + ": " +
                                 std::to_string(in->light.lights.size()) + " lamps, " +
                                 std::to_string(light->field.tiles.size()) +
                                 " tiles, worked out in " +
                                 std::to_string(std::lround(now_ms() - from)) + " ms");
        return light;
      });
}

void step_living(ge::gpu::Device& d, Living& living, gb::app::BspDraw& bsp,
                 const gb::app::Scene& scene, double mood, gb::app::Options& o) {
  if (!o.living || living.unlit) {
    o.living = false;
    return;
  }
  if (living.job.valid()) {
    if (living.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready && bsp.living &&
        bsp.living->made) {
      if (std::shared_ptr<const gb::LivingLight> light = living.job.get()) {
        gb::app::set_bsp_living(d, bsp, std::move(light));
      } else {
        living.unlit = true;
        ge::core::output::status("shooters_edge: r_living 1 knows no lamps in " + scene.name +
                                 "; it keeps its painted light");
      }
    }
  } else if (living.mood != mood) {
    start_living(living, scene, mood);
  }
  if (gb::app::living_now(bsp, o)) gb::app::living_options(o);
}

void wait_living(const Living& living) {
  if (living.job.valid()) living.job.wait();
}

}  // namespace shooters_edge::client
