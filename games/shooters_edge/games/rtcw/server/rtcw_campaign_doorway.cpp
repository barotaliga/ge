// A single player character waiting for a door (rtcw_campaign_doorway.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters waiting beside a door for it to open
// ge:keywords rtcw campaign doorway ai_marker trigger_aidoor wait-for-door
// ge:skill shooter
// ge:test tests/rtcw_campaign_company_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_doorway.hpp"

#include <algorithm>

#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_cover.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"

namespace shooters_edge::server {

namespace {

sh::Vec3f vec(const float v[3]) { return {v[0], v[1], v[2]}; }

// It walks away from the door.
bool leaves(const RtcwGame& game, int32_t slot, int32_t door) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const RtcwEnt& e = game.ents[static_cast<size_t>(door)];
  const sh::Vec3f middle = e.r.origin + (e.r.mins + e.r.maxs) * 0.5F;
  return sh::length(vec(ps.velocity)) > 1 && sh::dot(vec(ps.velocity), middle - vec(ps.origin)) < 0;
}

// Whether the body in `slot` has room at `at` and a straight way there, over a step's height.
bool can_stand(const RtcwGame& game, int32_t slot, sh::Vec3f at) {
  constexpr float kStep = 16;
  if (game.space == nullptr) return true;
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f lo = vec(ps.mins), hi = vec(ps.maxs), step{0, 0, kStep};
  const auto sweep = [&](sh::Vec3f from, sh::Vec3f mins) {
    return ge::gen3::space_trace(*game.space, game.ents.data(), from, mins, hi, at, slot,
                                 gc::kRtcwMaskPlayerSolid);
  };
  return !sweep(at, lo).start_solid && sweep(vec(ps.origin), lo + step).fraction >= 1;
}

bool waited_at(const RtcwCampaign& c, int32_t marker) {
  for (size_t s = 1; s < c.doorways.size(); ++s)
    if (c.cast_in[s] >= 0 && c.thinks[s].func == RtcwCastFunc::kDoorway &&
        c.doorways[s].marker == marker)
      return true;
  return false;
}

// What of a character's doings a door may hold up.
bool may_wait(RtcwCastFunc f) {
  using F = RtcwCastFunc;
  constexpr F kMay[] = {F::kIdle,         F::kChase,  F::kChaseIdle,   F::kInspectFriend,
                        F::kInspectNoise, F::kBattle, F::kBattleChase, F::kTakeCover,
                        F::kHunt,         F::kAmbush, F::kFlush};
  return std::find(std::begin(kMay), std::end(kMay), f) != std::end(kMay);
}

bool at_rest(const RtcwEnt& e) {
  return e.s.pos.kind == gc::kRtcwTrStationary && e.s.apos.kind == gc::kRtcwTrStationary;
}

// Back to what it was at, this very frame.
void takes_up(const RtcwThinker& t) {
  const RtcwCastFunc was = t.c.doorways[t.at()].resume;
  t.think().func = was == RtcwCastFunc::kBattleChase ? RtcwCastFunc::kBattle : was;
  rtcw_campaign_think(t.game, t.c, t.cast, t.slot, t.ear);
}

}  // namespace

void rtcw_campaign_at_door(const RtcwGame& game, RtcwCampaign& campaign, int32_t slot,
                           const RtcwDoorAhead& ahead) {
  RtcwCampaign& c = campaign;
  if (slot <= 0 || slot >= kRtcwWatchSlots || c.cast_in[static_cast<size_t>(slot)] < 0) return;
  c.uses.push_back({ahead.door, slot});
  const bool for_it = ahead.ready || ahead.user == slot;
  if ((for_it && !ahead.left_alone) || ahead.area.empty()) return;
  if (c.thinks[static_cast<size_t>(slot)].func == RtcwCastFunc::kDoorway ||
      leaves(game, slot, ahead.door))
    return;
  for (const RtcwSpEntity& e : game.sp) {
    if (e.number < 0 || e.target.empty() || !ge::gen3::same_word(e.target, ahead.area)) continue;
    if (waited_at(c, e.number) || !can_stand(game, slot, {e.origin[0], e.origin[1], e.origin[2]}))
      continue;
    RtcwDoorway& d = c.doorways[static_cast<size_t>(slot)];
    d.marker = e.number;
    d.door = ahead.door;
    d.asked_at = game.level_time;
    return;
  }
}

bool rtcw_campaign_turns_to_doorway(const RtcwThinker& t) {
  constexpr int32_t kLatelyMs = 100;
  RtcwDoorway& d = t.c.doorways[t.at()];
  const RtcwCastFunc func = t.think().func;
  if (d.asked_at <= t.now() - kLatelyMs || !may_wait(func)) return false;
  d.asked_at = kRtcwNever;
  d.resume = func;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kDoorway);
  return true;
}

void rtcw_campaign_doorway(const RtcwThinker& t) {
  constexpr float kThere = 12;
  const RtcwDoorway& d = t.c.doorways[t.at()];
  if (at_rest(t.game.ents[static_cast<size_t>(d.door)])) return takes_up(t);
  if (t.mood().enemy >= 0) rtcw_campaign_attack(t);
  const RtcwSpEntity& e = t.game.sp[static_cast<size_t>(d.marker)];
  const sh::Vec3f to{e.origin[0], e.origin[1], e.origin[2]};
  const float left = sh::length(to - t.origin());
  if (left < kThere) {
    rtcw_campaign_move_aside(t);
    return;
  }
  if (!rtcw_campaign_move_to(t, to, d.marker)) return takes_up(t);
  if (t.think().reach > 0) rtcw_campaign_slow_for(t, left, t.think().reach);
  rtcw_campaign_idle_reload(t);
}

}  // namespace shooters_edge::server
