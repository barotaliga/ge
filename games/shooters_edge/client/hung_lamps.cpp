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
#include <span>
#include <string_view>
#include <utility>

#include "brush/app/bsp_flames.hpp"
#include "brush/lights.hpp"

namespace shooters_edge::client {

namespace br = ge::brush;

namespace {

// Whether most of a 46 map is built of a castle's textures: its sets are named for what they are.
bool of_stone(const br::Map& map) {
  constexpr std::string_view kStone[] = {"gothic", "stone", "castle", "church", "medieval"};
  // A version 47 map's castles name their walls by the place; the snow round one is no wall.
  constexpr std::string_view kStone47[] = {"crypt", "cathedr", "graveyard", "chat"};
  constexpr std::string_view kGround47[] = {"snow", "terrain"};
  const auto any_of = [](std::span<const std::string_view> words, std::string_view name) {
    return std::ranges::any_of(words,
                               [name](std::string_view w) { return name.find(w) != name.npos; });
  };
  double stone = 0, all = 0;
  for (const br::Surface& s : map.surfaces) {
    if (s.kind != br::SurfaceKind::planar || s.texture >= map.textures.size()) continue;
    const br::Texture& t = map.textures[s.texture];
    if (t.sky || t.liquid != br::Liquid::none) continue;
    if (map.version == 47 && any_of(kGround47, t.name)) continue;
    double area = 0;
    for (uint32_t i = 0; i + 3 <= s.count; i += 3) {
      const float* a = map.vertices[map.indices[s.first + i]].pos;
      const float* b = map.vertices[map.indices[s.first + i + 1]].pos;
      const float* c = map.vertices[map.indices[s.first + i + 2]].pos;
      const double u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
      const double v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
      area += std::hypot(u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2],
                         u[0] * v[1] - u[1] * v[0]);
    }
    all += area;
    if (any_of(kStone, t.name) || (map.version == 47 && any_of(kStone47, t.name))) stone += area;
  }
  return stone > all / 2;
}

}  // namespace

