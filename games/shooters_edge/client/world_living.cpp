// The living light's lamps, its worker and the hand over to the renderer (world_living.hpp).
//
// ge:summary Defines the window's living light: living_input, start_living, step_living
// ge:keywords r_living r_living_mood living-light worker lamps light-style sourced
// ge:skill brush shooter
// ge:test tests/shooters_edge_living_test.cpp
#include "shooters_edge/client/world_living.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "brush/app/bsp_living.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/light_sources.hpp"
#include "brush/lights.hpp"
#include "core/output.hpp"
#include "gpu/pipeline_cache.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "vfs/zstd.hpp"

namespace shooters_edge::client {

namespace gb = ge::brush;

namespace {

double now_ms() {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// The fields kept between runs, in the player's cache folder under living/, the oldest dropped past
// kFieldCap. Packed fast: a field is small and alike, and the player waits for it.
constexpr uint64_t kFieldCap = uint64_t{1} << 30;

gb::FieldStore field_store() {
  const std::filesystem::path root = ge::classic::default_cache_root();
  if (root.empty()) return {};
  auto blobs = std::make_shared<ge::gpu::BlobStore>(root / "living", kFieldCap);
  gb::FieldStore out;
  out.read = [blobs](const std::string& key, std::vector<uint8_t>* bytes) {
    const auto name = std::as_bytes(std::span(key));
    std::vector<uint8_t> packed(blobs->find(name));
    if (packed.empty() || !blobs->load(name, std::as_writable_bytes(std::span(packed))))
      return false;
    bool cut = false;
    std::string why;
    return ge::vfs::zstd_unpack(packed, *bytes, cut, why) && !cut;
  };
  out.write = [blobs](const std::string& key, std::span<const uint8_t> bytes) {
    const std::vector<uint8_t> packed = ge::vfs::zstd_pack(bytes, {.level = 3});
    blobs->store(std::as_bytes(std::span(key)), std::as_bytes(std::span(packed)));
  };
  return out;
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
        const gb::FieldStore store = field_store();
        auto light = std::make_shared<const gb::LivingLight>(
            gb::living_light(scene.map, *in, spec, now_ms, store.read ? &store : nullptr));
        ge::core::output::status(
            "shooters_edge: the living light of " + scene.name + ": " +
            std::to_string(in->light.lights.size()) + " lamps, " +
            std::to_string(light->field.tiles.size()) +
            (light->kept ? " tiles, read from the cache in " : " tiles, worked out in ") +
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
