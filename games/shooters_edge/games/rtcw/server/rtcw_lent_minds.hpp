// HOW THE LENT ENEMIES DECIDE (rtcw_lent_monsters.hpp): one mind for each way of fighting, over the
// shared record's plain functions (classic/lent_monsters.hpp). The played game asks every so often
// what it does next and carries it out in its own world, so a mind here says only what this game's
// people would want, by the numbers this game gives them.
//
// - **Gunmen** (`rtcw_lent_gunman`: soldier, officer, elite and black guard, sniper): they wait out
//   their reaction time, fire in bursts whose aim steadies the longer he is in view, take cover to
//   change a clip and when they were hurt and their nerve fails, throw a grenade or kick now and
//   then, and otherwise shift about. The sniper keeps his distance.
// - **The flamethrower's man** (`rtcw_lent_burner`) and **the giants** (`rtcw_lent_giant`) walk on
//   firing and never hide; a giant fires his rocket or his tesla when it is ready.
// - **The dead** (`rtcw_lent_dead`): claws in reach, spirits from afar. The warrior swings on the
//   run, and lifts his shield as he comes, which turns shots from ahead (`rtcw_lent_struck`).
// - **The loper** (`rtcw_lent_loper`): leaps, and shocks the ground round him.
//
// THE NOTES (`RtcwLentNote`) are the slots of a monster's `LentMemory`, all its mind keeps.
//
// ge:summary How the enemies this game lends the others decide: gunmen, giants, the dead, loper
// ge:keywords rtcw lent-minds lent-monsters cr_monsters gunman giant zombie loper shield reload
// ge:keywords rtcw_lent_gunman rtcw_lent_struck aim-spread reaction-time
// ge:skill classic shooter bots
// ge:test tests/rtcw_lent_monsters_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"

namespace shooters_edge::server {

// What a kind is to its mind beside its row: whose attributes it has, what it holds and how well
// it aims.
struct RtcwLentWay {
  std::string_view name;  // the row's
  ge::classic::RtcwCastCharacter character = ge::classic::RtcwCastCharacter::kNone;
  int32_t weapon = 0;               // its gun, of attack 0 (0: none)
  float accuracy = 0;               // as its game's levels give it
  int16_t burst = 1, burst_by = 0;  // rounds a burst: so many, and up to so many more
  int16_t second = -1;              // the attack it takes now and then
  float second_every_s = 0;         // no sooner than this apart
  float keeps_off = 0;              // it will not go nearer than this while it sees him
};
// A kind's way, or null for a name that is not lent.
const RtcwLentWay* rtcw_lent_way(std::string_view name);

enum class RtcwLentNote : uint8_t {
  kSpent,       // rounds gone from the clip
  kLoaded,      // when the clip is in, s
  kSeen,        // since when it has him in view, s (0: not)
  kSecond,      // when its second attack is ready, s
  kHurt,        // the hits that have not shown yet, in points
  kHurtWorked,  // when they were last worked off, s
};
constexpr float& rtcw_lent_note(ge::classic::LentMemory& m, RtcwLentNote n) {
  return m.v[static_cast<size_t>(n)];
}

// How far aside a round goes at most, a share of its way: the gun's own stray and the holder's,
// whose aim is as steady as `accuracy` and `held` (0..1: how long he has had him in view) make it.
float rtcw_lent_aim(int32_t weapon, float accuracy, float held);
// The raised shield of the warrior's row.
inline constexpr int16_t kRtcwLentShield = 3;

using RtcwLentMind = ge::classic::LentChoice(const ge::classic::LentMonster& k,
                                             const ge::classic::LentSense& s,
                                             ge::classic::LentMemory& m,
                                             const ge::classic::LentRoll& roll);
RtcwLentMind rtcw_lent_gunman, rtcw_lent_burner, rtcw_lent_giant, rtcw_lent_dead, rtcw_lent_loper;

bool rtcw_lent_notices(const ge::classic::LentMonster& k, const ge::classic::LentGlance& g,
                       const ge::classic::LentRoll& roll);
ge::classic::LentTaken rtcw_lent_struck(const ge::classic::LentMonster& k,
                                        const ge::classic::LentBlow& b, ge::classic::LentMemory& m,
                                        const ge::classic::LentRoll& roll);

}  // namespace shooters_edge::server
