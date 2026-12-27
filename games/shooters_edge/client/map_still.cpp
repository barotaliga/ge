// Where a map's still is taken from (map_still.hpp).
//
// ge:summary still_view: the map's intermission spot, else a spawn, as a camera
// ge:keywords still_view intermission camera-target mangle spawn eye
// ge:skill shooter
// ge:test tests/shooters_edge_hub_cards_test.cpp
#include "shooters_edge/client/map_still.hpp"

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
bool turn_to(const ge::brush::Map& map, const std::string& name, StillView& v) {
  if (name.empty()) return false;
  float at[3];
  for (const ge::brush::Entity& e : map.entities) {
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

StillView still_view(const ge::brush::Map& map) {
  StillView v;
  // The intermission spot (its origin is the eye), else a spawn (its origin is the feet).
  constexpr const char* kSpots[] = {"info_intermission", "info_player_intermission",
                                    "info_player_deathmatch", "info_player_start"};
  for (const char* kind : kSpots) {
    // A map may keep a spot for each side's win, told apart by spawnflags: the plain one first.
    const ge::brush::Entity* found = nullptr;
    for (const ge::brush::Entity& e : map.entities) {
      if (e.get("classname") != kind || !three(e.get("origin"), v.origin)) continue;
      const bool plain = std::atoi(std::string(e.get("spawnflags")).c_str()) == 0;
      if (found == nullptr || plain) found = &e;
      if (plain) break;
    }
    if (found != nullptr) {
      const ge::brush::Entity& e = *found;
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
      return v;
    }
  }
  if (!map.models.empty()) {
    for (int k = 0; k < 3; k++) v.origin[k] = (map.models[0].mins[k] + map.models[0].maxs[k]) / 2;
  }
  return v;
}

}  // namespace shooters_edge::client
