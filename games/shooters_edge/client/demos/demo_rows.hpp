// A CLIENT RECORDING READ INTO TRAINING ROWS for the bots' net (kits/shooterbots/net_view.hpp,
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
// KNOCKED ROWS (`RowKnock`): a recording shows a person on his way and never off it, so a net
// taught on it alone has no answer once it has drifted a little, and drifts on. A share of the
// samples gives one more row, the same moment with the body knocked off it: a step aside, the view
// turned away, or the speed gone; its answer is the way back: the keys that go for the place the
// person was `kKnockAhead_s` on, as they lie to the view he then has, and the turn that brings the
// view back to his by then. Its goals are the person's own, from where the body now is. Drawn from
// `RowKnock::seed`, so the same recording gives the same rows; fire is not told
// (`kNetPickUnknown`).
//
// THE MATCH each sample carries (`match_of`, the view's 108..117): the mode from who plays (the
// server's `teamplay`, then the sides' sizes: one a side a duel, two a 2on2, three or more a
// 4on4; no teams, two players a duel and more a free-for-all), the lead from the frags (his team's
// sum less the best other team's; his own less the best other player's), his own rank among every
// player by frags (ties share the better place) and his frags less the best other player's, the
// time left from the server's `timelimit` and its match clock: the `status` key (`Countdown`,
// `Standby`: the match has not begun, no time; `N min left`: the match runs, started N minutes
// short of the limit when that key first said so), and with no `status` key at all the level's
// first frame as the start.
//
// THE ROWS FILE (`.gerows`, little-endian; the trainer reads it), kept small because a store holds
// millions of rows (a row is 118 floats and 5 picks: 477 bytes as they are, about an eighth
// packed):
//   8 bytes  the magic "GEROWS2\0"
//   u32      the view's version, u32 inputs, u32 heads, then a u32 size a head
//   then blocks of up to `kRowsBlock` rows, each: u32 rows, u32 packed bytes, then one raw deflate
//   stream (RFC 1951; any inflater, Python's own zlib among them) holding the block COLUMN BY
//   COLUMN: each input as `rows` 16-bit floats (IEEE half, rounded to
//   nearest even; the view's values are small, so a half keeps three digits), its low bytes and
//   then its high bytes, then each head's picks as `rows` bytes. A column's bytes are alike, so
//   they pack about four times smaller than the halves alone (measured: 8.2 times smaller than
//   the floats on a dm4 recording).
// Files of the same header are joined by appending their blocks.
//
// ge:summary A client recording's commands read into the bots' net's training rows; the rows file
// ge:keywords demo rows training-rows demo_row_tracks rows_of_track gerows commands usercmd keys
// ge:keywords hindsight-goal segment bot-ml imitation behaviour-cloning client-recording
// ge:skill shooterbots replay bots
// ge:test tests/shooters_edge_demo_rows_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "shooter/world.hpp"
#include "shooterbots/net_view.hpp"
#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

inline constexpr float kRowTeleport = 96;     // a step this long between frames cuts the track
inline constexpr double kRowGapS = 0.25;      // so does a clock gap longer than this, s
inline constexpr double kRowLeastS = 1.0;     // a segment shorter than this gives no rows, s
inline constexpr double kKnockAhead_s = 0.4;  // a knocked row is back on the way this soon, s
inline constexpr float kKnockAside = 112;     // the farthest it is knocked aside, units
inline constexpr float kKnockTurn = 75;       // and its view turned, degrees
inline constexpr float kRowIdleSpeed =
    40;  // standing this still with no key down gives no row, units/s

struct RowSample {
  double t = 0;
  ge::shooter::Vec3f origin, velocity;
  float yaw = 0, pitch = 0;
  ge::shooterbots::NetAction action;
  ge::shooterbots::NetMatch match;
  ge::shooterbots::NetArms arms;  // what he carries (not known from a server recording yet)
  ge::shooterbots::NetTalk talk;  // what his mates last said (their team lines; times as `t`)
  int segment = 0;
  float sure = 1;  // how sure the hands are (1 read off commands; a guess's odds, mvd_keys.hpp)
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
  // His mates' team lines heard, those that say something of a place (`net_spot_of`), and those
  // whose place was found on the map (an item the recording shows, a place name it carries or the
  // map's `.loc` file names: `RowLocs`).
  int64_t lines = 0, lines_placed = 0, lines_found = 0;
};

// The match clock `match_of` keeps over one level.
struct MatchClock {
  double start = -1;    // when the match began on the recording's clock (below 0: not yet)
  double level_t = -1;  // the level's first frame
  std::string status;   // the `status` key last seen
};

// What a player carries by his stats (QuakeWorld's), and the weapon slot in his hand (1..8; 0
// when the stats name none).
ge::shooterbots::NetArms arms_of_stats(const int32_t (&stats)[kStatCount]);
int weapon_slot_of_stats(const int32_t (&stats)[kStatCount]);

// The match round `slot` in the frame `s` holds.
ge::shooterbots::NetMatch match_of(const DemoState& s, int slot, MatchClock& clock);

// How many of a track's samples give a knocked row as well (0 none, 1 every one).
struct RowKnock {
  float share = 0;
  uint32_t seed = 1;
};

struct RowSet {
  std::vector<float> views;    // `kNetInputs` a row
  std::vector<uint8_t> picks;  // `kNetHeads` a row
  int64_t rows() const { return static_cast<int64_t>(picks.size()) / ge::shooterbots::kNetHeads; }
};

// A map's place names from outside the recording (its `.loc` file: the game's `locs/<map>.loc`, or
// a folder of them), added to `out`; the reader asks once a level. Empty: the recording's alone.
using RowLocs = std::function<void(const std::string& map, ge::shooter::Locs& out)>;

// `opened` (a client recording as `open_demo` left it) read to its end. False with the reason
// and the next step when it is another format or a frame does not read.
bool demo_row_tracks(const Demo& opened, RowRead& out, std::string& error,
                     const RowLocs& locs = {});
// `track`'s rows in `world` (its map's), added to `out`: a row for each sample at least `least`
// sure (every sample still sets the goals of the rows before it).
void rows_of_track(const ge::shooter::MoveWorld& world, const RowTrack& track, RowSet& out,
                   float least = 0, const RowKnock& knock = {});
// The rows file's header, and `rows` as its rows.
inline constexpr int kRowsBlock = 65536;
std::vector<uint8_t> rows_header();
void append_rows(const RowSet& rows, std::vector<uint8_t>& file);
// The same file for another view (the keys model's, mvd_keys.hpp): its version, its inputs and
// its heads' sizes; `rows` holds `inputs` floats and `head_sizes.size()` picks a row.
std::vector<uint8_t> rows_header_of(uint32_t version, int inputs, std::span<const int> head_sizes);
void append_rows_of(const RowSet& rows, int inputs, int heads, std::vector<uint8_t>& file);
// A rows file read back into `out` (its views through the halves). False with the reason and the
// next step when it is not a rows file, is of another view than this build's, or is damaged.
bool read_rows(std::span<const uint8_t> file, RowSet& out, std::string& error);
// A float as a half's bits and back (round to nearest even; overflow to infinity).
uint16_t half_of(float v);
float float_of_half(uint16_t h);

}  // namespace shooters_edge::client
