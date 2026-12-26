// The platforms that come up through a floor: a moving platform whose track runs straight up past
// a floor (or a pool's water) carries whoever stands over its way, though its own top never stands
// where it could be walked onto: at the foot of its run it lies under the floor. The build's
// platforms are boarded only at their stops, so such a run had nodes at its top and none at its
// foot (e4m1's flooded room, whose platform is the one way up out of it to the flood gates'
// button). Each floor and water node over such a run is joined by a ride to the platform's top at
// the run's upper stop: he waits there and is lifted.
//
// And the platforms that never stand still (fact2's two, round and round a shaft past two
// halls): a stop is added at each floor beside a run straight up or down, where the top passes
// level with it, so the build finds the step on and the step off there. One that is a frame round a
// hole (ware2's) is stood on at its rim (`nav_frame_spot`).
//
// ge:summary Rides on a platform that rises through the floor or water he stands in: lifted by it
// ge:keywords nav lifted platform func-train rises through-floor wait-over ride nav_add_lifted
// ge:keywords nav_pass_floors paternoster passing-platform
// ge:keywords nav_frame_spot frame-platform hole-in-the-middle
// ge:skill shooterbots
// ge:test tests/shooterbots_nav_gaps_test.cpp
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "core/math.hpp"
#include "shooter/world.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

void nav_pass_floors(NavMover& m, std::span<const NavNode> nodes) {
  constexpr float kPlumb = 1;     // a run this near straight up or down, units across
  constexpr float kBeside = 40;   // a floor this near its side is stepped onto it from
  constexpr float kFromEnd = 24;  // a floor this near a corner's height is docked at there
  constexpr float kApart = 32;    // floors nearer each other than this are one stop
  constexpr size_t kMostStops = 32;
  if (!moving_platform(m) || elevator(m) || m.end_stop >= 0) return;
  for (const float w : m.stop_wait_s)
    if (w > 0) return;
  std::vector<Vec3f> stops;
  const size_t ns = m.stops.size();
  size_t spare = kMostStops > ns ? kMostStops - ns : 0;
  for (size_t k = 0; k < ns; k++) {
    const Vec3f from = m.stops[k], run = m.stops[(k + 1) % ns] - from;
    stops.push_back(from);
    if (std::fabs(run.x) > kPlumb || std::fabs(run.y) > kPlumb) continue;
    const Vec3f lo = m.absmin + (from - m.rest), hi = m.absmax + (from - m.rest);
    const float stand = hi.z - kPlayerMins.z;  // a rider's origin on its top at this corner
    const float low = std::min(run.z, 0.f), high = std::max(run.z, 0.f);
    std::vector<float> at;  // how far along the run (up or down) its top is level with a floor
    for (const NavNode& n : nodes) {
      const Vec3f o = n.origin;
      const float up = o.z - stand;
      if (n.mover == m.ent || up < low + kFromEnd || up > high - kFromEnd) continue;
      const float dx = std::max(lo.x - o.x, o.x - hi.x), dy = std::max(lo.y - o.y, o.y - hi.y);
      if (std::max(dx, dy) < 0 || std::max(dx, dy) > kBeside) continue;
      at.push_back(up);
    }
    // Floors within a stop's length of each other are one: the height most of its nodes stand at.
    std::vector<float> floors;
    while (!at.empty() && floors.size() < spare) {
      float most = at[0];
      std::ptrdiff_t count = 0;
      for (const float up : at) {
        const std::ptrdiff_t c = std::count(at.begin(), at.end(), up);
        if (c > count) {
          count = c;
          most = up;
        }
      }
      floors.push_back(most);
      std::erase_if(at, [&](float up) { return std::fabs(up - most) < kApart; });
    }
    std::sort(floors.begin(), floors.end());
    if (run.z < 0) std::reverse(floors.begin(), floors.end());
    for (const float up : floors) stops.push_back({from.x, from.y, from.z + up});
    spare -= floors.size();
  }
  if (stops.size() == ns) return;
  m.stops = std::move(stops);
  m.stop_wait_s.assign(m.stops.size(), 0.f);
}

