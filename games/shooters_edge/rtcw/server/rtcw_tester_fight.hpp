// THE TESTER'S FIGHTING (rtcw_tester.hpp): whom he fights, with what, where he aims and when he
// shoots. Everything here reads the level as it stands and keeps nothing.
//
// - **Whom** (`rtcw_tester_foe`): the nearest living enemy whose head or chest his eye has a clear
//   line to, one at a mounted gun as if he stood much nearer, the one he fights already a little.
//   He aims at the head where it shows and the gun finds heads, at the chest else.
// - **With what** (`rtcw_tester_gun`): the best gun with rounds left for the distance: what fires
//   fast near by, what shoots true far off. He keeps a gun over the ground between the two. For
//   one who takes more than a clip there are heavier ones: a rocket from far enough, the venom.
// - **When** (`rtcw_tester_shoots`): once the shot along his view meets the enemy and does not
//   stray past a body's width on the way there; his aim settles between bursts at long range.
// - **Out of sight** (`rtcw_tester_hides`): with an empty clip, or badly hurt, before an enemy he
//   goes to the nearest place none of them sees, reloads there, and comes out again. Hurt alone, he
//   hides at most `kHideMs`, and not again for a while.
// - **Out of the way** (`rtcw_tester_dodges`): he steps aside from a rocket that comes at him, and
//   away from what lies near and is about to burst.
//
// ge:summary Return to Castle Wolfenstein's tester's fighting: the enemy, the gun, the shot
// ge:keywords rtcw tester fight enemy target head-shot aim stray burst gun-by-distance mounted-gun
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

struct RtcwTester;

struct RtcwTesterFoe {
  int32_t slot = -1;  // the client slot; -1 none
  bool head = false;  // he aims at the head
  sh::Vec3f aim;      // where to shoot him
  float away = 0;     // from the eye
};

// Whether he has a gun for the rounds of `weapon`, and few of them left.
bool rtcw_tester_runs_low(const gc::RtcwPlayerState& ps, int32_t weapon);

// The player's eye.
sh::Vec3f rtcw_tester_eye(const ge::classic::RtcwPlayerState& ps);
// The enemy the player in `slot` fights now; `before` is the one he fought last.
RtcwTesterFoe rtcw_tester_foe(const RtcwGameRules& r, int32_t slot, int32_t before);
// The eyes of every enemy with a clear line to the player in `slot`.
std::vector<sh::Vec3f> rtcw_tester_watchers(const RtcwGameRules& r, int32_t slot);
// The weapon to fight one who has `health` left with at `away` units; the knife when no gun has
// rounds.
int32_t rtcw_tester_gun(const ge::classic::RtcwPlayerState& ps, float away, int32_t health = 0);
// Whether the weapon is looked through a scope: he stands still for it.
bool rtcw_tester_scoped(int32_t weapon);
// Whether a shot of the player in `slot` at `at` meets `entity`, or nothing before it.
bool rtcw_tester_clear(const RtcwGameRules& r, int32_t slot, sh::Vec3f at, int32_t entity);
// Whether he would still have him in sight crouched.
bool rtcw_tester_low_enough(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe);
// Whether to pull the trigger with the view at `view` (degrees).
bool rtcw_tester_shoots(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                        sh::Vec3f view);
// The charge nearest to the player in `slot` (a barrel, a tank) that brings down a wall nothing of
// his can break, and in `at` where to shoot it; -1 when there is none.
int32_t rtcw_tester_charge(const RtcwGameRules& r, int32_t slot, sh::Vec3f& at);
// The way out from before what flies at the player in `slot` or is about to burst by him; no way at
// all when nothing does.
sh::Vec3f rtcw_tester_dodges(const RtcwGameRules& r, int32_t slot);
// Whether the player keeps out of sight now; `t.hide_at` is where.
bool rtcw_tester_hides(const RtcwGameRules& r, RtcwTester& t, int32_t slot);
// Whether the gun in his hands is short of a full clip and he has rounds to fill it.
bool rtcw_tester_reloads(const ge::classic::RtcwPlayerState& ps);
// Whether that clip is under half full.
bool rtcw_tester_low(const ge::classic::RtcwPlayerState& ps);
// Whether that clip has nothing left in it.
bool rtcw_tester_empty(const ge::classic::RtcwPlayerState& ps);

}  // namespace shooters_edge::server
