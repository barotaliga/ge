// Quake II's own settings, the calls their files make into one another. Not part of the
// public API (q2_cvars.hpp).
//
// ge:summary Quake II's own settings: the cross-file calls of q2_cvars*.cpp
// ge:keywords q2 game-cvars
// ge:skill console shooter
// ge:test tests/shooters_edge_cvar_layers_test.cpp
#pragma once

#include "shooters_edge/games/q2/client/q2_cvars.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/picture_files.hpp"
#include "shooters_edge/games/q2/client/q2_game_screen.hpp"
#include "shooters_edge/games/q2/client/q2_session.hpp"
#include "shooters_edge/games/q2/client/q2_view.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/sound/ambience.hpp"

namespace shooters_edge::client {
namespace con = ge::console;

namespace detail::q2_cvars {
void add_q2_fx_cvars(con::Cvars& v, ge::classic::Q2FxSwitches& x);
void add_q2(con::Console& c, GameCvarValues& values, const GameBindings& b);

}  // namespace detail::q2_cvars

}  // namespace shooters_edge::client
