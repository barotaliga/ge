// OUR OWN WEAPONS IN THE PLAYER'S HANDS (`cr_items se`): Shooter's Edge's eight built
// weapons (view/weapons.hpp) held where Quake's or QuakeWorld's own eight would be, with their
// reload, their fires and their spent cases. The floor's and the other players' are
// classic/own_weapons.hpp's, by the same choice (`Picture::own_things`), so a world never mixes
// the two.
//
// - WHEN: Quake's rules playing with our things (profiles/own_remix.hpp). A mission pack's guns are
// its own, so a folder that has them keeps the whole set; a
//   folder without lists the eight again in their places (qw_adapter's held set), and ours is held.
//   Quake II's rules: one of ours for each of its own eleven, a mission pack's guns the pack's.
//   Quake III Arena's: one for each of its nine, Team Arena's guns drawn by its own drawer.
//   Which one: classic/own_arsenal.hpp's kOwnInQ2 and kOwnInQ3.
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
#include <string_view>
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
  std::string of;      // the game it was read for, by its rules' id
  // Its looks, where they are not our first eight in their order (view::Hand::looks).
  std::vector<const view::WeaponLook*> looks;
  uint32_t ours = 0;  // some of `models` alone are ours, a bit each; the rest the game's (0: all)
};

// The one of ours in each of `game`'s weapons' places (its rules' id), in their order.
std::vector<const view::WeaponLook*> own_looks(std::string_view game);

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
