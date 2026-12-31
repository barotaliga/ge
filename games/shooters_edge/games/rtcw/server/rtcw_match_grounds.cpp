// Return to Castle Wolfenstein's objective grounds (rtcw_match_grounds.hpp).
//
// ge:summary Return to Castle Wolfenstein's objective grounds spawned, marked, met and blown up
// ge:keywords rtcw match trigger_objective_info objective-ground explosive-indicator config-text
// ge:skill shooter
// ge:test tests/rtcw_match_tools_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kTypeGround = 13, kTypeMark = 14;  // multiplayer's own
constexpr int32_t kTextGrounds = 848;
constexpr size_t kMostGrounds = 16;

bool meets(const RtcwEnt& e, sh::Vec3f lo, sh::Vec3f hi) {
  for (int i = 0; i < 3; ++i)
    if (e.r.absmin[i] > hi[i] || e.r.absmax[i] < lo[i]) return false;
  return true;
}

// The ground is no more: no one is told they are in it.
void take_away(RtcwGameRules& r, RtcwGround& g) {
  RtcwEnt& e = r.game.ents[size_t(g.entity)];
  if (e.r.linked) ge::gen3::space_unlink(r.space, e);
  r.game.sp[size_t(g.entity)].number = -1;
  if (g.mark >= 0) rtcw_give_back(r, std::exchange(g.mark, -1));
  g.gone = true;
}

}  // namespace

bool rtcw_ground_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kAxis = 1, kAllies = 2;
  if (e.spawn != kRtcwSpawnTriggerObjectiveInfo) return false;
  std::vector<RtcwGround>& all = r.match.grounds;
  if (all.size() == kMostGrounds) {
    r.printed.append("this map names more than " + std::to_string(kMostGrounds) +
                     " objectives' grounds; the rest are left out\n");
    return true;
  }
  RtcwGround g{.entity = e.number, .name = e.track, .target = e.target};
  if ((e.spawnflags & kAxis) != 0)
    g.side = kRtcwTeamAxis;
  else if ((e.spawnflags & kAllies) != 0)
    g.side = kRtcwTeamAllies;
  g.worth = std::atoi(std::string(rtcw_sp_spawn_value(e.pairs, "score", "0")).c_str());
  // One retail map forgot to say what its last objective is worth.
  constexpr int32_t kSubmarine = 15;
  if (r.set.map_name == "mp_sub" && ge::gen3::same_word(g.name, "the Axis Submarine"))
    g.worth = kSubmarine;
  const auto n = int32_t(all.size());
  rtcw_set_text(r, kTextGrounds + n, g.name);
  RtcwEnt& ent = r.game.ents[size_t(e.number)];
  ent.s.type = kTypeGround;
  ent.s.team = n;
  ent.r.sv_flags &= ~kRtcwSvNoClient;
  all.push_back(std::move(g));
  return true;
}

void rtcw_grounds_marked(RtcwGameRules& r) {
  for (RtcwGround& g : r.match.grounds) {
    if (g.side == 0) continue;
    const RtcwEnt& ground = r.game.ents[size_t(g.entity)];
    const sh::Vec3f middle = (ground.r.mins + ground.r.maxs) * 0.5f;
    RtcwEnt& e = rtcw_borrow(r);
    g.mark = e.s.number;
    e.s.type = kTypeMark;
    e.s.team = g.side;
    e.r.owner = g.entity;
    e.r.sv_flags = kRtcwSvBroadcast;
    for (int i = 0; i < 3; ++i) e.s.pos.base[i] = std::trunc(middle[i]);
    ge::gen3::space_link(r.space, e);
  }
}

void rtcw_ground_removed(RtcwGameRules& r, int32_t entity) {
  for (RtcwGround& g : r.match.grounds)
    if (g.entity == entity && !g.gone) take_away(r, g);
}

std::vector<size_t> rtcw_grounds_in(const RtcwGameRules& r, sh::Vec3f lo, sh::Vec3f hi) {
  std::vector<size_t> met;
  for (size_t i = 0; i < r.match.grounds.size(); ++i) {
    const RtcwGround& g = r.match.grounds[i];
    if (!g.gone && g.side != 0 && meets(r.game.ents[size_t(g.entity)], lo, hi)) met.push_back(i);
  }
  return met;
}

void rtcw_grounds_blown(RtcwGameRules& r, sh::Vec3f lo, sh::Vec3f hi, int32_t team,
                        int32_t planter) {
  for (const size_t i : rtcw_grounds_in(r, lo, hi)) {
    RtcwGround& g = r.match.grounds[i];
    if (g.side == team || g.target.empty()) continue;
    // What it uses may burst in turn, but no dynamite: the list of grounds stays as it is.
    take_away(r, g);
    rtcw_use_named(r, g.target, -1, planter);
    if (planter >= 0 && size_t(planter) < r.seats.size() && r.seats[size_t(planter)].team == team)
      rtcw_match_score(r, planter, g.worth);
  }
}

}  // namespace shooters_edge::server
