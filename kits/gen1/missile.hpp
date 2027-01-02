// WHAT IS THROWN. A missile starts 32 units over its thrower's feet and flies straight at its
// target's, at the speed of its kind; it has already gone half a step when it is first seen, and
// where that half step is refused it bursts at once. Who threw it is its `target`: nobody but the
// two of them is ever asked who did the harm.
//
// ge:summary A missile thrown at a target: its start, its way, its climb, its half step, its burst
// ge:keywords missile throw projectile fireball launch spawn-missile burst explode half-step
// ge:keywords throw_missile burst_missile
// ge:skill gen1
// ge:test tests/gen1_monster_test.cpp
#pragma once

#include "gen1/cast.hpp"

namespace ge::gen1 {

// Of `kind`, from `thrower` to `target`. It may have burst already, and is in the level either way.
Body& throw_missile(Cast& cast, const Body& thrower, const Body& target, int kind);

// What a game does in `LevelHooks::burst`: the missile goes into its dying run.
void burst_missile(Cast& cast, Body& missile);

}  // namespace ge::gen1
