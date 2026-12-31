// WHAT IS IN A CAMPAIGN'S LEVEL, as the shared campaign player is told it (rtcw_tester.hpp;
// kits/shooterbots/solo_level.hpp has the words). Read anew each turn from the level as it stands.
//
// - **Names.** A thing goes by its target name, and by the name of what it sets off. A trigger of
//   the script's goes by the event it calls; what a script moves goes by its script name; a cast
//   by its own name; what has none by its brush model's, `*90`; the mission's objectives are things
//   too, `objective1` on, done when met.
// - **Switches.** A button with a name is pressed through the unseen area that names it, which
//   goes by the button's target as well; the button is then no thing of its own.
// - **What has gone off** is still told, as done: he may have set it off on his way past.
// - **Shut doors** ask for a hand when one opens them, else for nothing: a switch, a lock's relay
//   or a charge does it, found by the names.
// - **What breaks** asks for a shot; what only a charge brings down does not, and the barrel that
//   brings it down is a lever for a shot.
// - **Numbers.** A thing's id is its entity's; a cast's is `kRtcwCastIds` and its place among the
//   level's cast, asleep or awake.
//
// ge:summary What a Return to Castle Wolfenstein level holds, told to the shared campaign player
// ge:keywords rtcw tester solo_thing trigger switch door lift cast enemy item objective id
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"
#include "shooterbots/solo_level.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace sb = ge::shooterbots;

inline constexpr int32_t kRtcwCastIds = 10'000, kRtcwObjectiveIds = 20'000, kRtcwGoneIds = 30'000;

// What the level itself does not keep: the triggers it had, as one is wiped from it once it has
// gone off; the unseen areas he has pressed, which show nothing of it; and who has been up, as one
// the level takes away again looks like one yet to come.
struct RtcwTesterMemory {
  struct Press {
    int32_t entity = 0, at = 0;  // level ms
  };
  std::vector<RtcwSpEntity> triggers;
  std::vector<Press> pressed;
  std::vector<Press> met;  // of the cast, by its place there: when it was first up

  // The level as it begins.
  void begin(const RtcwGameRules& r);
  // Who of the cast is up by now.
  void sees(const RtcwGameRules& r);
  // The level as it stood at `now`, gone back to.
  void back_to(int32_t now);
};

// The things of the level to the player in `slot`, `level` being how it was last read. The names
// point into `r` and `memory`.
void rtcw_tester_things(const RtcwGameRules& r, int32_t slot, const sb::WayLevel& level,
                        const RtcwTesterMemory& memory, std::vector<sb::SoloThing>& out);
// What a shot of the player in `slot` strikes first on its way: a thing's id, `sb::kSoloWalls`, or
// `sb::kSoloNobody` when it gets there.
int32_t rtcw_tester_meets(const RtcwGameRules& r, int32_t slot, sh::Vec3f from, sh::Vec3f to);

// Whether the client in slot `who` is one of the enemy, up and about.
bool rtcw_tester_enemy(const RtcwGameRules& r, int32_t who);
// Whether it strikes with its own hands, and how near to it he had better not be; 0: it does not.
float rtcw_tester_arms(const RtcwGameRules& r, int32_t who);
// The middle of a client's body, where a shot goes.
sh::Vec3f rtcw_tester_chest(const RtcwGameRules& r, int32_t who);
// Its head, and whether the eye of the player in `slot` has a clear line to it.
sh::Vec3f rtcw_tester_head(const RtcwGameRules& r, int32_t who);
bool rtcw_tester_heads(const RtcwGameRules& r, int32_t slot, int32_t who);
// The player's eye.
sh::Vec3f rtcw_tester_eye(const ge::classic::RtcwPlayerState& ps);

}  // namespace shooters_edge::server
