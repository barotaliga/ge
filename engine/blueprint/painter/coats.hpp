// THE COATS: what the painter dresses a surface in. Each kind of material has its range of colours,
// its mottling (rust over steel, moss over stone) and its bumps, and a coat is one roll of them.
//
// ge:summary Random surfaces of each material kind for the painter: colours, mottling, bumps
// ge:keywords coat material palette rust moss verdigris wood stone metal random synthetic painter
// ge:skill textures
// ge:test tests/blueprint_painter_test.cpp
#pragma once

#include "blueprint/painter/easel.hpp"

namespace ge::blueprint::painter {

// What one texture's coats have in common, so a picture hangs together.
struct Mood {
  float light = 0.4f;  // how bright its surfaces are
  float hue = 70;      // the hue its greys lean to
  float worn = 0.5f;   // 0 clean .. 1 filthy
  float busy = 0.5f;   // how much the colours vary
  float tame = 0;      // how far every colour is drawn to the one hue
};
Mood roll_mood(Dice& d);
Coat coat_of(Dice& d, Kind kind, const Mood& m);
// Paint of any colour over metal.
Coat painted_metal(Dice& d, const Mood& m);
Kind any_hard_kind(Dice& d);

}  // namespace ge::blueprint::painter
