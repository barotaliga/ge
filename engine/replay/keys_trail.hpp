// FEEDING THE KEYS OVERLAY (`hud/keys_overlay.hpp`): a recording's commands, loaded once, then
// asked for any player at any time.
//
//   - `InputTrack`: the commands in time order (ties keep the order they came in) and their
//     layout; beside them a `TrackSummary` of the whole recording, which decides the extra keys
//     and says where each player's commands stand.
//   - `find_input` tries a replay file's commands track, then (for a replay file without one) a
//     packed recording the game unpacks, then the game's own reader; with nothing found it hands
//     back the game's words for why, which the window shows once.
//   - `held_at`: one player's latest command at a time rounded to the millisecond, and theirs
//     from up to a trail's length before it, in the order they ran. Asked every frame drawn, so
//     it halves its way through that player's own places and reads only the trail: a frame costs
//     the same early and late in a match, however long the recording.
//   - `aim_trace`: summed pointer counts when the commands kept any; otherwise how the view
//     turned between neighbours, wrapped to the nearer way round.
//
// ge:summary The keys overlay's input: a recording's commands in time order, a summary of them,
// ge:summary the sources tried in turn, a trail at a time and where the aim went
// ge:keywords keys-overlay demo-keys input-track commands moment trail mouse-path view-turn
// ge:keywords crouch pressed-buttons replay player-places per-player-index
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

// One player's stretch of `TrackSummary::places`: from `first`, `count` of them.
struct PlayerPlaces {
  uint32_t player = 0;
  size_t first = 0, count = 0;
};

// What the whole recording did, read once by `settle_track`: which extra keys the overlay draws,
// and where each player's commands are.
struct TrackSummary {
  uint32_t bits_ever_down = 0;  // the union over the recording
  bool ever_lower = false;      // a DUCK key is drawn
  // Indices into the settled commands, one player's after another's, each player's in time order.
  std::vector<uint32_t> places;
  std::vector<PlayerPlaces> players;  // by player number
};

// A recording's commands ready to ask.
struct InputTrack {
  std::vector<TimedCommand> commands;
  CommandLayout layout;
  TrackSummary summary;
};

// Puts `commands` in time order (ties as they came) and returns the summary of them, which holds
// until the commands change.
TrackSummary settle_track(std::vector<TimedCommand>& commands);

// The other places a game keeps commands, and its words when a recording has none.
struct InputSources {
  // A replay file with no commands track may wrap a recording of the game's own: its bytes.
  std::function<std::vector<uint8_t>(std::span<const uint8_t> file)> unpack;
  // The game's own recording read into a layout and commands; false when it kept none.
  std::function<bool(std::span<const uint8_t> file, CommandLayout& layout,
                     std::vector<TimedCommand>& commands)>
      own_reader;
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
