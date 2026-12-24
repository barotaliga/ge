// MANY BODIES AT ONCE: which gives way when a game has no room for one more, and how finely each is
// stepped when they fall together.
//
// NO DEATH WITHOUT A BODY. A game holds a fixed number of corpses (each with its vertices), and a
// fight fills them. `room_for` always answers with a place: a free one, else the one least missed:
// out of sight before in sight, lying still before falling, far before near, old before new. A
// corpse torn to pieces is still one corpse, so gibs take no room of their own.
//
// CHEAPER BEFORE FEWER. `share_steps` gives each moving body its small steps
// (CorpseSettings::substeps) within a budget: all of them near the eye, half and then a quarter
// farther off, where nobody can tell. Over the budget the least missed get coarser first, and only
// a body nobody sees may wait a step. A body at rest costs nothing and gets none.
//
// ge:summary Crowds of corpses: whose place a new one takes, and each one's small steps in a budget
// ge:keywords ragdoll corpse crowd budget pool slot evict oldest many bodies substeps lod distance
// ge:keywords gib limit
// ge:skill assets
// ge:test tests/ragdoll_crowd_test.cpp
#pragma once

#include <cstdint>
#include <span>

namespace ge::ragdoll {

// One of a game's places for a corpse.
struct Lying {
  bool used = false;
  bool seen = true;      // in the view, as far as the game knows
  bool resting = false;  // resting(corpse)
  double age = 0;        // seconds since it died
  double away = 0;       // from the eye, in its own heights
};

// The place for a new corpse. -1 only when there are no places at all.
int32_t room_for(std::span<const Lying> places);

inline constexpr int32_t kFineSteps = 8;    // a body near the eye
inline constexpr int32_t kCoarseSteps = 2;  // the fewest a body falls well with
// About 4 us a small step at -O2 for a creature of 15 parts: 20 bodies falling near the eye.
inline constexpr int32_t kStepBudget = 160;

// `small`: for each place its substeps this step; 0: leave it, it rests or waits.
void share_steps(std::span<const Lying> places, int32_t budget, std::span<int32_t> small);

}  // namespace ge::ragdoll
