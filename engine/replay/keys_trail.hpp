// FEEDING THE KEYS OVERLAY (`hud/keys_overlay.hpp`): a recording's commands, loaded once, then
// asked for any player at any time.
//
//   - `InputTrack`: the commands in time order (ties keep the order they came in), plus what the
//     whole recording used: every button bit anyone held, and whether anyone moved down.
//   - `find_input` tries a replay file's commands track, then (for a replay file without one) a
//     packed recording the game unpacks, then the game's own reader; with nothing found it hands
//     back the game's words for why, which the window shows once.
//   - `held_at`: one player's latest command at a time rounded to the millisecond, and theirs
//     from up to a trail's length before it, in the order they ran.
//   - `aim_trace`: summed pointer counts when the commands kept any; otherwise how the view
//     turned between neighbours, wrapped to the nearer way round.
//
// ge:summary The keys overlay's input: a recording's commands sorted, the facts over them, the
// ge:summary sources tried in turn, one player's moment and the pointer's path
// ge:keywords keys-overlay demo-keys input-track commands moment trail mouse-path view-turn
// ge:keywords crouch pressed-buttons replay
// ge:skill replay
// ge:test tests/replay_keys_trail_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "hud/keys_overlay.hpp"
#include "replay/commands.hpp"

namespace ge::replay {

// A recording's commands ready to ask: `settle_track` sorts them and fills the two summaries.
struct InputTrack {
  CommandLayout layout;
  bool crouches = false;               // some command moved down
  uint32_t used = 0;                   // every button bit held somewhere
  std::vector<TimedCommand> commands;  // time order
};

// Sorts the commands by time, ties kept, and works out `used` and `crouches`.
void settle_track(InputTrack& track);

// The other places a game keeps commands, and its words when a recording has none.
struct InputSources {
  // A replay file with no commands track may wrap a recording of the game's own: its bytes.
  std::function<std::vector<uint8_t>(std::span<const uint8_t> file)> unpack;
  // The game's own recording read into `out`; false when it kept no commands.
  std::function<bool(std::span<const uint8_t> file, InputTrack& out)> own_reader;
  std::string no_keys;  // shown when nothing gives commands
};

// The first source's commands, settled; none (with `why` set to `no_keys`) when no source has
// any.
std::optional<InputTrack> find_input(std::span<const uint8_t> file, const InputSources& sources,
                                     std::string& why);

inline constexpr int64_t kTrailMs = 500;

// One player's commands from a trail's length before the latest at a time up to it, in run
// order; empty before the player's first command.
std::vector<PlayerCommand> held_at(const InputTrack& track, uint32_t player, double time_ms,
                                   int64_t trail_ms = kTrailMs);

// The aim over `trail`: summed pointer counts (`counts` true) when any command kept some, else
// the view's turns from the second command on.
std::vector<ui::Vec2> aim_trace(std::span<const PlayerCommand> trail, bool& counts);

// The overlay's picture of `player` at `time_ms`.
hud::KeysPicture keys_picture(const InputTrack& track, uint32_t player, double time_ms,
                              int64_t trail_ms = kTrailMs);

}  // namespace ge::replay
