// THE PLAYERS' CONTROLS OUT OF A DEMO FILE, NO WINDOW OPEN (engine/input/controls_demo.hpp; `secli
// controls find` and `controls cut`): every player's every moment as `controls_record` takes it of
// the one watched, with what a recording's head says and the map's items by the names people read.
//
// A demo that holds every player is read once for each of them, all in step: a first reader goes
// ahead and says who is in the game, and each player gets a copy of it that follows him from there
// (`WatchedMoments` gathers him exactly as it does behind the window). The head's rules are read
// from his own copy before each of his moments, so what is cut of him has his side and class. A
// player's own recording has the one reader and the one player. Who leaves is let go; one back is a
// new copy.
//
// A game hands in its `WatchedRow` (its `item` names the map's things), and nothing else here.
//
// ge:summary Every player's moments read off a demo without a window, for controls cut and found
// ge:keywords demo-controls controls-cut controls-find movement-from-demo demo-reader item-places
// ge:keywords every-player watched_facts
// ge:skill input replay shooter move-scripts
// ge:test tests/shooters_edge_demo_controls_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "input/controls_demo.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

struct LoadedMap;

// What a recording's head says of the match `d` shows, for playing its map oneself: the game, the
// game folder (`folder`; "": the game's own), the map, the rules or the server, the step. The rules
// are those of the player it follows, or of the one it shows when none was picked.
void watched_facts(const Demo& d, std::string_view folder, ge::input::ControlsStart& s);

// The items of `map` by name, each where a player stands on it. `match`: as a match lays them.
std::vector<std::pair<std::string, std::array<double, 3>>> item_places(const LoadedMap& map,
                                                                       const Demo& d, bool match);

// The level a demo's frame is on, read from the player's install; null when it isn't there: its
// moments are still read, the items and the keys worked out are not. `folder`: the game folder it
// came from, when it isn't the game's own.
using DemoMapOf =
    std::function<std::unique_ptr<LoadedMap>(const DemoState& s, std::string& folder)>;

// Reads the recording `bytes`, as `ControlsDemoReader::read` says.
bool read_demo_controls(std::vector<uint8_t> bytes, const DemoMapOf& map_of,
                        ge::input::ControlsDemo& demo, const ge::input::ControlsMoment& moment,
                        std::string& error);

}  // namespace shooters_edge::client
