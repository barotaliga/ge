// Return to Castle Wolfenstein's settings and words in the window: the module row's `add_cvars`.
//
// ge:summary The registration of every setting and word Return to Castle Wolfenstein's window has
// ge:keywords rtcw add_rtcw_cvars settings add_cvars
// ge:skill console variables
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

namespace ge::console {
class Console;
}  // namespace ge::console

namespace shooters_edge::client {

struct GameCvarValues;
struct GameBindings;

// Called while the game is the one loaded; what they are bound to must outlive them.
void add_rtcw_cvars(ge::console::Console& c, GameCvarValues& values, const GameBindings& b);

}  // namespace shooters_edge::client
