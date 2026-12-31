// QUAKE III ARENA'S SHOTS AND BLASTS AS A SLIME TAKES THEM (client/world/acid_things.hpp's
// LiquidStrike): a scene's rails, bullets, pellets and bolts by their lines, and what bursts with
// force by where it did. The game keeps its shots in its own scene (q3_scene.hpp), not in the
// effects client/effects/acid_strikes.hpp reads, so its things hand these over
// (ThingsDrawn::strikes).
//
// ge:summary Quake III's rails, rounds, lightning and blasts read off its scene as slime strikes
// ge:keywords q3_strikes quake3 slime acid strike rail bullet pellet lightning-bolt rocket blast
// ge:skill shooter water
// ge:test tests/shooters_edge_q3_strikes_test.cpp
#pragma once

#include <vector>

#include "shooters_edge/client/world/acid_things.hpp"

namespace shooters_edge::client {

struct Q3Scene;

// `scene`'s strikes appended to `out` (world m). A shot or a blast keeps its key for as long as it
// is told, so it counts once; a lightning bolt is held by who fires it.
void q3_strikes(const Q3Scene& scene, std::vector<LiquidStrike>& out);

}  // namespace shooters_edge::client
