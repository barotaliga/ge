// THE TESTER'S GUNS (rtcw_tester.hpp): what the shared campaign player is told of the weapons he
// carries, and what this game asks of a hand that holds one. Everything here reads the level as it
// stands and keeps nothing.
//
// - **The choice** (`rtcw_tester_gun`) is this game's: what fires fast near by, what shoots true
//   far off, and over the ground between the two he keeps the gun he has. For one who takes more
//   than a clip there are heavier ones: a rocket from far enough, the tesla, the venom, which is
//   out well before one that strikes with its hands is there. `rtcw_tester_arsenal` tells the
//   player of every gun with rounds, the chosen one worth far more than the rest.
// - **The trigger** (`rtcw_tester_strays`): a round strays with the gun, its spread and the
//   distance; from far off he holds his fire until the spread has settled.
// - **The scope** (`rtcw_tester_sway`) swings about his view: he aims off by as much.
// - **Out of the way** (`rtcw_tester_dodges`): aside from a rocket that comes at him, and away from
//   what lies near and is about to burst.
//
// ge:summary Return to Castle Wolfenstein's guns for the shared player: choice, stray, sway
// ge:keywords rtcw tester gun-by-distance solo_gun arsenal aim stray scope sway dodge venom panzer
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"
#include "shooterbots/solo_level.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace sb = ge::shooterbots;

// The enemy he has to do with.
struct RtcwTesterFoe {
  int32_t slot = -1;    // the client slot; -1 none
  int32_t stands = 0;   // the health it has when whole
  bool brawls = false;  // it runs at him and strikes with its own hands
  bool shows = false;   // his eye has a clear line to it; else it is near, and after him
  bool head = false;    // its head is what he aims at
  bool open = false;    // a rocket has room to fly to it
  bool hot = false;     // the big gun has to cool
  float away = 0;       // from the eye
};

// The nearest that his eye has a line to, one at a mounted gun as if it stood much nearer and
// `before` a little; with none in sight the toughest near one that is after him.
RtcwTesterFoe rtcw_tester_foe(const RtcwGameRules& r, int32_t slot, int32_t before);
// The weapon to fight `foe` with; the knife when no gun has any rounds.
int32_t rtcw_tester_gun(const ge::classic::RtcwPlayerState& ps, const RtcwTesterFoe& foe);
// The guns he carries, `chosen` before all others.
void rtcw_tester_arsenal(const ge::classic::RtcwPlayerState& ps, int32_t chosen,
                         std::vector<sb::SoloGun>& out);
// Whether the weapon is looked through a scope: he stands still for it.
bool rtcw_tester_scoped(int32_t weapon);
// How far a scope held to his eye has swung off his view just now, in degrees; he sees it do so.
sh::Vec3f rtcw_tester_sway(const RtcwGameRules& r, const ge::classic::RtcwPlayerState& ps);
// Whether a round fired now may stray past what he aims at of `foe`.
bool rtcw_tester_strays(const ge::classic::RtcwPlayerState& ps, const RtcwTesterFoe& foe);
// How far he can step `way`, his feet on a floor where he comes to rest; 0 where there is none.
float rtcw_tester_room(const RtcwGameRules& r, int32_t slot, sh::Vec3f way);
// The way out from before what flies at the player in `slot` or is about to burst by him; no way at
// all when nothing does.
sh::Vec3f rtcw_tester_dodges(const RtcwGameRules& r, int32_t slot);

// WITH ANOTHER GAME'S WEAPONS WORN (`sv_wear`, rtcw_worn_choice.hpp) he goes by their own numbers.
// What `weapon` fires as; null: as itself.
const ge::classic::RtcwWornArm* rtcw_tester_worn(const RtcwGameRules& r, int32_t weapon);
// The one worth most at `foe`'s distance; 0: none is worn, or none has a round.
int32_t rtcw_tester_worn_gun(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe);
void rtcw_tester_worn_arsenal(const RtcwGameRules& r, int32_t slot, int32_t chosen,
                              std::vector<sb::SoloGun>& out);
// How far off `view` the weapon in his hands is aimed to land on `foe`, in degrees: ahead of one
// that moves, up by what a thrown one falls.
sh::Vec3f rtcw_tester_worn_lead(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                                sh::Vec3f view);
// Whether it does its work from here along `view`: it reaches, and its blast stays off him.
bool rtcw_tester_worn_shoots(const RtcwGameRules& r, int32_t slot, const RtcwTesterFoe& foe,
                             sh::Vec3f view);

}  // namespace shooters_edge::server
