// Quake III Arena's bots' detours (q3_aas_detours.hpp): the portal areas between a start and a
// goal, gathered into patches, one spot a patch.
//
// ge:summary Detour spots between two bot map areas, for routes other than the shortest
// ge:keywords q3 aas detour alternative-route alt-route-goals portal-areas q3_aas_detours
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_aas_detours.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "shooters_edge/q3/server/q3_aas_route.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

namespace {

constexpr int32_t kPortalKinds = kQ3AasClusterPortal | kQ3AasViewPortal;
// A detour spot is reached in at most this share of the straight route's time, and leaves at most
// this share of it to go.
constexpr float kOutShare = 1.1f, kOnShare = 0.8f;

int32_t route_time(Q3AasRoutes& routes, int32_t from, const sh::Vec3f* at, int32_t to,
                   int32_t allowed) {
  int32_t time = 0, way = 0;
  return q3_aas_route(routes, from, at, to, allowed, time, way) ? time : 0;
}

// The area across face `f` from `area` (0: none).
int32_t neighbour(const Q3Aas& aas, int32_t area, int32_t face_entry) {
  const Q3AasFace& f = aas.faces[static_cast<size_t>(std::abs(face_entry))];
  return f.front == area ? f.back : f.front;
}

}  // namespace

std::vector<Q3Detour> q3_aas_detours(Q3AasRoutes& routes, sh::Vec3f start, int32_t start_area,
                                     int32_t goal_area, int32_t allowed, size_t most) {
  std::vector<Q3Detour> spots;
  if (start_area <= 0 || goal_area <= 0 || routes.aas == nullptr) return spots;
  const Q3Aas& aas = *routes.aas;
  const int32_t straight = route_time(routes, start_area, &start, goal_area, allowed);
  const auto areas = aas.areas.size();
  // Each portal area on the way: its times out from the start and on to the goal (0: not one).
  std::vector<int32_t> out(areas, 0), on(areas, 0);
  for (size_t a = 1; a < areas; ++a) {
    const Q3AasAreaSettings& s = aas.settings[a];
    if ((s.contents & kPortalKinds) == 0 || s.way_count <= 0) continue;
    const auto area = static_cast<int32_t>(a);
    const int32_t to_it = route_time(routes, start_area, &start, area, allowed);
    if (to_it == 0 || static_cast<float>(to_it) > kOutShare * static_cast<float>(straight))
      continue;
    const int32_t from_it = route_time(routes, area, nullptr, goal_area, allowed);
    if (from_it == 0 || static_cast<float>(from_it) > kOnShare * static_cast<float>(straight))
      continue;
    out[a] = to_it;
    on[a] = from_it;
  }
  // Touching portal areas are one patch; its spot is the area nearest the patch's middle.
  std::vector<int32_t> patch, open;
  for (size_t first = 1; first < areas && spots.size() < most; ++first) {
    if (out[first] <= 0) continue;  // off the way, or in a patch already
    patch.clear();
    open.assign(1, static_cast<int32_t>(first));
    out[first] = -out[first];  // taken: negative until the patch is done
    while (!open.empty()) {
      const int32_t a = open.back();
      open.pop_back();
      patch.push_back(a);
      const Q3AasArea& area = aas.areas[static_cast<size_t>(a)];
      const auto first_face = static_cast<size_t>(area.first_face);
      for (size_t i = 0; i < static_cast<size_t>(area.face_count); ++i) {
        const int32_t next = neighbour(aas, a, aas.face_index[first_face + i]);
        if (next <= 0 || out[static_cast<size_t>(next)] <= 0) continue;
        out[static_cast<size_t>(next)] = -out[static_cast<size_t>(next)];
        open.push_back(next);
      }
    }
    sh::Vec3f middle{};
    for (const int32_t a : patch) middle = middle + aas.areas[static_cast<size_t>(a)].center;
    middle = middle * (1.0f / static_cast<float>(patch.size()));
    int32_t best = patch.front();
    float nearest = -1;
    for (const int32_t a : patch) {
      const float d = sh::length(aas.areas[static_cast<size_t>(a)].center - middle);
      if (nearest < 0 || d < nearest) {
        nearest = d;
        best = a;
      }
    }
    const auto b = static_cast<size_t>(best);
    spots.push_back({best, aas.areas[b].center, -out[b], on[b], -out[b] + on[b] - straight});
  }
  return spots;
}

}  // namespace shooters_edge::server
