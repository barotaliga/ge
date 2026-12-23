// Quake II's figures' corpse marks (q2_corpse_marks.cpp), as the module's row gives them
// (ClientModule::corpse_marks).
//
// ge:summary Quake II's figures' corpse marks by model file: which fall when they die, and their bones
// ge:keywords corpse-marks q2_corpse_marks ragdoll marks
// ge:skill assets shooter
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <string_view>

namespace shooters_edge::client {

// The marks of `model` (its file as the game lists it), `kHumanMarks` for a player figure without
// its own; empty: it keeps the game's own death.
std::string_view q2_corpse_marks(std::string_view model);

}  // namespace shooters_edge::client
