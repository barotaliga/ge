// Lamps hung where the map's lights are unseen (hung_lamps.hpp).
//
// ge:summary Defines hang_lamps, placed_lamp and with_lamps
// ge:keywords r_lamps hung-lamp hang_lamps with_lamps placed_lamp
// ge:skill render classic
// ge:test tests/shooters_edge_lamps_test.cpp
#include "shooters_edge/client/hung_lamps.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>
#include <utility>

#include "brush/lights.hpp"

namespace shooters_edge::client {

namespace br = ge::brush;

bool suits_lamps(const br::Map& map) {
  if (map.entities.empty()) return false;
  const std::string_view type = map.entities[0].get("worldtype");
  if (!type.empty()) return type == "2";
  bool tubes = false;
  for (const br::Entity& e : map.entities) {
    const std::string_view name = e.get("classname");
    if (name.starts_with("light_torch") || name.starts_with("light_flame")) return false;
    tubes = tubes || name.starts_with("light_fluoro");
  }
  return tubes;
}

std::vector<br::LampFitting> hang_lamps(br::app::Scene& scene) {
  if (!suits_lamps(scene.map)) return {};
  std::vector<br::LampFitting> lamps = br::fit_lamps(&scene.map, br::app::atlas_glows(scene));
  if (lamps.empty()) return lamps;
  // The scene's first lights are the map's light entities, in their order.
  const std::vector<br::LightEntity> lights = br::light_entities(scene.map);
  for (size_t i = 0; i < lights.size() && i < scene.lights.size(); ++i) {
    if (!lights[i].fitted) continue;
    for (int k = 0; k < 3; ++k) scene.lights[i].pos[k] = lights[i].pos[k];
    scene.lights[i].fitted = true;
  }
  return lamps;
}

size_t lamp_kind_of(const br::LampFitting& f) { return (f.ceiling ? 0u : 2u) + (f.cold ? 1u : 0u); }

Placed placed_lamp(const br::LampFitting& f, size_t index, uint32_t first, bool alias_pitch_up) {
  Placed p;
  p.entity = kHungLamp - int(index);
  p.modelindex = int(first + lamp_kind_of(f));
  p.hung = p.no_shadow = true;
  p.origin = {float(f.pos[0] / br::kUnitM), float(f.pos[2] / br::kUnitM),
              float(f.pos[1] / br::kUnitM)};
  // The model shines along its own up, and on a wall its back (-x) is up.
  if (f.ceiling) {
    p.angles = {180, 0, 0};
  } else {
    const double yaw = std::atan2(f.normal[2], f.normal[0]) * 180 / std::numbers::pi;
    p.angles = {alias_pitch_up ? -90.0f : 90.0f, float(yaw), 0};
  }
  return p;
}

std::span<const Placed> with_lamps(const br::Map& map, std::span<const br::LampFitting> lamps,
                                   uint32_t first, bool alias_pitch_up, const double eye[3],
                                   std::span<const std::string> styles, double time_s,
                                   std::span<const Placed> drawn, std::vector<Placed>& out) {
  if (lamps.empty() || first == ModelKind::kNone) return drawn;
  const auto cluster = [&](const double at[3]) {
    const float p[3] = {float(at[0] / br::kUnitM), float(at[2] / br::kUnitM),
                        float(at[1] / br::kUnitM)};
    const uint32_t leaf = br::leaf_at(map, p);
    return leaf < map.leaves.size() ? map.leaves[leaf].cluster : -1;
  };
  const int32_t from = cluster(eye);
  std::vector<std::pair<double, size_t>> near;
  for (size_t i = 0; i < lamps.size(); ++i) {
    const br::LampFitting& f = lamps[i];
    double light[3], d2 = 0;
    for (int k = 0; k < 3; ++k) {
      light[k] = f.pos[k] + f.normal[k] * br::kFitOutM;
      d2 += (light[k] - eye[k]) * (light[k] - eye[k]);
    }
    // An eye out of the map (a spectator's) sees them all.
    if (from < 0 || br::cluster_sees(map, from, cluster(light))) near.push_back({d2, i});
  }
  const size_t n = std::min(near.size(), kLampsDrawn);
  if (n == 0) return drawn;
  std::partial_sort(near.begin(), near.begin() + std::ptrdiff_t(n), near.end());
  out.assign(drawn.begin(), drawn.end());
  for (size_t i = 0; i < n; ++i) {
    const br::LampFitting& f = lamps[near[i].second];
    out.push_back(placed_lamp(f, near[i].second, first, alias_pitch_up));
    const bool known = f.style >= 0 && size_t(f.style) < styles.size();
    out.back().glow =
        kLampGlow *
        float(known ? br::app::style_level_glided(styles[size_t(f.style)], time_s) : 1.0);
  }
  return out;
}

}  // namespace shooters_edge::client