bool suits_lamps(const br::Map& map) {
  if (map.family == br::Family::v38) return true;  // every one a base
  if (map.family == br::Family::v46) return !of_stone(map);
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

const char* lamp_set_for(int32_t version) {
  return kLampSets[version == 38 ? 1 : version == 46 ? 2 : version == 47 ? 3 : 0];
}

LampMode lamp_mode(double r_lamps) {
  return r_lamps < 0.5 ? LampMode::none : r_lamps < 1.5 ? LampMode::every : LampMode::likely;
}

std::vector<br::LampFitting> hang_lamps(br::app::Scene& scene, LampMode mode) {
  const bool torches = !suits_lamps(scene.map);
  const std::vector<br::TextureGlow> glows = br::app::atlas_glows(scene);
  const std::vector<br::LightEntity> before = br::light_entities(scene.map);
  std::vector<br::LampFitting> lamps;
  if (mode != LampMode::none)
    lamps = br::fit_lamps(&scene.map, glows, torches ? br::Fitting::torch : br::Fitting::lamp,
                          mode == LampMode::likely ? br::Hang::likely : br::Hang::every);
  if (mode != LampMode::every) br::soften_unseen(&scene.map, glows);
  // The scene's first lights are the map's light entities, in their order: those taken out of the
  // map's go from there too.
  const std::vector<br::LightEntity> lights = br::light_entities(scene.map);
  if (lights.size() < before.size() && before.size() <= scene.lights.size()) {
    size_t to = 0, next = 0;
    for (size_t i = 0; i < scene.lights.size(); ++i) {
      if (i < before.size()) {
        if (next >= lights.size() || lights[next].entity != before[i].entity) continue;
        ++next;
      }
      scene.lights[to++] = scene.lights[i];
    }
    scene.lights.resize(to);
  }
  if (lamps.empty()) return lamps;
  for (size_t i = 0; i < lights.size() && i < scene.lights.size(); ++i) {
    if (!lights[i].fitted) continue;
    br::app::PointLight& l = scene.lights[i];
    for (int k = 0; k < 3; ++k) l.pos[k] = lights[i].pos[k];
    l.fitted = true;
    if (!lights[i].torch) continue;
    // Burning gas at every torch (bsp_flames.hpp), one a torch: its other lights only light.
    std::copy_n(lights[i].colour, 3, l.colour);
    l.flame = l.seen = true;
    if (l.flicker == br::app::Flicker::steady) l.flicker = br::app::Flicker::candle;
    const bool burns = std::any_of(scene.lights.begin(), scene.lights.begin() + std::ptrdiff_t(i),
                                   [&](const br::app::PointLight& o) {
                                     return o.fire != br::app::Fire::none && o.fitted &&
                                            std::equal(o.pos, o.pos + 3, l.pos);
                                   });
    if (!burns) l.fire = br::app::Fire::wall_torch;
  }
  if (torches) br::app::place_fires(scene);
  return lamps;
}

size_t lamp_kind_of(const br::LampFitting& f) {
  return f.torch ? 4u : (f.ceiling ? 0u : 2u) + (f.cold ? 1u : 0u);
}

Placed placed_lamp(const br::LampFitting& f, size_t index, const LampModels& models,
                   bool alias_pitch_up, bool far) {
  Placed p;
  p.entity = kHungLamp - int(index);
  p.modelindex = int(models.first + lamp_kind_of(f) + (far ? kLampKinds : 0));
  p.hung = p.no_shadow = true;
  for (int k = 0; k < 3; ++k) p.hung_on[k] = float(f.normal[k]);
  p.origin = {float(f.pos[0] / br::kUnitM), float(f.pos[2] / br::kUnitM),
              float(f.pos[1] / br::kUnitM)};
  if (f.torch && models.torch != ModelKind::kNone) {
    p.modelindex = int(models.torch);
    p.origin[0] += float(f.normal[0] * br::kFitOutM / br::kUnitM);
    p.origin[1] += float(f.normal[2] * br::kFitOutM / br::kUnitM);
    p.origin[2] += float(f.normal[1] * br::kFitOutM / br::kUnitM);
    return p;
  }
  // The model shines along its own up, and on a wall its back (-x) is up.
  if (f.ceiling) {
    p.angles = {180, 0, 0};
  } else {
    const double yaw = std::atan2(f.normal[2], f.normal[0]) * 180 / std::numbers::pi;
    p.angles = {alias_pitch_up ? -90.0f : 90.0f, float(yaw), 0};
  }
  return p;
}

bool lamp_in_view(const ge::render::FrameView& view, double aspect, const double at[3]) {
  constexpr double kHalfM = 0.5;  // round the lamp
  const double sh = std::sin(view.heading), ch = std::cos(view.heading);
  const double sp = std::sin(view.pitch), cp = std::cos(view.pitch);
  const double x = at[0] - view.eye[0], y = at[1] - view.eye[1], z = at[2] - view.eye[2];
  // As far ahead as it is, or as its image under a level mirror below the eye is.
  const double ahead =
      (x * sh + z * ch) * cp + std::max({y * sp, -y * sp, (-2 * kLampMirrorM - y) * sp});
  if (ahead < -kHalfM) return false;
  const double up = std::tan(view.fov_y / 2), side = up * aspect;
  const double wide = view.roll == 0 ? side : std::hypot(up, side);  // a tilted screen's corner
  return std::fabs(x * ch - z * sh) <= ahead * wide + kHalfM * std::hypot(1.0, wide);
}

std::span<const Placed> with_lamps(const br::Map& map, std::span<const br::LampFitting> lamps,
                                   const LampModels& models, bool alias_pitch_up,
                                   const ge::render::FrameView& view, double aspect,
                                   std::span<const std::string> styles,
                                   std::span<const Placed> drawn, std::vector<Placed>& out) {
  if (lamps.empty() || models.first == ModelKind::kNone) return drawn;
  const auto cluster = [&](const double at[3]) {
    const float p[3] = {float(at[0] / br::kUnitM), float(at[2] / br::kUnitM),
                        float(at[1] / br::kUnitM)};
    const uint32_t leaf = br::leaf_at(map, p);
    return leaf < map.leaves.size() ? map.leaves[leaf].cluster : -1;
  };
  const double* const eye = view.eye;
  const int32_t from = cluster(eye);
  std::vector<std::pair<double, size_t>> near;
  for (size_t i = 0; i < lamps.size(); ++i) {
    const br::LampFitting& f = lamps[i];
    if (!lamp_in_view(view, aspect, f.pos)) continue;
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
    out.push_back(placed_lamp(f, near[i].second, models, alias_pitch_up,
                              near[i].first > kLampFarM * kLampFarM));
    if (out.back().modelindex == int(models.torch)) continue;  // the fire on it is its light
    const bool known = f.style >= 0 && size_t(f.style) < styles.size();
    out.back().glow =
        kLampGlow *
        float(known ? br::app::style_level_glided(styles[size_t(f.style)], view.time_s) : 1.0);
  }
  return out;
}

}  // namespace shooters_edge::client
