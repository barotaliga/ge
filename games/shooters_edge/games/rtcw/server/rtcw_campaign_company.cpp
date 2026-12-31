// A single player character in company (rtcw_campaign_company.hpp).
//
// ge:summary Return to Castle Wolfenstein's characters following a leader, and the player's orders
// ge:keywords rtcw campaign leader follower order activate company
// ge:skill shooter
// ge:test tests/rtcw_campaign_company_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_company.hpp"

#include <algorithm>
#include <utility>

#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_voice.hpp"

namespace shooters_edge::server {

namespace {

using A = gc::RtcwCastAttribute;
using Sound = gc::RtcwCastSound;

RtcwCompany& company(const RtcwThinker& t) { return t.c.company[t.at()]; }

bool friendly(int32_t team) {
  return team == static_cast<int32_t>(gc::RtcwCastTeam::kAllies) ||
         team == static_cast<int32_t>(gc::RtcwCastTeam::kNeutral);
}

// Whether `leader` has as many followers as it may.
bool has_enough(const RtcwThinker& t, int32_t leader) {
  constexpr int kMost = 3;
  int count = 0;
  for (const RtcwWatchBody& b : t.ear.bodies) {
    const auto s = static_cast<size_t>(&b - t.ear.bodies.data());
    if (s != t.at() && b.thinks && b.health > 0 && t.c.company[s].leader == leader) ++count;
  }
  return count >= kMost;
}

// What it does about an order, and the word it gives with it.
Sound answer(const RtcwThinker& t, int32_t by) {
  constexpr float kAbout = 128;
  RtcwCompany& mine = company(t);
  RtcwCastThink& think = t.think();
  const bool busy = t.cast.script >= 0 &&
                    t.c.scripts[static_cast<size_t>(t.cast.script)].script.status.run.event >= 0;
  if (busy) return Sound::kOrdersDeny;
  if (mine.leader == by) {
    mine.leader = -1;
    think.place = t.origin();
    rtcw_cast_chase_start(think, kRtcwFollowsPlace, kAbout, true);
    return Sound::kStay;
  }
  if (has_enough(t, by)) return Sound::kOrdersDeny;
  think.follow = -1;
  mine.leader = by;
  return Sound::kFollow;
}

}  // namespace

void rtcw_campaign_order(const RtcwThinker& t, int32_t by) {
  constexpr int32_t kAgainMs = 1000;
  RtcwCompany& mine = company(t);
  const int32_t team = t.ps().team;
  if (!friendly(team) || mine.asked_at > t.now() - kAgainMs) return;
  mine.asked_at = t.now();
  const auto told = [&] {
    return t.ear.event(t.ear.ctx, t.slot, RtcwCastEvent::kActivate, rtcw_campaign_name_of(t.c, by))
        .denied;
  };
  const bool foe = !rtcw_cast_same_side(team, t.ear.bodies[static_cast<size_t>(by)].team,
                                        (t.seen(by).marks & kRtcwSeenEnemy) != 0);
  if (told() || foe) return;
  const Sound says = answer(t, by);
  // words its script gave it to say just now stand for its own
  const std::vector<RtcwAnimSound>& sounds = t.game.anims.sounds;
  if (std::none_of(sounds.begin(), sounds.end(),
                   [&](const RtcwAnimSound& s) { return s.slot == t.slot; }))
    rtcw_campaign_voice(t.game, t.c, t.slot, says);
}

bool rtcw_campaign_led(const RtcwThinker& t) { return company(t).leader >= 0; }

bool rtcw_campaign_left_behind(const RtcwThinker& t) {
  const int32_t leader = company(t).leader;
  return leader >= 0 && sh::length(t.game.ents[static_cast<size_t>(leader)].r.origin - t.origin()) >
                            kRtcwLeaderFar;
}

bool rtcw_campaign_catches_up(const RtcwThinker& t) {
  constexpr float kNearEnough = 240;
  if (!rtcw_campaign_left_behind(t)) return false;
  rtcw_cast_chase_start(t.think(), company(t).leader, kNearEnough, true);
  rtcw_cast_turned(t.think(), t.c.moves[t.at()], t.now());
  return true;
}

bool rtcw_campaign_closes_up(const RtcwThinker& t, float distance) {
  constexpr float kClose = 64, kCrouches = 0.1F;
  constexpr int32_t kDownMs = 1000;
  if (distance < kClose || t.game.space == nullptr) return false;
  const int32_t leader = company(t).leader;
  const gc::RtcwPlayerState& ps = t.ps();
  const RtcwTrace way = ge::gen3::space_trace(
      *t.game.space, t.game.ents.data(), t.origin(), {ps.mins[0], ps.mins[1], ps.mins[2]},
      {ps.maxs[0], ps.maxs[1], ps.maxs[2]}, t.game.ents[static_cast<size_t>(leader)].r.origin,
      t.slot, gc::kRtcwMaskPlayerSolid);
  if (way.entity != leader) return false;
  if (t.attribute(A::kAttackCrouch) > kCrouches) t.fight().crouch_until = t.now() + kDownMs;
  return true;
}

void rtcw_campaign_lets_be(const RtcwThinker& t) {
  constexpr float kCrouches = 0.5F;
  constexpr int32_t kDownMs = 1000;
  t.mood().last_enemy = std::exchange(t.mood().enemy, -1);
  if (t.attribute(A::kAttackCrouch) > kCrouches) t.fight().crouch_until = t.now() + kDownMs;
}

}  // namespace shooters_edge::server
