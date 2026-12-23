// The step of the plan under way: what of the level its name means, where he goes for it, and
// whether it is done.
//
// - **What** a step names (`rtcw_step_names`): a trigger by what it sets off, a switch and what
//   breaks by its target too, a lift by its script, a door by its own name; of two, the one awake
//   and nearest to the step's place.
// - **Where** he goes is a box (`RtcwTesterAim`): the trigger's own, or a small one about a place.
// - **Done** steps are left behind (`rtcw_step_under_way`), any number of them in one look.
//
// ge:summary The tester's step under way: what its name means in the level, where it is, when done
// ge:keywords rtcw tester plan step goal trigger switch use-area breakable aim-box done
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace shooters_edge::server {

inline constexpr float kRtcwBeside = 40;  // units from a switch he can press it from
inline constexpr float kRtcwThere = 40;   // and from a place that he is at it
inline constexpr float kRtcwLevel = 1;    // in height, for what stops beside a floor

// Where he goes, as a box: a trigger's own, or a small one about a place.
struct RtcwTesterAim {
  sh::Vec3f lo, hi;
  int32_t trigger = -1;          // and he must touch this one, which may fill but a part of its box
  int32_t handled = -1;          // a switch, which he must see from there
  float most_s = sb::kWayNever;  // and no way longer than this will do
};
RtcwTesterAim rtcw_aim_about(sh::Vec3f at, float wide = 8);

bool rtcw_is_switch(const RtcwSpEntity& e);
// Whether a hand on the switch `entity` does something now: a use area may be off, or rest.
bool rtcw_switch_works(const RtcwGameRules& r, int32_t entity);
// Whether the step is one enemy's death.
bool rtcw_step_after_one(const RtcwTesterStep& s);
// Whether anywhere beside the thing the step names will do.
bool rtcw_step_anywhere(const RtcwTesterStep& s);
// Whether `e` is what the step names.
bool rtcw_step_names(const RtcwTesterStep& s, const RtcwSpEntity& e);

// Everything the plan names must be in the level as he begins it, or `t.fault` says what is not.
void rtcw_check_plan(const RtcwGameRules& r, RtcwTester& t);
// Where the step under way is, and its entity (-1 for a place); false when the plan is through.
// Steps done are left behind.
bool rtcw_step_under_way(const RtcwGameRules& r, RtcwTester& t, const gc::RtcwPlayerState& ps,
                         RtcwTesterAim& to, int32_t& entity);
// No way leads on, and he is back where his last ride began: he takes it again, and then goes on
// with the step he was at. False when that is not so.
bool rtcw_step_rides_again(RtcwTester& t, int32_t now, sh::Vec3f at);

}  // namespace shooters_edge::server
