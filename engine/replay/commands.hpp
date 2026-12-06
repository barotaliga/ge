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
// THE WEAPONS SECTION follows the commands when any command of the chunk changed the weapon in
// its player's hands or fired one (a chunk with neither ends after its commands, so a game that
// fills neither writes the bytes it always did, and a chunk written before the section existed
// reads as one with none):
//
//   count    varint: the entries that follow, each about one command of the chunk
//   gap      varint: the entry's command, counted from the one after the entry before (0: next)
//   mask     a byte: kCmdWeapon, kCmdFired
//   weapon   varint                    the weapon in the player's hands as the command ran, by
//            the game's number (the meta names them); carried over like the buttons
//   fired    varint                    the weapon that shot during the command; never carried over
//
// THE STATE A READER KEEPS (`CommandState`: each player's last command) starts over at every block
// of the stream, so a block reads on its own and a seek or a late viewer starts at any of them:
// the writer calls `commands_reset` when a block ends, the reader when one begins.
//
// THE META a stream with this track carries in its header (`commands_meta`): `commands` (who
// recorded: `server`, every player as the server ran them; `client`, the recorder's own),
// `command_buttons` (the bits' names from bit 0 up, spaces between: "attack jump use"),
// `command_view` and `command_move` (the units, as words a person reads), and `command_weapons`
// (the weapons' names from number 1 up, spaces between: "axe shotgun"; absent when the game
// records no weapons).
//
//   commands_chunk(state, commands, out)        a chunk's bytes
//   read_commands(state, chunk, out, error)     a chunk's commands appended to `out`
//   stream_commands(file, out, error)           every command of a replay file, with its time
//
// ge:summary The commands track: every player's buttons, view angles and moves, command by command
// ge:keywords commands track player-input usercmd keys buttons keystrokes mouse view-angles move
// ge:keywords commands_chunk read_commands commands_reset commands_meta stream_commands
// ge:keywords player-command command-state input-recording demo-inputs training-data
// ge:keywords weapon-fired weapon-in-hand shots command_weapons weapon_name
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
// The weapons section's mask bits.
constexpr uint8_t kCmdWeapon = 1, kCmdFired = 2;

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
  uint32_t weapon = 0;    // the weapon in hand as it ran, by the game's number (0: none, unknown)
  uint32_t fired = 0;     // the weapon that shot during it (0: no shot)
  friend bool operator==(const PlayerCommand&, const PlayerCommand&) = default;
};

// Each player's last command in the block being written or read.
struct CommandState {
  std::vector<PlayerCommand> last;  // by player slot
  std::vector<uint8_t> seen;        // 1: the slot has a command in this block
  std::vector<uint8_t> scratch;     // the writer's: one command's fields before its mask
  std::vector<uint8_t> weapons;     // the writer's: the chunk's weapons section
  std::vector<uint8_t> had;         // the reader's: 1 where a command's weapon was written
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
inline constexpr std::string_view kCommandWeapons = "command_weapons";

// What a game says about its commands, once, for the header.
struct CommandLayout {
  std::string by = "server";  // "server" or "client"
  std::string buttons;        // the bits' names from bit 0 up: "attack jump use"
  std::string view = "degrees: pitch down, yaw left, roll right";
  std::string move = "units a second: forward, right, up";
  std::string weapons;  // the weapons' names from number 1 up: "axe shotgun" ("": none recorded)
};
// The layout's meta pairs appended to `meta` (`command_weapons` only when it names any).
void commands_meta(const CommandLayout& layout, Meta& meta);
// The layout a header's meta holds; false when the stream has no commands track.
bool commands_layout(const Meta& meta, CommandLayout& out);
// The name of button `bit` in `layout` ("" when it has none).
std::string button_name(const CommandLayout& layout, int bit);
// The name of weapon `number` in `layout` ("" for 0 or a number it does not name).
std::string weapon_name(const CommandLayout& layout, uint32_t number);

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
