// Small questions the solo player's files ask of a view (solo_level.hpp): how far a box is from his
// body, whether he touches it, whether there is floor to step onto.
//
// ge:summary The solo player's small measures: apart from a box, touching it, floor beside him
// ge:keywords solo touch distance box floor brink step-aside angle solo_apart solo_floor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_player_test.cpp
#pragma once

#include "shooterbots/solo_level.hpp"

namespace ge::shooterbots {

// How far his body is from a box: 0 when it meets it.
float solo_apart(const SoloView& v, Vec3f lo, Vec3f hi);
// Whether they meet, the box grown by `spare`.
bool solo_touches(const SoloView& v, Vec3f lo, Vec3f hi, float spare);
// Whether he can step `far` along `dir` (level, 1 long) and have floor there that does not burn.
bool solo_floor(const SoloView& v, Vec3f dir, float far);
// An angle in -180..180.
float solo_turned(float degrees);

}  // namespace ge::shooterbots
