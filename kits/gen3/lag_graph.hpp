// THE GRAPH OF A JOINED GAME'S CONNECTION AND ITS "Connection Interrupted", as every game on this
// technology shows them on the 640 by 480 field. Two rows of bars in a square, the newest at the
// right, one bar a column of the screen:
//
// - **The upper row** is each frame drawn: how far the frame's time lay from the newest snapshot's.
//   Past it (the view is guessed ahead) the bar is yellow and stands up from the row's line;
//   short of it (the view is blended between two snapshots) blue, hanging down. 300 ms fills it.
// - **The lower row** is each snapshot: its ping in green, or yellow when the server held it
//   back for the player's rate, 900 ms filling the row; a snapshot lost is a full red bar.
//
// When the connection stops answering (`kLagUnanswered` moves with no answer), the screen says so
// and a plug blinks in the square, with the graph or without it.
//
// The memory is two rings; `LagFeed` fills them from a join's packets as frames are drawn. The
// layout is a list of plain marks: the game says where the square stands and what its pictures
// are named, and puts each mark on its own screen.
//
// ge:summary The connection's graph and its interrupted notice: rings fed by a join, laid as marks
// ge:keywords gen3 lag-graph lagometer ping dropped-snapshot rate-delayed interpolate extrapolate
// ge:keywords lag_graph lag_frame lag_snapshot lag-feed lag-mark connection-interrupted net-plug
// ge:skill gen3 ui net
// ge:test tests/gen3_lag_graph_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "gen3/screen_field.hpp"
#include "hud/net_graph.hpp"
#include "ui/draw.hpp"

namespace ge::gen3 {

inline constexpr int kLagKept = 128;       // samples a ring holds
inline constexpr int kLagFrameMs = 300;    // fills the upper row
inline constexpr int kLagPingMs = 900;     // fills the lower row
inline constexpr int kLagLost = -1;        // a snapshot that never came
inline constexpr int kLagUnanswered = 63;  // moves left unanswered: the line is interrupted
inline constexpr float kLagSquare = 48;    // the graph's side, field units

struct LagMemory {
  std::array<int32_t, kLagKept> frames{};     // ms past the newest snapshot (negative: short)
  std::array<int32_t, kLagKept> snapshots{};  // ping in ms, or kLagLost
  std::array<bool, kLagKept> held_back{};     // the snapshot was delayed for the rate
  uint32_t frame_count = 0, snapshot_count = 0;
};

// A frame drawn `ahead` ms past the newest snapshot's time.
void lag_frame(LagMemory& m, int ahead);
// A snapshot come with `ping` ms (held back for the rate or not), or `kLagLost`.
void lag_snapshot(LagMemory& m, int ping, bool held_back = false);

// The rings filled from a join's packets: call `frame` once a frame drawn.
struct LagFeed {
  LagMemory memory;

  // A new join, level or player watched: emptied, the packets already in `net` left out. `time`
  // is the newest snapshot's (ms, the game's), `now_s` the window's clock.
  void restart(const hud::NetHistory* net, int time, double now_s);
  // The packets `net` took since the last frame, then the frame itself: behind the newest
  // snapshot by one snapshot's time as it comes, ahead of it once the next is late. `held_back`:
  // the newest snapshot waited for the rate.
  void frame(const hud::NetHistory& net, int time, bool held_back, double now_s);

 private:
  uint32_t taken_ = 0;  // packets of the history already read
  int snapshot_time_ = 0, snapshot_gap_ms_ = 0;
  double snapshot_at_ = 0;
};

// One thing drawn on the field.
struct LagMark {
  enum class Kind : uint8_t { picture, bar, words };
  Kind kind = Kind::bar;
  ui::Rect at;                        // words: the first letter's cell
  ui::Color tint;                     // a bar's colour; white for the others
  std::string_view text;              // a picture's name, or the words (drawn with a shadow)
  FieldSide side = FieldSide::right;  // the edge it is held to on a wide screen
};

// What the game says of its own: where the square's top left stands and its pictures' names.
struct LagLook {
  float x = kFieldWide - kLagSquare, y = kFieldHigh - kLagSquare;
  std::string_view ground = "lagometer", plug = "gfx/2d/net";
};

struct LagShown {
  int time = 0;                // ms: the plug blinks on it
  bool graph = true;           // the graph is asked for, and the server is another machine
  int columns = 48;            // screen columns the square's 48 units cover
  bool no_prediction = false;  // the client waits for the server: "snc" over the graph
  bool interrupted = false;    // the newest commands sent have had no answer
};

// The marks added to `out` in drawing order; they hold the look's names, not copies.
void lag_graph(const LagMemory& m, const LagLook& look, const LagShown& in,
               std::vector<LagMark>& out);

}  // namespace ge::gen3
