// Lamps hung where the map's lights are unseen (hung_lamps.hpp).
//
// ge:summary Defines hang_lamps, placed_lamp and with_lamps
// ge:keywords r_lamps hung-lamp hang_lamps with_lamps placed_lamp map_torches with_torches
// ge:skill render classic
// ge:test tests/shooters_edge_lamps_test.cpp
#include "shooters_edge/client/hung_lamps.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <span>
#include <string_view>
#include <utility>

#include "brush/app/bsp_flames.hpp"
#include "brush/lights.hpp"
#include "shooters_edge/classic/map_look.hpp"

namespace shooters_edge::client {

namespace br = ge::brush;

namespace {

// Whether most of a map is built of a castle's textures, by its game's words for them.
bool of_stone(const br::Map& map, const ge::classic::LampRow& row) {
  const auto any_of = [](std::span<const std::string_view> words, std::string_view name) {
    return std::ranges::any_of(words,
                               [name](std::string_view w) { return name.find(w) != name.npos; });
  };
  double stone = 0, all = 0;
  for (const br::Surface& s : map.surfaces) {
    if (s.kind != br::SurfaceKind::planar || s.texture >= map.textures.size()) continue;
    const br::Texture& t = map.textures[s.texture];
    if (t.sky || t.liquid != br::Liquid::none) continue;
    if (any_of(row.ground, t.name)) continue;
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
    if (any_of(row.stone, t.name)) stone += area;
  }
  return stone > all / 2;
}

}  // namespace

bool suits_lamps(const br::Map& map) {
  const ge::classic::LampRow& row = ge::classic::map_look(map).lamps;
  if (row.suit == ge::classic::LampSuit::always) return true;
  if (row.suit == ge::classic::LampSuit::walls) return !of_stone(map, row);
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

namespace {

// The cluster of the point `at` (engine m); -1 out of the map.
int32_t cluster_at(const br::Map& map, const double at[3]) {
  const float p[3] = {float(at[0] / br::kUnitM), float(at[2] / br::kUnitM),
                      float(at[1] / br::kUnitM)};
  const uint32_t leaf = br::leaf_at(map, p);
  return leaf < map.leaves.size() ? map.leaves[leaf].cluster : -1;
}

}  // namespace

std::vector<MapTorch> map_torches(const br::Map& map) {
  struct Row {
    std::string_view name;
    bool bowl;
    int frame;
  };
  constexpr Row kRows[] = {{"light_torch_small_walltorch", false, 0},
                           {"light_flame_large_yellow", true, 1},
                           {"light_flame_small_yellow", true, 0},
                           {"light_flame_small_white", true, 0}};
  std::vector<MapTorch> out;
  for (const br::Entity& e : map.entities) {
    const auto row = std::ranges::find(kRows, e.get("classname"), &Row::name);
    if (row == std::end(kRows)) continue;
    MapTorch t;
    float at[3];
    if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &at[0], &at[1], &at[2]) != 3) continue;
    t.at = {at[0], at[1], at[2]};
    t.bowl = row->bowl;
    t.frame = row->frame;
    out.push_back(t);
  }
  return out;
}

std::span<const Placed> with_torches(const br::Map& map, std::span<const MapTorch> torches,
                                     const uint32_t (&kinds)[2], const ge::render::FrameView& view,
                                     double aspect, std::span<const Placed> drawn,
                                     std::vector<Placed>& out) {
  if (torches.empty()) return drawn;
  const int32_t from = cluster_at(map, view.eye);
  std::vector<std::pair<double, size_t>> near;
  for (size_t i = 0; i < torches.size(); ++i) {
    const MapTorch& t = torches[i];
    if (kinds[t.bowl ? 1 : 0] == ModelKind::kNone) continue;
    const double at[3] = {t.at.x * br::kUnitM, t.at.z * br::kUnitM, t.at.y * br::kUnitM};
    if (!lamp_in_view(view, aspect, at)) continue;
    // An eye out of the map (a spectator's) sees them all.
    if (from >= 0 && !br::cluster_sees(map, from, cluster_at(map, at))) continue;
    double d2 = 0;
    for (int k = 0; k < 3; ++k) d2 += (at[k] - view.eye[k]) * (at[k] - view.eye[k]);
    near.push_back({d2, i});
  }
  const size_t n = std::min(near.size(), kLampsDrawn);
  if (n == 0) return drawn;
  std::partial_sort(near.begin(), near.begin() + std::ptrdiff_t(n), near.end());
  out.assign(drawn.begin(), drawn.end());
  for (size_t i = 0; i < n; ++i) {
    const MapTorch& t = torches[near[i].second];
    Placed p;
    p.entity = kMapTorch - int(near[i].second);
    p.modelindex = int(kinds[t.bowl ? 1 : 0]);
    p.frame = t.frame;
    p.origin = t.at;
    p.lerp = true;
    p.no_shadow = true;
    out.push_back(p);
  }
  return out;
}

double lamp_far_m(const ge::render::FrameView& view, double high) {
  return kLampSpanM * high / (2 * std::tan(view.fov_y / 2) * kLampFarPixels);
}

std::span<const Placed> with_lamps(const br::Map& map, std::span<const br::LampFitting> lamps,
                                   const LampModels& models, bool alias_pitch_up,
                                   const ge::render::FrameView& view, double wide, double high,
                                   std::span<const std::string> styles,
                                   std::span<const Placed> drawn, std::vector<Placed>& out) {
  if (lamps.empty() || models.first == ModelKind::kNone) return drawn;
  const double* const eye = view.eye;
  const int32_t from = cluster_at(map, eye);
  std::vector<std::pair<double, size_t>> near;
  for (size_t i = 0; i < lamps.size(); ++i) {
    const br::LampFitting& f = lamps[i];
    if (!lamp_in_view(view, wide / high, f.pos)) continue;
    double light[3], d2 = 0;
    for (int k = 0; k < 3; ++k) {
      light[k] = f.pos[k] + f.normal[k] * br::kFitOutM;
      d2 += (light[k] - eye[k]) * (light[k] - eye[k]);
    }
    // An eye out of the map (a spectator's) sees them all.
    if (from < 0 || br::cluster_sees(map, from, cluster_at(map, light))) near.push_back({d2, i});
  }
  const size_t n = std::min(near.size(), kLampsDrawn);
  if (n == 0) return drawn;
  std::partial_sort(near.begin(), near.begin() + std::ptrdiff_t(n), near.end());
  out.assign(drawn.begin(), drawn.end());
  const double far = lamp_far_m(view, high);
  for (size_t i = 0; i < n; ++i) {
    const br::LampFitting& f = lamps[near[i].second];
    out.push_back(
        placed_lamp(f, near[i].second, models, alias_pitch_up, near[i].first > far * far));
    if (out.back().modelindex == int(models.torch)) continue;  // the fire on it is its light
    const bool known = f.style >= 0 && size_t(f.style) < styles.size();
    out.back().glow =
        kLampGlow *
        float(known ? br::app::style_level_glided(styles[size_t(f.style)], view.time_s) : 1.0);
  }
  return out;
}

}  // namespace shooters_edge::client
