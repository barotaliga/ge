// Quake III Arena's own settings, the parts their files share (q3_cvars.hpp): a held button
// made a pair of commands. Not part of the public API.
//
// ge:summary Quake III Arena's own settings: the held-button helper q3_cvars*.cpp share
// ge:keywords q3 cvars held-button
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#pragma once

#include "shooters_edge/games/q3/client/q3_cvars.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>

#include "console/binds.hpp"
#include "core/num_text.hpp"
#include "gen3/keys.hpp"
#include "shooters_edge/classic/gen3_video_modes.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/games/q3/client/q3_music.hpp"
#include "shooters_edge/games/q3/client/q3_net_cvars.hpp"
#include "shooters_edge/games/q3/hud/q3_roster.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"

namespace shooters_edge::client {
namespace con = ge::console;
using hud::kQ3FieldHeight;
using hud::kQ3FieldWidth;

extern const ClientModule q3_client_module;

// The game's mouse move a step (m_forward, m_side) is in its command's unit, a 127th of a held
// key; the move's own setting is in the hands' unit, a held key `kQ3WholeKey`.
inline constexpr double kQ3MouseMoveScale = net::kQ3WholeKey / 127.0;
// m_forward and m_side in the game's unit, written to the move's settings in theirs.
void add_q3_mouse_moves(con::Cvars& v);

}  // namespace shooters_edge::client
