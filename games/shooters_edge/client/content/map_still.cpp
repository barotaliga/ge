// Where a map's still is taken from (map_still.hpp).
//
// ge:summary still_views: the map's intermission spot and its spawns as cameras; how much of a still is lit
// ge:keywords still_view still_views still_lit intermission camera-target mangle spawn eye
// ge:skill shooter
// ge:test tests/shooters_edge_hub_cards_test.cpp
#include "shooters_edge/client/content/map_still.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace shooters_edge::client {

namespace {

bool three(const std::string& text, float out[3]) {
  return std::sscanf(text.c_str(), "%f %f %f", &out[0], &out[1], &out[2]) == 3;
}

// Turns `v` to the first entity called `name`; false when the map has none, or it is where the
// camera is.
bool turn_to(const ge::bsp::Map& map, const std::string& name, StillView& v) {
  if (name.empty()) return false;
  float at[3];
  for (const ge::bsp::Entity& e : map.entities) {
    if (e.get("targetname") != name || !three(e.get("origin"), at)) continue;
    const double x = double(at[0]) - v.origin[0], y = double(at[1]) - v.origin[1],
                 z = double(at[2]) - v.origin[2], flat = std::hypot(x, y);
    if (flat == 0 && z == 0) return false;
    constexpr double kDegrees = 180 / 3.14159265358979323846;
    v.yaw = flat == 0 ? 0 : float(std::atan2(y, x) * kDegrees);
    v.pitch = float(-std::atan2(z, flat) * kDegrees);  // down is positive
    return true;
  }
  return false;
}

}  // namespace

std::vector<StillView> still_views(const ge::bsp::Map& map) {
  std::vector<StillView> out;
  // The intermission spot (its origin is the eye), else a spawn (its origin is the feet).
  constexpr const char* kSpots[] = {"info_intermission", "info_player_intermission",
                                    "info_player_deathmatch", "info_player_start"};
  for (const char* kind : kSpots) {
    // A map may keep a spot for each side's win, told apart by spawnflags: the plain one first.
    const ge::bsp::Entity* found = nullptr;
    StillView v;
    for (const ge::bsp::Entity& e : map.entities) {
      if (e.get("classname") != kind || !three(e.get("origin"), v.origin)) continue;
      const bool plain = std::atoi(std::string(e.get("spawnflags")).c_str()) == 0;
      if (found == nullptr || plain) found = &e;
      if (plain) break;
    }
    if (found == nullptr) continue;
    const ge::bsp::Entity& e = *found;
    three(e.get("origin"), v.origin);
    float a[3] = {0, 0, 0};
    if (three(e.get("mangle"), a) || three(e.get("angles"), a)) {
      v.pitch = a[0];
      v.yaw = a[1];
    } else {
      v.yaw = float(std::atof(e.get("angle").c_str()));
    }
    v.from = kind;
    const bool spot = v.from == "info_intermission" || v.from == "info_player_intermission";
    if (spot)
      turn_to(map, std::string(e.get("target")), v);
    else
      v.origin[2] += 22;  // the eye over a standing player's origin
    out.push_back(std::move(v));
  }
  if (out.empty()) {
    StillView& v = out.emplace_back();
    if (!map.models.empty())
      for (int k = 0; k < 3; k++) v.origin[k] = (map.models[0].mins[k] + map.models[0].maxs[k]) / 2;
  }

  // Behind them the same places looking the other ways, then where things lie, for a map whose
  // one start faces a dark wall.
  const auto turned = [&out](StillView v, float by) {
    v.pitch = 0;
    v.yaw = std::fmod(v.yaw + by, 360.0f);
    out.push_back(std::move(v));
  };
  const size_t places = out.size();
  for (size_t i = 0; i < places; i++)
    for (const float by : {180.0f, 90.0f, 270.0f}) turned(out[i], by);
  int things = 0;
  for (const ge::bsp::Entity& e : map.entities) {
    StillView v;
    const std::string kind(e.get("classname"));
    if (!kind.starts_with("item_") && !kind.starts_with("weapon_")) continue;
    if (!three(e.get("origin"), v.origin)) continue;
    v.origin[2] += 40;  // a thing lies on the floor: a standing player's eye over it
    v.from = kind;
    for (const float by : {0.0f, 180.0f}) turned(v, by);
    if (++things == kStillThings) break;
  }
  return out;
}

StillView still_view(const ge::bsp::Map& map) { return still_views(map).front(); }

double still_lit(std::span<const uint8_t> rgba) {
  size_t lit = 0;
  for (size_t i = 0; i + 3 < rgba.size(); i += 4)
    lit += std::max({rgba[i], rgba[i + 1], rgba[i + 2]}) >= 24;
  const size_t pixels = rgba.size() / 4;
  return pixels == 0 ? 0 : double(lit) / double(pixels);
}

}  // namespace shooters_edge::client
