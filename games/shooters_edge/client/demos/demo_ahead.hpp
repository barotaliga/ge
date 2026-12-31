// A RECORDING'S LEVEL READ AHEAD FOR ITS MODELS: a level's model list grows as its recording goes
// (a server names a model the first time something shows it), and each growth would make the
// world read and upload models in the middle of play. A recording on disk already holds the whole
// level, so the world is made once at the level's start with the list as it ends: a copy of the
// reader stepped to the level's end (or the recording's), nothing else read or drawn.
//
// ge:summary A recording's level read ahead for the model list it ends with: its world loaded once
// ge:keywords demo models ahead model-list growth remake hitch timedemo level-start
// ge:skill replay render
// ge:test tests/shooters_edge_demo_ahead_test.cpp
#pragma once

#include <string>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

// The model list `at`'s level ends with, read on a copy (`at` is left as it stood); `at`'s own list
// when the level's later list does not start with it (a name replaced: the world follows the
// recording as it plays) or the copy cannot be read on.
std::vector<std::string> level_models_ahead(const Demo& at);

}  // namespace shooters_edge::client