bool nav_frame_spot(const ge::shooter::MoveWorld& there, Vec3f lo, Vec3f hi, Vec3f& at) {
  constexpr float kEach = 8;  // a spot every so often, units
  constexpr int kMost = 16;   // spots a side: a wider top has columns of its own on it
  const float stand = hi.z - kPlayerMins.z;
  const int nx = static_cast<int>((hi.x - lo.x) / kEach) + 1;
  const int ny = static_cast<int>((hi.y - lo.y) / kEach) + 1;
  if (nx > kMost || ny > kMost) return false;
  const auto spot = [&](int i, int j) {
    return Vec3f{lo.x + kEach * static_cast<float>(i), lo.y + kEach * static_cast<float>(j), stand};
  };
  const auto cell = [&](int i, int j) {
    return static_cast<size_t>(j) * static_cast<size_t>(nx) + static_cast<size_t>(i);
  };
  std::vector<uint8_t> held(cell(0, ny), 0);
  for (int j = 0; j < ny; j++)
    for (int i = 0; i < nx; i++) {
      const Vec3f p = spot(i, j);
      const ge::shooter::HullTrace down =
          ge::shooter::player_trace(there, {p.x, p.y, stand + 1}, {p.x, p.y, stand - 1});
      held[cell(i, j)] = !down.startsolid && down.fraction < 1;
    }
  const Vec3f mid = (lo + hi) * 0.5f;
  int most = 0;
  float near = 0;
  for (int j = 0; j < ny; j++)
    for (int i = 0; i < nx; i++) {
      if (held[cell(i, j)] == 0) continue;
      int room = 0;
      for (int b = std::max(j - 1, 0); b <= std::min(j + 1, ny - 1); b++)
        for (int a = std::max(i - 1, 0); a <= std::min(i + 1, nx - 1); a++)
          room += held[cell(a, b)];
      const Vec3f p = spot(i, j);
      const float d = (p.x - mid.x) * (p.x - mid.x) + (p.y - mid.y) * (p.y - mid.y);
      if (room < most || (room == most && d >= near)) continue;
      most = room;
      near = d;
      at = p;
    }
  return most > 0;
}

int32_t nav_add_lifted(NavGraph& g) {
  constexpr float kPlumb = 1;       // a run this near straight up, units across
  constexpr float kStep = 18;       // boarded at a stop this near level: the build's own links
  constexpr float kHeadroom = 56;   // a node this far under the upper stop still rides
  constexpr float kWaitShare = .5;  // of the platform's round, waited for on average
  std::vector<NavExtraLink> links;
  for (const NavMover& m : g.movers) {
    if (!moving_platform(m) || elevator(m)) continue;
    const size_t ns = m.stops.size();
    const float speed = m.speed > 0 ? m.speed : 100.f;
    float round_s = 0;
    for (size_t k = 0; k < ns; k++) {
      const Vec3f d = m.stops[(k + 1) % ns] - m.stops[k];
      round_s += root_of(dot(d, d)) / speed + (k < m.stop_wait_s.size() ? m.stop_wait_s[k] : 0.f);
    }
    for (size_t k = 0; k < ns; k++) {
      const size_t up = (k + 1) % ns;
      const Vec3f run = m.stops[up] - m.stops[k];
      if (std::fabs(run.x) > kPlumb || std::fabs(run.y) > kPlumb || run.z <= kHeadroom) continue;
      const Vec3f lo = m.absmin + (m.stops[k] - m.rest), hi = m.absmax + (m.stops[k] - m.rest);
      const float foot = hi.z - kPlayerMins.z, head = foot + run.z;  // a rider's origin on its top
      std::vector<int32_t> tops;
      for (size_t n = 0; n < g.nodes.size(); n++)
        if (g.nodes[n].mover == m.ent && g.nodes[n].stop == static_cast<int32_t>(up))
          tops.push_back(static_cast<int32_t>(n));
      if (tops.empty()) continue;
      for (size_t n = 0; n < g.nodes.size(); n++) {
        const NavNode& a = g.nodes[n];
        const Vec3f o = a.origin;
        if (a.mover == m.ent || a.stop >= 0 || o.z < foot + kStep || o.z > head - kHeadroom ||
            o.x - lo.x < kPlayerMaxs.x || hi.x - o.x < kPlayerMaxs.x ||
            o.y - lo.y < kPlayerMaxs.y || hi.y - o.y < kPlayerMaxs.y)
          continue;
        int32_t to = tops[0];
        float best = -1;
        for (const int32_t t : tops) {
          const Vec3f d = g.nodes[static_cast<size_t>(t)].origin - o;
          const float dd = d.x * d.x + d.y * d.y;
          if (best >= 0 && dd >= best) continue;
          best = dd;
          to = t;
        }
        NavExtraLink l;
        l.from = static_cast<int32_t>(n);
        l.to = to;
        l.kind = NavKind::ride;
        l.time_s = (head - o.z) / speed + round_s * kWaitShare;
        l.mover = m.ent;
        l.stop = static_cast<int32_t>(up);
        links.push_back(l);
      }
    }
  }
  if (!links.empty()) nav_add_links(g, links);
  return static_cast<int32_t>(links.size());
}

}  // namespace ge::shooterbots
