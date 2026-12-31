// THE MOMENTS WORTH WATCHING IN A DEMO: the shooter's highlight rules
// (shooter/match_highlights.hpp) over a scanned demo's kills (demo_scan.hpp), the players named as
// the recording names them.
//
// ge:summary A scanned demo's highlights by the shooter's rules, its players named; their kinds
// ge:keywords highlights demo_kinds demo_highlights markers player_name names
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#pragma once

#include <string>
#include <vector>

#include "replay/highlights.hpp"
#include "shooter/match_highlights.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"

namespace shooters_edge::client {

// The kinds: their labels, colours, windows and scales (the shooter's).
const std::vector<ge::replay::HighlightKind>& demo_kinds();

// Every highlight in a scanned demo, finished for `subject` (-1: everyone's).
ge::replay::Highlights demo_highlights(const DemoScan& scan, int subject, int most = 0);

// A name in plain letters: no colour marks, no coloured half of a sheet.
std::string shown_name(std::string_view name);
// The text for a slot: its name in plain letters (no colour marks), or "player n".
std::string player_name(const std::array<std::string, 32>& names, int slot);

}  // namespace shooters_edge::client
