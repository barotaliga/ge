// A CLIENT RECORDING'S OWN COMMANDS ON THE COMMANDS TRACK (engine/replay/commands.hpp): a
// multiplayer client recording keeps every command its player sent (`DemoState::commands`: the
// length, the view, the three axes, the buttons and the impulse); packed into a replay file
// (demo_v2.hpp, `secli demos pack`) they go onto the commands track as well, so a program reads a
// recording's input with `replay inputs` and no game's reader. Old client recordings by the
// thousand become input a trainer reads.
//
// THE TRACK. `commands` is `client` (the recorder's own), the player the recording's slot, each
// command's time the recording's clock when it was sent (ms), the buttons the move's bits
// (attack, jump), the select the impulse. A frame's commands are a chunk; a second of them a
// block, the reader's state started over at each, after the recording's own blocks.
//
//   demo_commands(recording, layout, frames)   the commands, a frame a list; false when the
//                                              recording keeps none (another format, none sent)
//
// ge:summary A client recording's own commands read for the commands track of its packed file
// ge:keywords demo commands-track client-recording usercmd demo-inputs pack replay-inputs qwd
// ge:keywords demo_commands command-frame recorded_commands demo_keys keys-overlay
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_commands_test.cpp tests/shooters_edge_demo_keys_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "replay/commands.hpp"
#include "replay/keys_trail.hpp"

namespace shooters_edge::client {

// The button bits a classic client's command carries, named for the track's header.
inline constexpr const char* kClientCommandButtons = "attack jump";

struct CommandFrame {
  int64_t time_ms = 0;  // the recording's clock when they were sent
  std::vector<ge::replay::PlayerCommand> commands;
};

// Every command the recording's player sent, a frame a list in order, and the track's layout.
// False (and nothing in `frames`) for a recording that is no client recording or holds none.
bool demo_commands(std::span<const uint8_t> recording, ge::replay::CommandLayout& layout,
                   std::vector<CommandFrame>& frames);

// The same commands one after another, each with its time: what the keys over a demo read when the
// recording has no commands track (`demo_keys`, replay/keys_trail.hpp).
bool recorded_commands(std::span<const uint8_t> recording, ge::replay::CommandLayout& layout,
                       std::vector<ge::replay::TimedCommand>& commands);
// `find_input`'s sources with it; `no_keys` is what a player reads when there are none.
ge::replay::InputSources recording_input(std::string no_keys = {});

// The frames written onto `track` of `w`, a second of them a block. Times never go back: a frame
// earlier than the last written is stamped with the last's time.
void write_command_blocks(ge::replay::StreamWriter& w, uint32_t track,
                          const std::vector<CommandFrame>& frames);

}  // namespace shooters_edge::client
