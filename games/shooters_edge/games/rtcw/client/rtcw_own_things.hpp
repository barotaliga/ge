// OUR OWN THINGS IN THIS GAME'S PLACES (`cr_items se`): which of ours is drawn where the game keeps
// a model of its own, by that model's file. Pictures alone: a match's numbers, magazines, scopes
// and second pistols are what they were (its server's tables never read this).
//
//   if (const RtcwOwnThing* t = rtcw_own_thing(path)) ...   t->lies   t->flies
//   rtcw_own_held(release, weapon)          // the place of what is in the hand in the window's set
//
// - **By its file**, not its row: both releases, what a script gives another model and what lies
//   where another fell all come to the same few files.
// - **What lies** is on the floor the item stands on, a weapon on its side as this game's own do;
//   **what flies** has its nose the way it goes. One file can be both: the pineapple is.
// - **A meal** that is part eaten is a smaller one.
// - **Kept the game's**: the health boxes on a wall (part of the wall, and seen to be empty), what
// a
//   match's classes carry (the packs, the syringe, the pliers, the smoke), the fixed guns, and
//   whatever is to be read, unlocked with, drunk or treasured.
//
// ge:summary Which of our own weapons, boxes and items each of the game's model files is drawn as
// ge:keywords rtcw own-things own-weapons own-items cr_items rtcwownthing rtcw_own_thing
// ge:keywords rtcw_own_held model-path held-place shot_iron planted_charge pictures-alone
// ge:skill classic render
// ge:test tests/rtcw_own_things_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

struct RtcwOwnThing {
  std::string_view file;     // the game's, as its packs name it
  std::string_view lies{};   // ours on the floor and in a figure's hands; "": it never does
  std::string_view flies{};  // ours in the air; "": it never does
  float size = 1;            // of what lies
  bool gun = false;          // held by its grip, and lies on its side
};

// Every row, none twice.
std::span<const RtcwOwnThing> rtcw_own_things();
// The row of the model `file` (any case); null: nothing of ours stands for it.
const RtcwOwnThing* rtcw_own_thing(std::string_view file);

// The place of `weapon`, by the release's own numbers, in the set of ours the window's hand holds
// (classic/own_arsenal.hpp's kOwnInRtcw); -1: the game's own is held.
int32_t rtcw_own_held(ge::classic::RtcwRelease release, int32_t weapon);
// What stands at that place of it; "" past its end.
std::string_view rtcw_own_held_name(int32_t place);

}  // namespace shooters_edge::client
