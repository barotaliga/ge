// A FRAME'S SHOTS AND BLASTS AS A SLIME TAKES THEM (acid_things.hpp's LiquidStrike), read off the
// effects every game's shots are turned into (world_fx.hpp's FxFrame), live or in a recording: the
// blasts of the last moment, the bolts held on, the rails just fired, the viewer's own rounds.
//
// ge:summary The effects' blasts, bolts, rails and rounds as strikes on a slime
// ge:keywords acid_strikes slime strike blast rocket lightning rail bullet liquid-hit fx-frame
// ge:skill shooter water
// ge:test tests/shooters_edge_acid_strikes_test.cpp
#pragma once

#include <vector>

#include "shooters_edge/client/world/acid_things.hpp"

namespace shooters_edge::client {

struct FxFrame;

// `fx` at `t_s` (the frame's clock) into `out` (cleared).
void acid_strikes(const FxFrame& fx, double t_s, std::vector<LiquidStrike>& out);

}  // namespace shooters_edge::client
