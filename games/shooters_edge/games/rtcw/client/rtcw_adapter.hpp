// Return to Castle Wolfenstein's adapter: how the window finds the game's maps, models, sounds,
// configs and recordings in its packs (client/module/game_adapter.hpp), and what it draws of the
// game's own while the game's screen is still to come.
//
// ge:summary Return to Castle Wolfenstein's game adapter: its files for the window, its console
// ge:keywords rtcw rtcw_adapter game-adapter client-module install console crosshairs
// ge:skill shooter
// ge:test tests/rtcw_adapter_test.cpp
#pragma once

#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

// Return to Castle Wolfenstein's adapter (the game row "rtcw").
const GameAdapter& rtcw_adapter();

extern const PageFiles kRtcwPageFiles;  // rtcw_page_files.cpp

// The console's background at `time_s` of the wall clock, 640 x 238 (the half screen the console
// covers, less its foot): the packs' smoke picture laid twice, each layer scaled and drifting at
// its own rate (the first a third bright and drifting up and across, the second a fifth bright,
// larger and drifting up), added; then the game's logo over its middle where the packs have it.
// `smoke` empty: black.
void rtcw_console_back(const ge::assets::Image& smoke, const ge::assets::Image& logo, double time_s,
                       ge::ui::Image& out);

}  // namespace shooters_edge::client
