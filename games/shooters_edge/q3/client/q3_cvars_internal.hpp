// Quake III Arena's own settings, the parts their files share (q3_cvars.hpp): a held button
// made a pair of commands. Not part of the public API.
//
// ge:summary Quake III Arena's own settings: the held-button helper q3_cvars*.cpp share
// ge:keywords q3 cvars held-button
// ge:skill console shooter
// ge:test tests/shooters_edge_q3_game_screen_test.cpp
#pragma once

#include "shooters_edge/q3/client/q3_cvars.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>

#include "console/binds.hpp"
#include "core/num_text.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/q3/client/q3_music.hpp"
#include "shooters_edge/q3/client/q3_net_cvars.hpp"
#include "shooters_edge/q3/defs/q3_keys.hpp"
#include "shooters_edge/q3/defs/q3_video_modes.hpp"
#include "shooters_edge/q3/hud/q3_roster.hpp"

namespace shooters_edge::client {
namespace con = ge::console;
using hud::kQ3FieldHeight;
using hud::kQ3FieldWidth;

extern const ClientModule q3_client_module;

// The game's mouse move a step (m_forward, m_side) is in its command's unit, a 127th of a held
// key; the move's own setting is in the hands' unit, a held key 320 (q3/net/q3_remote.cpp).
inline constexpr double kQ3MouseMoveScale = 320.0 / 127.0;
// m_forward and m_side in the game's unit, written to the move's settings in theirs.
void add_q3_mouse_moves(con::Cvars& v);

namespace detail::q3_cvars {
// `+<name>` and `-<name>`: the game's numbered button `bit` held in every join's moves.
inline void add_q3_held_button(con::Console& c, const std::string& name, int bit,
                               std::string_view does) {
  if (c.has_command("+" + name)) return;
  c.add_command("+" + name, "+" + name + ": " + std::string(does) + " while held.",
                [bit](con::Console&, const con::Args&) {
                  Q3HeldButtons& b = q3_held_buttons();
                  b.held |= 1 << bit;
                  b.pressed |= 1 << bit;
                });
  c.add_command("-" + name, "-" + name + ": Lets the button go.",
                [bit](con::Console&, const con::Args&) { q3_held_buttons().held &= ~(1 << bit); });
}

}  // namespace detail::q3_cvars

}  // namespace shooters_edge::client
