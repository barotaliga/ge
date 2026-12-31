// The ground walls and locked doors bar to the characters' routes (rtcw_campaign_barred.hpp).
//
// ge:summary Return to Castle Wolfenstein's barred ground: what stands, its areas shut and freed
// ge:keywords rtcw cast route barred locked-door breakable bot-map shut-area
// ge:skill shooter
// ge:test tests/rtcw_game_breaks_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_barred.hpp"

#include <algorithm>
#include <utility>

#include "gen3/aas_route.hpp"
#include "gen3/aas_sample.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace {

// The entities that bar the way now, in the level's order.
std::vector<int32_t> standing(const RtcwGameRules& r) {
  constexpr int32_t kBarsNothing = 16;
  std::vector<int32_t> out;
  const auto there = [&](int32_t e) { return r.game.ents[static_cast<size_t>(e)].r.linked; };
  for (const RtcwDoorPart& d : r.door_parts.parts)
    if (d.key != kRtcwDoorKeyNone && d.state == RtcwDoorState::kShut && there(d.entity))
      out.push_back(d.entity);
  for (const RtcwBreakable& b : r.breaks.all)
    if (b.state == RtcwBreakState::kWhole && there(b.entity) &&
        (r.game.sp[static_cast<size_t>(b.entity)].spawnflags & kBarsNothing) == 0)
      out.push_back(b.entity);
  return out;
}

RtcwBarred bars(const RtcwGameRules& r, int32_t entity) {
  constexpr size_t kMost = 128;
  RtcwBarred b;
  b.entity = entity;
  const RtcwEnt& e = r.game.ents[static_cast<size_t>(entity)];
  for (size_t w = 0; w < b.areas.size(); ++w)
    if (const RtcwBotWorld& world = r.campaign.worlds[w]; world.lib != nullptr)
      b.areas[w] = ge::gen3::aas_box_areas(*world.aas, e.r.absmin, e.r.absmax, kMost);
  return b;
}

// Every area of `list` in the map `w`, shut or opened.
void set_open(RtcwBotWorld& world, const std::vector<RtcwBarred>& list, size_t w, bool open) {
  for (const RtcwBarred& b : list)
    for (const int32_t area : b.areas[w]) ge::gen3::aas_open_area(world.lib->routes, area, open);
}

}  // namespace

void rtcw_campaign_bar_ground(RtcwGameRules& r) {
  std::vector<RtcwBarred>& barred = r.campaign.barred;
  const std::vector<int32_t> now = standing(r);
  if (std::ranges::equal(now, barred, {}, {}, &RtcwBarred::entity)) return;
  std::vector<RtcwBarred> gone, kept;
  for (RtcwBarred& b : barred) {
    const bool stands = std::ranges::find(now, b.entity) != now.end();
    (stands ? kept : gone).push_back(std::move(b));
  }
  barred.clear();
  for (const int32_t e : now) {
    const auto was = std::ranges::find(kept, e, &RtcwBarred::entity);
    barred.push_back(was != kept.end() ? std::move(*was) : bars(r, e));
  }
  for (size_t w = 0; w < r.campaign.worlds.size(); ++w) {
    RtcwBotWorld& world = r.campaign.worlds[w];
    if (world.lib == nullptr) continue;
    set_open(world, gone, w, true);
    set_open(world, barred, w, false);  // said again: two may bar one area
  }
}

}  // namespace shooters_edge::server
