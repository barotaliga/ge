// WHAT A CREATURE'S BODY DOES AS IT ATTACKS, as rows a game's module fills from its own monsters:
// over which of its model's frames it draws its power in, swings something, holds something, tears
// something off itself or reaches out, and where on the model that is. The client reads them to
// place the engine's effects on the creature as its frame poses it
// (client/effects/world_fx_creatures.cpp); no rule reads them, so nothing here moves a hit, a shot
// or a moment.
//
// - **The frames** are the model's own, a tenth of a second each. A gather's last frame is the one
//   before it lets go: what it gathered for leaves on the next.
// - **A spot** is a point of the model as one of its frames poses it, in the model's own units
//   (x ahead, y left, z up). The client takes the model's corner nearest to it and follows that
//   corner through every frame, so a spot is a claw's tip or a sword's hilt, never a place in the
//   air. One with no frame is the point of the body furthest ahead: a gun's muzzle.
//   Two spots on either side of a barrel's mouth: what gathers there gathers in the middle of it.
//
// ge:summary What a creature's body does as it attacks: rows of frames, points and the effect on it
// ge:keywords classic creature monster attack wind-up gather swing hold tear reach claws blade
// ge:keywords creature_moves
// ge:skill classic render
// ge:test tests/shooters_edge_creature_moves_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

namespace ge::classic {

struct CreatureSpot {
  int16_t frame = -1;  // below 0: what the body holds furthest ahead
  float at[3] = {0, 0, 0};
};

enum class CreatureDoes : uint8_t {
  gather,  // draws its power in, between `a` and `b` (the same for a point)
  swing,   // swings an edge: `a` its root, `b` its tip
           // (its frames are the stroke's alone: the wind-up and the way back leave nothing)
  hold,    // holds what it is about to throw, growing at `a`
  tear,    // tears a piece off itself at `a`, on the first of the frames
  reach,   // an arm of its own out from `a`, its end at `b`
  grip,    // what the rules say it holds its enemy with grows out of its body at `a`
};

struct CreatureMove {
  std::string_view model;
  CreatureDoes does = CreatureDoes::gather;
  std::string_view look;  // the engine's: "gather.storm", "swipe.claws", "glob.flesh", ...
  int16_t first = 0, last = 0;
  CreatureSpot a, b;
  float scale = 1;
  float lead = 0;  // s: a gather that starts as if this far on, where its frames are too few
  // Only while it wears this skin or a later one (an eel brightens as it charges), and one before
  // `skin_end` (two monsters on one body).
  int16_t skin = 0, skin_end = INT16_MAX;
};

// A row between two spots, and one at a single spot.
constexpr CreatureMove creature_move(std::string_view model, CreatureDoes does,
                                     std::string_view look, int first, int last, CreatureSpot a,
                                     CreatureSpot b, float scale = 1, float lead = 0) {
  return {model, does, look, int16_t(first), int16_t(last), a, b, scale, lead};
}
constexpr CreatureMove creature_move(std::string_view model, CreatureDoes does,
                                     std::string_view look, int first, int last, CreatureSpot at,
                                     float scale = 1, float lead = 0) {
  return {model, does, look, int16_t(first), int16_t(last), at, at, scale, lead};
}
// The same, only while it wears `skin` or a later one, before `end`.
constexpr CreatureMove wearing(CreatureMove move, int skin, int end = INT16_MAX) {
  move.skin = int16_t(skin);
  move.skin_end = int16_t(end);
  return move;
}

}  // namespace ge::classic
