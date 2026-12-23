// What a step of the plan means in the level, and when it is done (rtcw_tester_step.hpp).
//
// ge:summary The tester's step under way: the entity it names, the box he goes to and what ends it
// ge:keywords rtcw tester plan step goal trigger switch use-area breakable alarm-box done
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#include "shooters_edge/rtcw/server/rtcw_tester_step.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_hints.hpp"

namespace shooters_edge::server {
namespace {

using Goal = RtcwTesterGoal;

constexpr float kAboard = 200;  // from where a ride ends, across: he is still on what carries him
constexpr int32_t kSpentMs = 60'000;    // an area that rests so long is not pressed twice
constexpr int32_t kNotHereMs = 20'000;  // of waiting for one who sleeps, with no place to wait at

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

// The unseen use area `entity`; null when it is none.
const RtcwSwitch* area_of(const RtcwGameRules& r, int32_t entity) {
  if (r.game.sp[size_t(entity)].class_name != "func_invisible_user") return nullptr;
  const auto found = std::ranges::find(r.switches.all, entity, &RtcwSwitch::entity);
  return found == r.switches.all.end() ? nullptr : &*found;
}

bool is_alarm(const RtcwSpEntity& e) { return e.class_name == "alarm_box"; }

bool is_breakable(const RtcwSpEntity& e) { return e.class_name == "func_explosive" || is_alarm(e); }

// A button behind a use area of its own is pressed through that area.
int32_t pressed_through(const RtcwGameRules& r, const RtcwSpEntity& button) {
  if (button.class_name != "func_button" || button.target_name.empty()) return button.number;
  for (const RtcwSpEntity& e : r.game.sp)
    if (e.number >= 0 && e.class_name == "func_invisible_user" && e.target == button.target_name &&
        r.game.ents[size_t(e.number)].r.linked)
      return e.number;
  return button.number;
}

// The character of the plan's name; null for none.
const RtcwCampaignCast* wanted(const RtcwGameRules& r, const RtcwTesterStep& s) {
  for (const RtcwCampaignCast& c : r.campaign.casts)
    if (c.name == s.name) return &c;
  return nullptr;
}

// The entity of the plan's name: a trigger by what it sets off (one that is awake before one that
// sleeps, and of two the one by the step's place), a switch and what breaks by that too, a lift by
// its script's, another by its own name.
int32_t named(const RtcwGameRules& r, const RtcwTesterStep& s) {
  constexpr float kAsleep = 1e6f;  // behind every one that is awake
  int32_t best = -1;
  float least = std::numeric_limits<float>::max();
  for (const RtcwSpEntity& e : r.game.sp) {
    if (e.number < 0 || !rtcw_step_names(s, e)) continue;
    const RtcwShared& box = r.game.ents[size_t(e.number)].r;
    const float away =
        (box.linked ? 0 : kAsleep) +
        (rtcw_step_anywhere(s) ? 0 : sh::length((box.absmin + box.absmax) * 0.5f - s.at));
    if (away >= least) continue;
    least = away;
    best = box.linked ? pressed_through(r, e) : e.number;
  }
  return best;
}

// A box of less than nothing: his own meets it only when his middle is within a few units of `at`.
RtcwTesterAim right_on(sh::Vec3f at) { return rtcw_aim_about(at, -12); }

bool placed(const RtcwTesterStep& s) {
  return s.goal == Goal::kPlace || s.goal == Goal::kRide || s.goal == Goal::kHunt;
}

bool manner(const RtcwTesterStep& s) {
  return s.goal == Goal::kQuiet || s.goal == Goal::kLoud || s.goal == Goal::kInHaste;
}

// Whether the player touches the trigger `entity`; `to` is where he makes for.
bool sets_off(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t entity,
              RtcwTesterAim& to) {
  const RtcwEnt& trigger = r.game.ents[size_t(entity)];
  to = {trigger.r.absmin, trigger.r.absmax, entity};
  const sh::Vec3f here = vec(ps.origin);
  return trigger.r.linked && ge::gen3::space_contact_capsule(r.space, here + vec(ps.mins),
                                                             here + vec(ps.maxs), trigger);
}

// Whether what the plan names is broken: gone, or an alarm's box a wreck.
bool broken(const RtcwGameRules& r, int32_t entity) {
  constexpr int32_t kWrecked = 2;
  const RtcwEnt& e = r.game.ents[size_t(entity)];
  return !e.r.linked || (is_alarm(r.game.sp[size_t(entity)]) && e.s.frame == kWrecked);
}

// Whether the one the step is after is dead, and where to go for him. One who is not in the level
// yet, or sleeps, is awaited at the step's place.
bool fallen(const RtcwGameRules& r, const RtcwTesterStep& s, int32_t& entity, RtcwTesterAim& to) {
  const RtcwCampaignCast* who = wanted(r, s);
  entity = who == nullptr ? -1 : who->slot;
  if (who == nullptr) return true;
  to = right_on(s.at);
  if (entity < 0) return false;
  const RtcwShared& box = r.game.ents[size_t(entity)].r;
  if (s.goal == Goal::kKill && box.linked) to = rtcw_aim_about(box.origin, 18);
  return r.game.clients[size_t(entity)].stats[gc::kRtcwStatHealth] <= 0;
}

}  // namespace

bool rtcw_is_switch(const RtcwSpEntity& e) {
  return e.class_name == "func_invisible_user" || e.class_name == "func_button";
}

bool rtcw_switch_works(const RtcwGameRules& r, int32_t entity) {
  const RtcwSwitch* area = area_of(r, entity);
  return area == nullptr || (area->on && r.game.level_time > area->rest_ms);
}

bool rtcw_step_after_one(const RtcwTesterStep& s) {
  return s.goal == Goal::kKill || s.goal == Goal::kSnipe;
}

bool rtcw_step_anywhere(const RtcwTesterStep& s) {
  return s.at.x == 0 && s.at.y == 0 && s.at.z == 0;
}

bool rtcw_step_names(const RtcwTesterStep& s, const RtcwSpEntity& e) {
  if (s.goal == Goal::kTrigger || s.goal == Goal::kDrop)
    return e.class_name == "ai_trigger" && e.target == s.name;
  if (s.goal == Goal::kBoard) return e.script_name == s.name;
  return e.target_name == s.name || ((rtcw_is_switch(e) || is_breakable(e)) && e.target == s.name);
}

RtcwTesterAim rtcw_aim_about(sh::Vec3f at, float wide) {
  return {at - sh::Vec3f{wide, wide, 8}, at + sh::Vec3f{wide, wide, 8}};
}

void rtcw_check_plan(const RtcwGameRules& r, RtcwTester& t) {
  if (std::exchange(t.checked, true)) return;
  for (const RtcwTesterStep& s : t.plan)
    if (rtcw_step_after_one(s) ? wanted(r, s) == nullptr
                               : !placed(s) && !manner(s) && named(r, s) < 0) {
      t.fault = "the level has nothing of the name ";
      t.fault += s.name;
    }
}

bool rtcw_step_under_way(const RtcwGameRules& r, RtcwTester& t, const gc::RtcwPlayerState& ps,
                         RtcwTesterAim& to, int32_t& entity) {
  while (t.step < t.plan.size()) {
    const RtcwTesterStep& s = t.plan[t.step];
    entity = placed(s) || manner(s) ? -1 : named(r, s);
    bool done = false;
    to = rtcw_aim_about(s.at);
    if (manner(s)) {
      t.manner = s.goal == Goal::kQuiet     ? RtcwTesterManner::kQuiet
                 : s.goal == Goal::kInHaste ? RtcwTesterManner::kInHaste
                                            : RtcwTesterManner::kLoud;
      done = true;
    } else if (rtcw_step_after_one(s)) {
      done = fallen(r, s, entity, to);
      // A tough one is got on with as long as he weakens.
      const int32_t left =
          entity < 0 ? 0 : r.game.clients[size_t(entity)].stats[gc::kRtcwStatHealth];
      if (left > 0 && (t.prey_health == 0 || left < t.prey_health)) {
        t.prey_health = left;
        t.step_since = r.game.level_time;
      }
      // One the level took away again, or never sends him.
      done |= rtcw_step_anywhere(s) && r.game.level_time - t.step_since > kNotHereMs &&
              (entity < 0 || !r.game.ents[size_t(entity)].r.linked);
    } else if (s.goal == Goal::kHunt) {
      done = (r.campaign.mission.met & (1U << uint32_t(s.objective - 1))) != 0;
      to = rtcw_aim_about(vec(ps.origin));
    } else if (placed(s)) {
      // A ride is over when what carries him is level with where it ends, wherever on it he is.
      const sh::Vec3f left = vec(ps.origin) - s.at;
      done = s.goal == Goal::kRide
                 ? sh::length({left.x, left.y, 0}) < kAboard && std::fabs(left.z) < kRtcwLevel
                 : sh::length(left) < kRtcwThere;
      if (s.stays_ms > 0) {
        if (done && t.there_since < 0) t.there_since = r.game.level_time;
        if (sh::length({left.x, left.y, 0}) > kRtcwThere) t.there_since = -1;
        done = t.there_since >= 0 && r.game.level_time - t.there_since >= s.stays_ms;
      }
    } else if (entity < 0 || (t.awake >= 0 && !r.game.ents[size_t(t.awake)].r.linked)) {
      done = true;  // set off already on his way, and gone, though another of its name still waits
    } else {
      const RtcwShared& box = r.game.ents[size_t(entity)].r;
      const RtcwDoorPart* part = rtcw_door_of(r.door_parts, entity);
      if (s.goal == Goal::kTrigger || s.goal == Goal::kDrop) {
        // One that goes off but once is gone the moment he is in it.
        done = sets_off(r, ps, entity, to);
        t.awake = box.linked ? entity : -1;
      } else if (s.goal == Goal::kBreak) {
        done = broken(r, entity);
        to = right_on(s.at);
      } else if (s.goal == Goal::kBoard) {
        done = ps.ground_entity == entity && sh::length(vec(ps.origin) - s.at) < kRtcwThere;
        to = right_on(s.at);
      } else {
        // A door is gone through, and so opened; a switch is stood beside.
        const bool door = part != nullptr && !rtcw_is_switch(r.game.sp[size_t(entity)]);
        // Another of the same target does as well.
        const bool by_another = t.used >= 0 && rtcw_step_names(s, r.game.sp[size_t(t.used)]);
        const RtcwSwitch* area = area_of(r, by_another ? t.used : entity);
        const bool his = t.goal_pressed_ms >= t.step_since;
        // One that rests for good was pressed, though on his way to another beside it.
        const bool spent = area != nullptr && area->rest_ms - r.game.level_time > kSpentMs;
        const bool pressed = area != nullptr ? spent || (his && area->rest_ms >= t.goal_pressed_ms)
                                             : by_another || t.used == entity;
        // A button that something stands before comes out again, and has set nothing off.
        const RtcwDoorPart* button = rtcw_door_of(r.door_parts, by_another ? t.used : entity);
        const bool in = button == nullptr || rtcw_stands_open(r, *button);
        done = door ? part->state != RtcwDoorState::kShut : pressed && in;
        const float by = door ? 0 : kRtcwBeside;
        if (rtcw_step_anywhere(s))
          to = {box.absmin - sh::Vec3f{by, by, by}, box.absmax + sh::Vec3f{by, by, by}, -1,
                door ? -1 : entity};
      }
    }
    if (!done) return true;
    if (t.goes_back_to == 0) t.step_ms.push_back(r.game.level_time);
    t.step_since = r.game.level_time;
    t.hunts_until = t.prey_health = 0;
    t.awake = t.there_since = -1;
    ++t.step;
    t.charge = -1;  // he was after it to open a way, and is through
    t.lost_running = 0;
    if (s.goal == Goal::kRide && t.goes_back_to > 0) t.step = std::exchange(t.goes_back_to, 0);
  }
  return false;
}

bool rtcw_step_rides_again(RtcwTester& t, int32_t now, sh::Vec3f at) {
  size_t ride = std::min(t.step, t.plan.size() - 1);
  while (ride > 0 && t.plan[ride].goal != Goal::kRide) --ride;
  if (ride == 0 || ride == t.step || !placed(t.plan[ride - 1])) return false;
  const float began = t.plan[ride - 1].at.z, ended = t.plan[ride].at.z;
  if (std::fabs(at.z - ended) < std::fabs(at.z - began)) return false;
  if (t.goes_back_to == 0) t.goes_back_to = t.step;
  t.step = ride - 1;
  t.step_since = now;
  return true;
}

}  // namespace shooters_edge::server
