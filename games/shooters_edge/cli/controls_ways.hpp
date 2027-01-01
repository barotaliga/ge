// `controls find` and `controls cut` over the game's demos: the toolkit's own two rows
// (engine/cli/toolkit/controls_demo.hpp), their readers handed the player's installs as the flags
// and the window's settings name them, so a demo's map is there to name its items and to work keys
// out over (client/demos/demo_controls.hpp).
//
// ge:summary secli's controls find and controls cut: the toolkit's rows over the player's installs
// ge:keywords secli controls-find controls-cut movement-from-demo demo-controls ways
// ge:skill agent-interface input move-scripts
// ge:test tests/shooters_edge_demo_controls_test.cpp
#pragma once

#include <string_view>
#include <vector>

#include "cli/game/gamecli.hpp"

namespace shooters_edge::cli {

std::vector<ge::gamecli::Command> controls_ways_commands();  // their flags are the toolkit's
// The recordings they read, by their endings: every game's own, then the packed ones.
std::vector<std::string_view> controls_demo_endings();

}  // namespace shooters_edge::cli
