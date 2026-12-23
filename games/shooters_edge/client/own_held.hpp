// OUR OWN WEAPONS IN THE PLAYER'S HANDS (`cr_items se`): Shooter's Edge's eight built
// weapons (view/weapons.hpp) held where Quake's or QuakeWorld's own eight would be, with their
// reload, their fires and their spent cases. The floor's and the other players' are
// classic/own_weapons.hpp's, by the same choice (`Picture::own_things`), so a world never mixes
// the two.
//
// - WHEN: Quake's rules playing with our things (profiles/own_remix.hpp). A mission pack's guns are
// its own, so a folder that has them keeps the whole set; a
//   folder without lists the eight again in their places (qw_adapter's held set), and ours is held.
//   Quake II's rules: ours in the places they fill (kQ2OursHeld), its own in the rest.
//   Quake III Arena's rules too, for the slots ours fill (q3/server/q3_worn_arms.hpp); its own
//   drawer holds the rest.
// - BOTH SETS ARE KEPT: a world is made with one of them (`held_for_world`) and drawn until the
//   next one is ready, so the hand follows the world drawn (`holds_own`), not the choice.
//
// ge:summary Our own held weapons in a classic game's places, and which set the world drawn holds
// ge:keywords own-held held_for_world holds_own cr_items forge view-models hand-set
// ge:skill classic held-weapons
// ge:test tests/shooters_edge_own_held_test.cpp
#pragma once

#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "viewmodel/held.hpp"

namespace shooters_edge::client {

struct OwnHeld {
  std::vector<ge::viewmodel::HeldModel> models;  // empty until first asked for
  HeldFire fire;
  bool tried = false;  // read once, found or not
  uint32_t ours = 0;   // some of `models` alone are ours, a bit each; the rest the game's (0: all)
};

// Quake II's places ours take, by the held set's index: the shotgun, the double shotgun, the
// grenade launcher and the rocket launcher (q2/server/q2_own_arms.hpp), which stand at the same
// index in our own set.
inline constexpr uint32_t kQ2OursHeld = 1u << 1 | 1u << 2 | 1u << 5 | 1u << 6;

// True when ours take the place of `game`'s `held` set; `own`: its rules play with our things.
bool own_held_asked(bool own, const GameAdapter& game,
                    std::span<const ge::viewmodel::HeldModel> held);

// The set a world made now holds: ours (read from the first of `dirs` that has it, once), or
// `held`, the game's.
std::span<const ge::viewmodel::HeldModel> held_for_world(
    OwnHeld& kept, bool own, const GameAdapter& game, std::span<const std::string> dirs,
    std::span<const ge::viewmodel::HeldModel> held);

// `world` was made with ours.
bool holds_own(const OwnHeld& own, const WorldDraw& world);

// The game's set was read again: a set mixed from it is made again for the next world.
inline void held_read_again(OwnHeld& own) {
  if (own.ours != 0) own.tried = false;
}

}  // namespace shooters_edge::client
