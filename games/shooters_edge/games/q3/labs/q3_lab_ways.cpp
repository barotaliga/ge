// Ways found with no bot map beside a bot map's routes (q3_lab_ways.hpp).
//
// ge:summary Quake III Arena labs: trips by a bot map's routes beside ways found with no bot map
// ge:keywords lab q3 bot-map no-bot-map way-finding routes way_search way_map timing
// ge:skill bots shooterbots labs
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#include "shooters_edge/games/q3/labs/q3_lab_ways.hpp"

#include <chrono>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/aas_sample.hpp"
#include "shooterbots/way.hpp"
#include "shooters_edge/classic/way_map.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"

namespace shooters_edge::labs {

namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using ge::core::num::to_fixed;

namespace {

double ms_since(std::chrono::steady_clock::time_point t) {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}

// The player the bot maps here are built for.
sb::WayWalker body() {
  sb::WayWalker b;
  b.mins = {-15, -15, static_cast<float>(gc::kQ3BoxMinZ)};
  b.maxs = {15, 15, 32};
  b.low_top = 16;
  b.eyes = gc::kQ3ViewStand;
  b.step = gc::kQ3StepSize;
  b.gravity = gc::kQ3DefaultGravity;
  b.jump = gc::kQ3JumpVelocity;
  b.run = gc::kQ3DefaultSpeed;
  b.low = b.run * gc::kQ3DuckScale;
  b.swim = b.run * gc::kQ3SwimScale;
  return b;
}

struct Asked {
  int found = 0;
  double ms = 0;
};

}  // namespace

int32_t stand_area(const sv::Q3Aas& aas, sh::Vec3f at) {
  for (const float up : {0.0f, 16.0f, 32.0f}) {
    const sh::Vec3f from{at.x, at.y, at.z + up};
    const int32_t a = ge::gen3::aas_area_at(aas, from);
    if (a <= 0) continue;
    if (aas.settings[static_cast<size_t>(a)].flags & sv::kQ3AasGrounded) return a;
    const sv::Q3AasHit down = ge::gen3::aas_trace(aas, from, {from.x, from.y, from.z - 512},
                                                  sv::kQ3AasPresenceCrouch, nullptr, -1);
    const int32_t floor = down.start_solid ? 0 : ge::gen3::aas_area_at(aas, down.end);
    if (floor > 0 && (aas.settings[static_cast<size_t>(floor)].flags & sv::kQ3AasGrounded))
      return floor;
  }
  return 0;
}

void report_found_ways(gl::Lab& lab, const ge::bsp::Map& map, const sv::Q3Aas& built,
                       const sv::Q3Aas* shipped, int trips) {
  gc::WayMap m;
  gc::WayMapMode mode;
  mode.match = true;
  std::string error;
  if (!gc::way_map(map, body(), &m, &error, mode)) {
    lab.fail("no ways are felt out: " + error, "next: read ge::classic::way_map. Skill: classic.");
    return;
  }
  const auto stand = [&](const gc::WayMap::Spot& s) {
    return sh::Vec3f{(s.lo.x + s.hi.x) * 0.5f, (s.lo.y + s.hi.y) * 0.5f,
                     s.lo.z - m.way.body.mins.z + 1};
  };
  const auto room = [&](const gc::WayMap::Spot& s) {
    const sh::Vec3f at = stand(s);
    return !sh::player_trace(m.world, at, at, m.way.body.mins, m.way.body.maxs).startsolid;
  };
  const size_t n = m.spots.size(), wanted = static_cast<size_t>(trips);
  std::vector<std::pair<size_t, size_t>> pairs;
  std::set<std::pair<size_t, size_t>> had;
  for (size_t i = 0; n > 1 && pairs.size() < wanted && i < wanted * 8; ++i) {
    const std::pair<size_t, size_t> p{(i * 7) % n, (i * 13 + 5 + i / n) % n};
    if (p.first == p.second || !room(m.spots[p.first]) || !had.insert(p).second) continue;
    pairs.push_back(p);
  }
  if (pairs.empty()) {
    lab.note("the map has no two places to go between: no trips");
    return;
  }

  const auto by_map = [&](const sv::Q3Aas& aas, std::vector<bool>& ok) {
    Asked a;
    sv::Q3AasRoutes routes = ge::gen3::aas_routes(aas);
    const auto t = std::chrono::steady_clock::now();
    for (const auto& [from, to] : pairs) {
      const sh::Vec3f start = stand(m.spots[from]);
      const int32_t f = stand_area(aas, start), g = stand_area(aas, stand(m.spots[to]));
      int32_t time = 0, way = 0;
      ok.push_back(f > 0 && g > 0 &&
                   ge::gen3::aas_route(routes, f, &start, g, sv::q3tfl::kDefault, time, way));
      a.found += ok.back() ? 1 : 0;
    }
    a.ms = ms_since(t);
    return a;
  };
  std::vector<bool> built_ok, shipped_ok, felt_ok;
  const Asked by_built = by_map(built, built_ok);
  const Asked by_shipped = shipped != nullptr ? by_map(*shipped, shipped_ok) : Asked{};

  sb::WayMemory memory(m.way.body);
  sb::WaySearch search(memory);
  const sb::WayLevel level = m.level();
  const auto t0 = std::chrono::steady_clock::now();
  // Nothing leads there, so all that hangs together with the first place is looked at.
  search.find(level, stand(m.spots[pairs[0].first]), sb::way_to_spot({1e6f, 1e6f, 1e6f}));
  const double first_ms = ms_since(t0);
  Asked felt;
  int barred = 0, only_felt = 0, only_built = 0;
  const auto t1 = std::chrono::steady_clock::now();
  for (const auto& [from, to] : pairs) {
    const gc::WayMap::Spot& goal = m.spots[to];
    felt_ok.push_back(
        search.find(level, stand(m.spots[from]), sb::way_to_box(goal.lo, goal.hi)).found);
    felt.found += felt_ok.back() ? 1 : 0;
  }
  felt.ms = ms_since(t1);
  gl::LabTable missing{"trips the built bot map has a route for and no way was felt out",
                       {"from", "to", "what shuts it off"},
                       {}};
  const auto at = [](const gc::WayMap::Spot& s) {
    return s.name + " at " + to_fixed(s.lo.x + 16, 0) + ' ' + to_fixed(s.lo.y + 16, 0) + ' ' +
           to_fixed(s.lo.z, 0);
  };
  for (size_t i = 0; i < pairs.size(); ++i) {
    only_felt += felt_ok[i] && !built_ok[i] ? 1 : 0;
    if (felt_ok[i]) continue;
    const gc::WayMap::Spot& goal = m.spots[pairs[i].second];
    const sb::WayBars bars = sb::way_barred(level, m.way.body, stand(m.spots[pairs[i].first]),
                                            sb::way_to_box(goal.lo, goal.hi));
    const bool shut = bars.reached && !bars.things.empty();
    barred += shut ? 1 : 0;
    if (!built_ok[i]) continue;
    ++only_built;
    std::string why;
    for (const int32_t thing : bars.things)
      why += map.entities[static_cast<size_t>(thing)].get("classname") + ' ' +
             map.entities[static_cast<size_t>(thing)].get("model") + ' ';
    missing.rows.push_back({at(m.spots[pairs[i].first]), at(goal), shut ? why : "nothing named"});
  }
  const double count = static_cast<double>(pairs.size());
  gl::LabTable t{"the same trips with and without a bot map",
                 {"how", "trips with a way", "first look, ms", "a trip, ms"},
                 {}};
  const auto row = [&](const std::string& how, const Asked& a, const std::string& first) {
    t.rows.push_back({how, std::to_string(a.found) + " of " + std::to_string(pairs.size()), first,
                      to_fixed(a.ms / count, 2)});
  };
  row("the built bot map", by_built, "built beforehand");
  if (shipped != nullptr) row("the shipped bot map", by_shipped, "read from its file");
  row("felt out with no bot map", felt, to_fixed(first_ms, 0));
  // The bot map takes every door and wall that opens for open: like for like is this one.
  t.rows.push_back({"the same, what stands shut let through",
                    std::to_string(felt.found + barred) + " of " + std::to_string(pairs.size()), "",
                    ""});
  lab.table(t);
  if (!missing.rows.empty()) lab.table(missing);
  lab.metric("felt.trips", count, "count");
  lab.metric("felt.found", felt.found, "count");
  lab.metric("felt.barred", barred, "count");
  lab.metric("felt.only-felt", only_felt, "count");
  lab.metric("felt.only-built", only_built, "count");
  lab.metric("felt.built-routes", by_built.found, "count");
  if (shipped != nullptr) lab.metric("felt.shipped-routes", by_shipped.found, "count");
  lab.metric("felt.places", static_cast<double>(memory.known()), "count");
  lab.metric("felt.first-look-ms", first_ms, "ms", gl::Det::measured);
  lab.metric("felt.trip-ms", felt.ms / count, "ms", gl::Det::measured);
  lab.metric("felt.built-trip-ms", by_built.ms / count, "ms", gl::Det::measured);
}

}  // namespace shooters_edge::labs
