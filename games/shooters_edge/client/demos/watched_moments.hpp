// THE PLAYER WATCHED, FRAME BY FRAME: what a demo, a match watched on a server or a TV stream shows
// of the player whose eyes are drawn, gathered for `controls_record` (platform/controls_deck.hpp's
// `ControlsHost::watched`; docs/input.md § Another player's controls).
//
// `frame` is told every frame of the stream as it is read, drawn or not, so a demo played at many
// times its speed loses nothing. HIS COMMANDS come from whichever source has them:
// - a recording of ours: the commands track read when it was opened (`Demo::keys`);
// - a client's own recording: the commands in it, each shown by the frame whose packet says the
//   server had it;
// - a TV stream: handed in as they arrive (`commands`);
// - our server, watching a match on it: beside the frame (`DemoState::watched`).
// A frame at time T shows him after every command up to T. Without any the frames alone are given,
// and the engine works the keys out with the game's move (`WatchedRow::move`).
//
// HIS SPEED AS THE RECORDING BEGINS. A QuakeWorld match's recording doesn't tell it, and one's own
// player must start with it. The last frames are kept for that: his commands since then are run
// through the game's move from a guessed speed, and the guess is put right by how far that lands
// from where he truly came to (`speed_between`).
//
// ge:summary The watched player's moments and commands gathered off a demo, a server or a stream
// ge:keywords watched-moments controls_record watched-player demo-player-controls commands-track
// ge:keywords start-speed speed_between
// ge:skill input replay shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#pragma once

#include <deque>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "input/controls_watch.hpp"
#include "replay/commands.hpp"
#include "replay/keys_trail.hpp"
#include "replay/watched_wire.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/watched_row.hpp"

namespace shooters_edge::client {

class WatchedMoments {
 public:
  // What is watched now: "demo", "server" or "stream", by whose module, over which map (null: none
  // loaded). Told every window frame; another source or another map starts afresh.
  void source(std::string_view from, const WatchedRow* row, const LoadedMap* map);
  // A frame of it, read. `time`: when it shows him, on the clock its commands are stamped with.
  void frame(const Demo& d, double time);
  // He is no longer watched (flying free, his seat empty).
  void nobody();
  // Commands as they arrive beside the frames, `lost` missing before them.
  void commands(std::span<const ge::replay::TimedCommand> now,
                const ge::replay::CommandLayout& layout, int lost = 0);
  // Commands are coming: a frame that has none yet is not taken for a source without.
  void promises_commands(bool yes) { promised_ = yes; }

  // Every moment since the last call, the present one last (that alone the first time, and while
  // nothing moves on). Empty: nobody is watched.
  std::vector<ge::input::Watched> take();
  // The game's move over the map, for the keys worked out; empty when it has none.
  ge::input::FitStep moves();
  double picture() const { return move_ ? move_->picture() : 0; }  // WatchedMove's, once asked
  const WatchedRow* row() const { return row_; }
  bool any() const { return seen_; }

 private:
  // A frame past, for the speed a recording begins with.
  struct Past {
    double t = 0;
    ge::input::ControlsPlace place;
    bool on_ground = false;
  };
  void clear();
  void commands_of(const Demo& d, double from, double to, ge::input::Watched& w);
  void let_go(const Demo& d, const ge::replay::CommandLayout& layout, ge::input::Watched& w);
  void read_told(const Demo& d, double time);
  void put_command(const ge::replay::PlayerCommand& c, const ge::replay::CommandLayout& layout,
                   ge::input::Watched& w);
  void speed_between(ge::input::Watched& w);
  WatchedMove* move();

  std::string from_ = "demo";
  const WatchedRow* row_ = nullptr;
  const LoadedMap* map_ = nullptr;
  std::unique_ptr<WatchedMove> move_;
  const Demo* last_demo_ = nullptr;

  ge::input::Watched now_;  // the newest moment
  bool seen_ = false;
  std::array<double, 2> turn_{};  // WatchedRow::turned as the frame has it
  bool turn_told_ = true;         // false: worked out from his commands and his view (`let_go`)
  bool turned_ = false;           // the last frame's teleport toggle (DemoState::teleport_bit)
  int chosen_ = -1;               // the weapon he last asked for
  bool asked_ = false;            // someone records: the moments are kept until taken
  int idle_ = 0;                  // frames since anyone asked
  std::vector<ge::input::Watched> kept_;
  std::deque<Past> past_;
  std::deque<std::vector<ge::input::WatchedCommand>> past_commands_;  // before each of `past_`

  bool promised_ = false;
  ge::replay::CommandLayout layout_;
  std::deque<ge::replay::TimedCommand> waiting_;  // arrived, not yet shown by a frame
  std::deque<ge::replay::PlayerCommand> due_;     // stamped by now, not yet run by the frame
  int64_t ran_to_ = -1;                           // WatchedRow::ran_to at the last frame
  int lost_ = 0;
  ge::replay::WatchedReceiver told_;  // our server's packets (DemoState::watched)
  uint64_t told_read_ = 0;
  std::deque<DemoCmd> sent_;  // a client recording's, not yet had by the server
  int64_t shown_ = -1;        // the last of them a frame showed
};

}  // namespace shooters_edge::client
