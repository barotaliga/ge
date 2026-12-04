// THE COMMANDS TRACK (docs/tv.md's `commands` kind, § Players' input): what every player's hands
// did, command by command, as the game ran it: the buttons held, the view's angles, the move asked
// for and how long it lasted. A recording that holds where players were says what happened; this
// track says what each player pressed to make it happen, which a keys overlay shows, a referee
// reads and a bot learns from. Any game writes it beside its own tracks, and a reader needs no
// game code: the header's meta names the buttons' bits.
//
// A CHUNK is the commands of one stretch of time (a server frame, a client frame), in the order the
// game ran them: a count, then each command as its player, a mask of what changed since that
// player's command before, and the changed fields alone. A player who holds still costs two bytes
// a command.
//
//   player   varint: the game's slot for the player
//   mask     a byte: kCmdMsec, kCmdButtons, kCmdPitch, kCmdYaw, kCmdRoll, kCmdMove, kCmdSelect,
//            kCmdMouse
//   msec     varint                    how long the command lasted
//   buttons  varint                    the buttons held, a bit each (the meta names them)
//   pitch, yaw, roll   a varint each   the view's angles, in the game's own degrees and sense: a
//            32-bit float's bits XORed with the bits it had in the player's command before (a
//            small turn keeps the top bits, so the number is small)
//   move     three varints             forward, right and up, in the game's own units, as floats
//            written the same way
//   select   zig-zag varint            what the command chose (a weapon, an impulse); sent each
//            command it is not 0, never carried over
//   mouse    two zig-zag varints       the pointer's raw counts right and down during the command,
//            where the recorder is the player's own machine; never carried over
//
// THE STATE A READER KEEPS (`CommandState`: each player's last command) starts over at every block
// of the stream, so a block reads on its own and a seek or a late viewer starts at any of them:
// the writer calls `commands_reset` when a block ends, the reader when one begins.
//
// THE META a stream with this track carries in its header (`commands_meta`): `commands` (who
// recorded: `server`, every player as the server ran them; `client`, the recorder's own),
// `command_buttons` (the bits' names from bit 0 up, spaces between: "attack jump use"),
// `command_view` and `command_move` (the units, as words a person reads).
//
//   commands_chunk(state, commands, out)        a chunk's bytes
//   read_commands(state, chunk, out, error)     a chunk's commands appended to `out`
//   stream_commands(file, out, error)           every command of a replay file, with its time
//
// ge:summary The commands track: every player's buttons, view angles and moves, command by command
// ge:keywords commands track player-input usercmd keys buttons keystrokes mouse view-angles move
// ge:keywords commands_chunk read_commands commands_reset commands_meta stream_commands
// ge:keywords player-command command-state input-recording demo-inputs training-data
// ge:skill replay
// ge:test tests/replay_commands_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "replay/stream.hpp"

namespace ge::replay {

// The mask's bits: which fields follow.
constexpr uint8_t kCmdMsec = 1, kCmdButtons = 2, kCmdPitch = 4, kCmdYaw = 8, kCmdRoll = 16,
                  kCmdMove = 32, kCmdSelect = 64, kCmdMouse = 128;

// The most player slots a chunk may name (a damaged chunk is refused past it).
constexpr uint32_t kCommandPlayers = 1024;

// One command of one player, as the game ran it.
struct PlayerCommand {
  uint32_t player = 0;    // the game's slot
  uint32_t msec = 0;      // how long it lasted
  uint32_t buttons = 0;   // the buttons held, a bit each
  float view[3] = {};     // pitch, yaw, roll
  float move[3] = {};     // forward, right, up
  int32_t select = 0;     // a weapon or an impulse chosen with it (0: none)
  int32_t mouse[2] = {};  // raw counts right and down (0, 0 from a server)
  friend bool operator==(const PlayerCommand&, const PlayerCommand&) = default;
};

// Each player's last command in the block being written or read.
struct CommandState {
  std::vector<PlayerCommand> last;  // by player slot
  std::vector<uint8_t> seen;        // 1: the slot has a command in this block
  std::vector<uint8_t> scratch;     // the writer's: one command's fields before its mask
};

// The state started over: at each block's end when writing, at each block's start when reading.
void commands_reset(CommandState& s);
// A chunk for `commands` (in the order run) appended to `out`. Bit patterns are kept: a float
// reads back as the very bits written.
void commands_chunk(CommandState& s, std::span<const PlayerCommand> commands,
                    std::vector<uint8_t>& out);
// A chunk's commands appended to `out`. False with `error` (what was damaged and where) and `out`
// as it was when the chunk is cut short or names a slot past kCommandPlayers.
bool read_commands(CommandState& s, std::span<const uint8_t> chunk, std::vector<PlayerCommand>& out,
                   std::string& error);

// The meta words (above). `kCommandsBy` present says the stream has the track.
inline constexpr std::string_view kCommandsBy = "commands";
inline constexpr std::string_view kCommandButtons = "command_buttons";
inline constexpr std::string_view kCommandView = "command_view";
inline constexpr std::string_view kCommandMove = "command_move";

// What a game says about its commands, once, for the header.
struct CommandLayout {
  std::string by = "server";  // "server" or "client"
  std::string buttons;        // the bits' names from bit 0 up: "attack jump use"
  std::string view = "degrees: pitch down, yaw left, roll right";
  std::string move = "units a second: forward, right, up";
};
// The layout's four meta pairs appended to `meta`.
void commands_meta(const CommandLayout& layout, Meta& meta);
// The layout a header's meta holds; false when the stream has no commands track.
bool commands_layout(const Meta& meta, CommandLayout& out);
// The name of button `bit` in `layout` ("" when it has none).
std::string button_name(const CommandLayout& layout, int bit);

// A command with when the game ran it: its chunk's time.
struct TimedCommand {
  int64_t time_ms = 0;
  PlayerCommand command;
};
// Every command of a replay file's commands track, in file order. False with `error` when the
// bytes are no replay file, the file has no commands track (`error` says so and how a server
// records one), or a chunk is damaged; a file cut short gives every whole block's commands.
bool stream_commands(std::span<const uint8_t> file, CommandLayout& layout,
                     std::vector<TimedCommand>& out, std::string& error);

}  // namespace ge::replay
