// The first place on a route that someone can see (bot_seen_route.hpp).
//
// ge:summary The first point on the route toward a viewer that the viewer's area sees
// ge:keywords bot first-seen area-sight route-walk bot_first_seen
// ge:skill gen3 bots
// ge:test tests/gen3_bot_seen_route_test.cpp
#include "gen3/bot_seen_route.hpp"

#include <limits>

namespace ge::gen3 {

bool bot_first_seen(BotLib& lib, const AasCache& cache, sh::Vec3f start, sh::Vec3f viewer,
                    int32_t allowed, sh::Vec3f& at) {
  if (lib.aas == nullptr) return false;
  const int32_t from = bot_way_area(lib, start), to = bot_way_area(lib, viewer);
  if (from == 0 || to == 0) return false;
  if (from == to || aas_cache_sees(cache, from, to)) {
    at = start;
    return true;
  }
  if (static_cast<size_t>(to) >= cache.sight.size() || cache.sight[static_cast<size_t>(to)].empty())
    return false;
  int32_t area = from;
  sh::Vec3f point = start;
  int32_t last = std::numeric_limits<int32_t>::max();
  for (int i = 0; i < kFirstSeenMostWays; ++i) {
    int32_t time = 0, way = 0;
    if (!aas_route(lib.routes, area, &point, to, allowed, time, way)) return false;
    if (time >= last || way <= 0 || static_cast<size_t>(way) >= lib.aas->ways.size()) return false;
    last = time;
    const AasWay& w = lib.aas->ways[static_cast<size_t>(way)];
    if (w.area == to) {
      at = point;
      return true;
    }
    if (aas_cache_sees(cache, w.area, to)) {
      at = w.end;
      return true;
    }
    area = w.area;
    point = w.end;
  }
  return false;
}

}  // namespace ge::gen3
