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
#include "shooters_edge/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

struct RtcwTester;

struct RtcwTesterFoe {
  int32_t slot = -1;    // the client slot; -1 none
  bool head = false;    // he aims at the head
  int32_t stands = 0;   // the health it has when whole
  bool brawls = false;  // it runs at him and strikes with its own hands
  sh::Vec3f aim;        // where to shoot him
  float away = 0;       // from the eye
};

// How he goes about it: `kQuiet`, he picks no fight with those far off or who do not know of him,
// and shoots what nobody hears; `kWaits`, he lies in wait for one, `heeds`, and leaves all others
// be until they are upon him; `kInHaste`, he goes on whoever shoots at him.
enum class RtcwTesterManner : uint8_t { kLoud, kQuiet, kWaits, kInHaste };

// The player's eye.
sh::Vec3f rtcw_tester_eye(const ge::classic::RtcwPlayerState& ps);
// The enemy the player in `slot` fights now, never `spared`; `before` is the one he fought last,
// and `heeds` the one he is after, whatever his manner (-1: nobody).
RtcwTesterFoe rtcw_tester_foe(const RtcwGameRules& r, int32_t slot, int32_t before,
                              RtcwTesterManner manner = RtcwTesterManner::kLoud, int32_t heeds = -1,
                              int32_t spared = -1);
// The eyes of every enemy with a clear line to the player in `slot`.
std::vector<sh::Vec3f> rtcw_tester_watchers(const RtcwGameRules& r, int32_t slot);
// The weapon to fight with at `away` units one that `stands` so much: what takes many rounds gets
// the big gun, and a giant a rocket from as far as it does him no harm; one with a scope only when
// he stands `still`. The knife when no gun has any rounds. For one that `comes` to strike at him
// the big gun is out well before it is there.
int32_t rtcw_tester_gun(const ge::classic::RtcwPlayerState& ps, float away,
                        RtcwTesterManner manner = RtcwTesterManner::kLoud, int32_t stands = 0,
                        bool still = true, bool comes = false);
// How much the toughest enemy near `slot` stands who is after him: he hears it before he sees it,
// and the big gun takes too long to come out once they meet.
int32_t rtcw_tester_expects(const RtcwGameRules& r, int32_t slot);
// How far a scope held to his eye has swung off his view just now, in degrees; he sees it do so.
sh::Vec3f rtcw_tester_sway(const RtcwGameRules& r, const ge::classic::RtcwPlayerState& ps);
// How far he can step `way`, his feet on a floor where he comes to rest; 0 where there is none.
float rtcw_tester_room(const RtcwGameRules& r, int32_t slot, sh::Vec3f way);
// Which way he backs off from `foe` when one that strikes with its hands is near: out of all their
// reach, over floor, `foe` still in his sight. Zero when none is near or he is cornered.
sh::Vec3f rtcw_tester_backs(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe);
// Whether he has a gun for the rounds of `weapon`, and few of them left.
bool rtcw_tester_short_of(const ge::classic::RtcwPlayerState& ps, int32_t weapon);
// Whether no gun he has is good for a fight any more.
bool rtcw_tester_spent(const ge::classic::RtcwPlayerState& ps);
// Whether the weapon is looked through a scope: he stands still for it.
bool rtcw_tester_scoped(int32_t weapon);
// Whether a shot of the player in `slot` at `at` meets `entity`, or nothing before it.
bool rtcw_tester_clear(const RtcwGameRules& r, int32_t slot, sh::Vec3f at, int32_t entity);
// Whether he would still have him in sight crouched.
bool rtcw_tester_low_enough(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe);
// Whether to pull the trigger with the view at `view` (degrees).
bool rtcw_tester_shoots(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                        sh::Vec3f view);
// Whether the gun in his hands is one that takes its time to come up to speed, and `who`, near and
// hard to bring down, is worth keeping it there for, seen or not.
bool rtcw_tester_spins(const RtcwGameRules& r, int32_t slot, int32_t who);
// The charge nearest to the player in `slot` (a barrel, a tank) that brings down a wall nothing of
// his can break, not `spared`, or `kept` as long as that still does, and in `at` where to shoot it;
// -1 when there is none.
int32_t rtcw_tester_charge(const RtcwGameRules& r, int32_t slot, sh::Vec3f& at, int32_t spared = -1,
                           int32_t kept = -1);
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

// WITH ANOTHER GAME'S WEAPONS WORN (`sv_wear`, rtcw_worn_choice.hpp): what `weapon` fires as, or
// null, and the view that lands what is in his hands on the enemy, ahead of one that moves.
const ge::classic::RtcwWornArm* rtcw_tester_worn(const RtcwGameRules& r, int32_t weapon);
sh::Vec3f rtcw_tester_worn_view(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                                const ge::classic::RtcwWornArm& arm);
// Whether the item `row` holds rounds he has few of.
bool rtcw_tester_worn_short(const RtcwGameRules& r, int32_t slot, int32_t row);

}  // namespace shooters_edge::server
