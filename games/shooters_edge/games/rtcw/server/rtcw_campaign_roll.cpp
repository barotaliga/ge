// Single player characters rolling, diving and tumbling in a fight (rtcw_campaign_roll.hpp).
//
// ge:summary Return to Castle Wolfenstein's roll, dive and tumble: whether, which way, how long
// ge:keywords rtcw cast roll dodge evade dive tumble flip elite-guard
// ge:skill shooter
// ge:test tests/rtcw_campaign_roll_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_roll.hpp"

#include "gen3/aas_route.hpp"
#include "gen3/angles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_cover.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"

namespace shooters_edge::server {

namespace {

using A = gc::RtcwCastAttribute;

// How its clip plays: held a little past its end, or as it is.
enum class Clip : uint8_t { kHeld, kPlain };

// `event`'s clip on its body, facing `way`, its fire held until just before the end: false when it
// has none now.
bool goes_down(const RtcwThinker& t, sh::Vec3f way, int32_t event, Clip how) {
  constexpr int32_t kHoldMs = 100, kFiresEarlyMs = 200;
  t.drive().ideal = ge::gen3::to_angles(way);
  int32_t ms = rtcw_anims_event(t.game.anims, t.ps(), event, false, true);
  if (ms < 0) return false;
  if (how == Clip::kHeld) {
    ms += kHoldMs;
    t.ps().legs_timer = t.ps().torso_timer = ms;
  }
  t.mood().hold_fire_until = t.now() + ms - kFiresEarlyMs;
  t.fight().rolled_at = t.now() + ms;
  return true;
}

// What it does from now on, and what it goes back to after.
void turns_to(const RtcwThinker& t, RtcwCastFunc func) {
  const RtcwCastFunc was = t.think().func;
  t.think().after = was == RtcwCastFunc::kBattleChase ? RtcwCastFunc::kBattle : was;
  rtcw_campaign_turn_to(t, func);
}

void goes_back(const RtcwThinker& t) {
  rtcw_campaign_turn_to(t, t.think().after);
  if (t.think().after == RtcwCastFunc::kTakeCover) return rtcw_campaign_take_cover(t);
  rtcw_campaign_battle(t);
}

void moves_on(const RtcwThinker& t, float speed) {
  if (t.bots().lib == nullptr) return;
  ge::gen3::bot_move(t.bots().lib->hands[t.at()], sh::angle_vectors(t.drive().ideal).forward,
                     speed);
}

// Whether it may throw itself along a run to `next` at all: rested, its arms free, the run clear,
// over the level's floor and at least `share` of its full speed's.
bool open_run(const RtcwThinker& t, const RtcwPredict& next, float share) {
  constexpr int32_t kRestMs = 800;
  constexpr float kAheadS = static_cast<float>(kRtcwEvadesAheadMs) / 1000;
  if (t.ps().torso_timer != 0 || t.c.dodged_at[t.at()] >= t.now() - kRestMs) return false;
  if (next.touch_count > 0 || next.ground != gc::kRtcwEntityWorld) return false;
  return sh::length(next.end - t.origin()) > kAheadS * share * t.attribute(A::kRunningSpeed);
}
constexpr float kFullRun = 0.98F, kFairRun = 0.9F;

bool script_under_way(const RtcwThinker& t) {
  return t.cast.script >= 0 &&
         t.c.scripts[static_cast<size_t>(t.cast.script)].script.status.run.event >= 0;
}

sh::Vec3f along(const RtcwThinker& t, const RtcwPredict& next) {
  sh::Vec3f way = next.end - t.origin();
  sh::normalize(way);
  return way;
}

// How long its bot map's way from `from` to `to` takes; -1 with no way.
int32_t way_time(const RtcwThinker& t, sh::Vec3f from, sh::Vec3f to) {
  RtcwBotWorld& w = t.bots();
  const int32_t start = rtcw_cast_point_area(*w.aas, from), end = rtcw_cast_point_area(*w.aas, to);
  int32_t time = 0, way = 0;
  const bool there =
      start != 0 && end != 0 &&
      ge::gen3::aas_route(w.lib->routes, start, &from, end, rtcw_cast_ways(), time, way);
  return there ? time : -1;
}

}  // namespace

uint32_t rtcw_campaign_evasions(const RtcwBodyAnims& anims, int32_t slot) {
  constexpr struct {
    int32_t event;
    uint32_t mark;
  } kMarks[] = {{gc::kRtcwEventRoll, gc::kRtcwCastRolls},
                {gc::kRtcwEventDive, gc::kRtcwCastDives},
                {gc::kRtcwEventFlip, gc::kRtcwCastFlips}};
  uint32_t marks = 0;
  for (const auto& m : kMarks)
    if (rtcw_anims_knows(anims, slot, m.event)) marks |= m.mark;
  return marks;
}

bool rtcw_campaign_dodges(const RtcwThinker& t) {
  constexpr int32_t kRestMs = 4000, kSideMs = 100, kRuns = 4, kRunMs = 200;
  constexpr float kFar = 0.8F, kLookS = 0.8F;  // of what its running speed would do in the time
  int32_t& last = t.c.dodged_at[t.at()];
  const gc::RtcwPlayerState& ps = t.ps();
  if (ps.weapon == 0 || ps.ground_entity != gc::kRtcwEntityWorld || last >= t.now() - kRestMs)
    return false;
  last = t.now();
  const int32_t enemy = t.mood().enemy;
  sh::Vec3f way = sh::angle_vectors(t.ear.bodies[static_cast<size_t>(enemy)].view).right;
  if (t.now() % (2 * kSideMs) < kSideMs) way = way * -1.0F;
  const RtcwPredict next =
      rtcw_campaign_swerve(t.game, t.c, t.slot, rtcw_campaign_hands_of(t.game, t.c, t.cast, t.slot),
                           way, kRuns, kRunMs, enemy);
  const bool down = static_cast<float>(ps.view_height) == ps.crouch_view_height;
  if (next.ground != gc::kRtcwEntityWorld ||
      sh::length(next.end - t.origin()) <= kLookS * t.attribute(A::kRunningSpeed) * kFar ||
      !rtcw_campaign_hits_from(t, enemy, next.end,
                               down ? ps.crouch_view_height : ps.stand_view_height))
    return false;
  t.fight().cover_at = 0;
  if (!goes_down(t, way, gc::kRtcwEventRoll, Clip::kHeld)) return false;
  turns_to(t, RtcwCastFunc::kRoll);
  rtcw_campaign_roll(t);
  return true;
}

bool rtcw_campaign_rolls_in(const RtcwThinker& t, const RtcwPredict& next) {
  constexpr float kCareful = 0.85F;
  const gc::RtcwPlayerState& ps = t.ps();
  if (!t.marked(gc::kRtcwCastRolls) || t.attribute(A::kTactical) <= kCareful ||
      ps.legs_timer != 0 || !open_run(t, next, kFullRun))
    return false;
  const bool down = t.fight().crouch_until > t.now();
  if (!rtcw_campaign_hits_from(t, t.mood().enemy, next.end,
                               down ? ps.crouch_view_height : ps.stand_view_height))
    return false;
  t.fight().cover_at = 0;
  if (!goes_down(t, along(t, next), gc::kRtcwEventRoll, Clip::kHeld)) return true;
  turns_to(t, RtcwCastFunc::kRoll);
  rtcw_campaign_roll(t);
  return true;
}

bool rtcw_campaign_dives(const RtcwThinker& t, const RtcwPredict& next) {
  const int32_t enemy = t.mood().enemy;
  if (!t.marked(gc::kRtcwCastDives) || !open_run(t, next, kFullRun) || script_under_way(t) ||
      rtcw_campaign_sees_from(t, {enemy, t.ear.bodies[static_cast<size_t>(enemy)].body.origin},
                              {t.slot, next.end}))
    return false;
  t.cover().has_place = false;
  rtcw_anims_tell(t.game.anims, t.slot, gc::kRtcwCondCrouching, 1);  // the low dive, not a leap
  if (!goes_down(t, along(t, next), gc::kRtcwEventDive, Clip::kPlain)) return true;
  turns_to(t, RtcwCastFunc::kRoll);
  rtcw_campaign_roll(t);
  return true;
}

RtcwTumble rtcw_campaign_tumbles(const RtcwThinker& t, const RtcwPredict& next, sh::Vec3f to) {
  constexpr int32_t kHoldsFireMs = 1200, kDownMs = 800;
  if (!t.marked(gc::kRtcwCastFlips) || t.bots().lib == nullptr || !open_run(t, next, kFairRun) ||
      script_under_way(t) || t.fight().crouch_until >= t.now())
    return RtcwTumble::kNo;
  const int32_t here = way_time(t, t.origin(), to), there = way_time(t, next.end, to);
  if (here < 0 || there < 0 || there >= here) return RtcwTumble::kCould;
  t.c.dodged_at[t.at()] = t.now();
  t.drive().ideal = ge::gen3::to_angles(along(t, next));
  t.mood().hold_fire_until = t.now() + kHoldsFireMs;
  // a figure marked for it with no clip only faces its way, its fire held
  if (rtcw_anims_event(t.game.anims, t.ps(), gc::kRtcwEventRoll, false, false) >= 0) {
    t.fight().crouch_until = t.now() + kDownMs;
    turns_to(t, RtcwCastFunc::kFlip);
    rtcw_campaign_flip(t);
  }
  return RtcwTumble::kGoes;
}

void rtcw_campaign_roll(const RtcwThinker& t) {
  constexpr int32_t kMovesMs = 1000, kDownMs = 500;
  constexpr float kSpeed = 300, kHurry = 1.5F;
  t.c.dodged_at[t.at()] = t.now();
  t.ps().entity_flags |= kRtcwFlagTurnsWhole;
  const bool has_enemy = t.mood().enemy >= 0;
  if (t.ps().torso_timer == 0) {
    if (t.fight().rolled_at < t.now()) return goes_back(t);
    if (has_enemy) rtcw_campaign_attack(t);
  }
  t.fight().crouch_until = t.now() + kDownMs;
  if (t.bots().lib != nullptr)
    ge::gen3::bot_act(t.bots().lib->hands[t.at()], ge::gen3::botact::kCrouch);
  if (t.think().changed_at > t.now() - kMovesMs) {
    moves_on(t, kSpeed);
    t.think().pace = kHurry;
  } else if (t.fight().cover_at > t.now()) {
    rtcw_campaign_take_place(t, t.origin());  // hidden here, or looked for anew once it is up
  } else if (has_enemy) {
    rtcw_campaign_attack(t);
  }
}

void rtcw_campaign_flip(const RtcwThinker& t) {
  constexpr float kSpeed = 400, kHurry = 1.5F;
  if (t.ps().torso_timer == 0) {
    t.fight().crouch_until = 0;
    return goes_back(t);
  }
  moves_on(t, kSpeed);
  if (t.fight().crouch_until > t.now()) t.think().pace = kHurry;
}

}  // namespace shooters_edge::server
