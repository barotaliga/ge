// THE COMMANDS A FRAME RAN, FOR A RECORDING: the rules' loop keeps every player's command as it
// ran it (`ge::shooter::Server::ran`, shooter/server.hpp); a server game hands them to the server
// core's recorder (`ServerGame::tv_commands`, engine/server/server.hpp), which writes them on the
// recording's commands track (engine/replay/commands.hpp). Quake, QuakeWorld and Quake II run
// their players' commands through the same loop, so one hand-over serves them all: each command
// with its player's slot, its length, its buttons as the game's own bits, the view's angles in
// degrees as the client sent them, the move in units a second and the impulse as the choice.
//
//   ran_commands(sv, out)   the frame's commands appended to `out`, in the order run
//
// ge:summary The commands a shooter's frame ran, handed to the recorder's commands track
// ge:keywords commands-track tv_commands player-input usercmd ran recording demo-inputs
// ge:keywords ran_commands command_buttons
// ge:skill replay shooter
// ge:test tests/shooters_edge_commands_ran_test.cpp
#pragma once

#include <vector>

#include "replay/commands.hpp"
#include "shooter/server.hpp"

namespace shooters_edge::server {

// The meta's words for the loop's buttons (shooter/pmove.hpp's kButton*), bit 0 up.
inline constexpr const char* kLoopButtons = "attack jump use attack2";

inline void ran_commands(const ge::shooter::Server& sv,
                         std::vector<ge::replay::PlayerCommand>& out) {
  for (const ge::shooter::RanCommand& r : sv.ran) {
    ge::replay::PlayerCommand c;
    c.player = static_cast<uint32_t>(r.slot);
    c.msec = r.cmd.msec;
    c.buttons = r.cmd.buttons;
    c.view[0] = r.cmd.angles.x;
    c.view[1] = r.cmd.angles.y;
    c.view[2] = r.cmd.angles.z;
    c.move[0] = r.cmd.forward;
    c.move[1] = r.cmd.side;
    c.move[2] = r.cmd.up;
    c.select = r.cmd.impulse;
    out.push_back(c);
  }
}

}  // namespace shooters_edge::server
