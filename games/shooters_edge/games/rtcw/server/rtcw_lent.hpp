// WHAT RETURN TO CASTLE WOLFENSTEIN LENDS THE OTHER CLASSIC GAMES (classic remix's `cr_items`):
// its weapons, ammunition, armour and health as plain rows (classic/lent_things.hpp), made from
// single player's own tables, never numbers of this file's. The module's row hands them over
// (rtcw_module.cpp), and the played game's slots take them by name.
//
// What a row says where the game says more than a row can:
// - **Pace** is the trigger held: no clips and no reloading, and a hand grenade's pin with it.
// - **Spread** is the trigger held on something that stands still: a pistol settles between two
//   rounds, an automatic gun is thrown as wide as it goes.
// - **A thrown grenade** flies as one aimed half way up to the hardest throw, its fuse lit as the
//   hand came up.
// - **The tesla** strikes a little faster than it spends. Its row keeps both rates: a shot spends
//   one and takes what the strikes in that time take.
// - **The flamethrower** burns by single player's stream (until it stands still in the air) and
//   takes what a match's fire takes: single player's touch only sets alight.
// - **Rounds found with a weapon** are the middle of the game's chance, and what a box or a
//   health gives is the middling skill's (`kRtcwLentSkill`), where a game starts.
//
// ge:summary The weapons and items this game lends the others under classic remix, from its tables
// ge:keywords rtcw rtcw_lent lent-things lends_things cr_items classic-remix lent-arm tesla
// ge:keywords flamethrower venom panzerfaust
// ge:skill classic shooter
// ge:test tests/rtcw_lent_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/classic/lent_things.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kRtcwLentSkill = 1;

const ge::classic::LentThings& rtcw_lent();

}  // namespace shooters_edge::server
