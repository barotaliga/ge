// A CLIENT RECORDING READ INTO TRAINING ROWS for the bots' net (genres/shooterbots/net_view.hpp,
// docs/goals/M82.md): every command the recording player sent while alive and playing becomes a
// row of what he could see of his place in the map (the net's view) and what his hands did (the
// net's answer). A client recording alone keeps the commands themselves (`DemoState::commands`),
// at the player's own frame rate; no other format is read here.
//
// TWO STEPS, so the map is asked only once the whole track is known:
// - `demo_row_tracks`: one pass over the recording, nothing drawn. Each command gives a SAMPLE:
//   the player's origin and velocity as the frame before it left them, the view the command
//   before it was sent with, and the hands: the axes' signs, the jump and attack buttons, and the
//   view's turn from the command before over the command's own length. A track a map; a track is
//   cut into SEGMENTS wherever the player is not simply playing on: dead, watching, the level's
//   end, a pause, no velocity sent, a teleport (a step of `kRowTeleport` units or more between
//   frames), a clock gap over `kRowGapS`.
// - `rows_of_track`: each sample's goals are where the player first was `kNetGoalNear` and
//   `kNetGoalFar` units away later in the same segment (its end when it ends sooner); a sample
//   where he stands still with no key down makes no row (waiting teaches no way of moving), then
//   the net's view at the sample in the map's world. The row's turn rates are the view's turn over
//   the next `kNetTurnS` of the segment (a mouse moves in bursts: one command's turn is mostly
//   none, which teaches a net never to turn). A segment shorter than `kRowLeastS` gives none.
//
// THE ROWS FILE (`.gerows`, little-endian; the trainer reads it):
//   8 bytes  the magic "GEROWS1\0"
//   u32      the view's version, u32 inputs, u32 heads, then a u32 size a head
//   then a row after a row: `inputs` f32, `heads` bytes (each head's pick)
// Files of the same header are joined by appending their rows.
//
// ge:summary A client recording's commands read into the bots' net's training rows; the rows file
// ge:keywords demo rows training-rows demo_row_tracks rows_of_track gerows commands usercmd keys
// ge:keywords hindsight-goal segment bot-ml imitation behaviour-cloning client-recording
// ge:skill shooterbots replay bots
// ge:test tests/shooters_edge_demo_rows_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/world.hpp"
#include "shooterbots/net_view.hpp"
#include "shooters_edge/client/demo.hpp"

namespace shooters_edge::client {

inline constexpr float kRowTeleport = 96;  // a step this long between frames cuts the track
inline constexpr double kRowGapS = 0.25;   // so does a clock gap longer than this, s
inline constexpr double kRowLeastS = 1.0;  // a segment shorter than this gives no rows, s
inline constexpr float kRowIdleSpeed =
    40;  // standing this still with no key down gives no row, units/s

struct RowSample {
  double t = 0;
  ge::shooter::Vec3f origin, velocity;
  float yaw = 0, pitch = 0;
  ge::shooterbots::NetAction action;
  int segment = 0;
};

struct RowTrack {
  std::string map;
  std::vector<RowSample> samples;  // in time order
  int segments = 0;
};

struct RowRead {
  std::vector<RowTrack> tracks;  // one a level played, in order
  std::string player;            // the recording player's name
  int64_t frames = 0, commands = 0;
  double seconds = 0;
};

struct RowSet {
  std::vector<float> views;    // `kNetInputs` a row
  std::vector<uint8_t> picks;  // `kNetHeads` a row
  int64_t rows() const { return static_cast<int64_t>(picks.size()) / ge::shooterbots::kNetHeads; }
};

// `opened` (a client recording as `open_demo` left it) read to its end. False with the reason
// and the next step when it is another format or a frame does not read.
bool demo_row_tracks(const Demo& opened, RowRead& out, std::string& error);
// `track`'s rows in `world` (its map's), added to `out`.
void rows_of_track(const ge::shooter::MoveWorld& world, const RowTrack& track, RowSet& out);
// The rows file's header, and `rows` as its rows.
std::vector<uint8_t> rows_header();
void append_rows(const RowSet& rows, std::vector<uint8_t>& file);

}  // namespace shooters_edge::client
