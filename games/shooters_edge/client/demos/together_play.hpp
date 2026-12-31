// A JOINED MATCH WATCHED (demo_together.hpp): what the playback keeps of one, and its part of a
// frame. The demo picked plays at once; the others are joined to it on a thread and taken in when
// they are ready, with a line that says whose they are.
//
// - Jump (whatever key it is on; Space and the right mouse button by the game's own layout) goes
//   to the next player whose demo covers the moment watched, and stays where it is, saying so,
//   when no other does. Space pauses no joined match for that reason; K does.
// - `demo_track <slot>` and `demo_view <name>` go to that player's view. `demo_view` alone lists
//   the players and who has a demo of the moment.
// - A name clicked in DEMOS (`wanted`) is that player's view from the start: his own demo is the
// one
//   that plays, or a multiview's camera goes to him as soon as he is in it.
// - Where the view's demo ends and another goes on, the match goes on in that one.
// - The play bar, a skip and `demo_seek` run on the match's clock, from the first demo's start to
//   the last one's end; a place the view does not cover is watched in one that does.
//
// ge:summary The demos of one match watched as one: joined on a thread, jump to the next player's
// ge:summary view, the bar on the match's clock
// ge:keywords together-play demo_view jump next-player switch-view joined-match background-join
// ge:keywords views-series playdemo several-demos
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_together_test.cpp
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "replay/library_rows.hpp"
#include "shooters_edge/client/demos/demo_together.hpp"

namespace shooters_edge::client {

struct DemoPlayback;
struct TogetherJob;  // the files being joined on their thread

struct TogetherPlay {
  std::shared_ptr<TogetherJob> job;  // null: nothing being joined
  std::unique_ptr<Together> match;   // null: the demo plays alone
  int on = 0;                        // the view it is in
  bool jump_held = false;            // +jump as the last frame had it
  // Asked of the next step:
  int next_ask = 0;        // the next player's view, so many on
  std::string player_ask;  // this player's view ("": none)
  // Picked by name in DEMOS and not met in the recording yet: watched once he is, unless another
  // is chosen first.
  std::string wanted;
};

// The files to join to the first of `copies`, which plays: one of each other player who recorded
// the match himself. None when the first has every player's view.
std::vector<std::string> files_to_join(const std::vector<ge::replay::RecordingFacts>& copies);

// The match let go, and the thread with it.
void together_reset(TogetherPlay& g);
// The demo `t` has begun and `others` are more demos of its match: joined from here on. A series
// of one match's views (`t` its first) needs no others.
void together_begin(TogetherPlay& g, const Timedemo& t, std::vector<TogetherFile> others);

// Whether jump goes to another player in what is watched (the demos are joined, or are being).
bool together_on(const TogetherPlay& g);

// The match's clock where the demo stands, and how long it is; the demo's own when it plays alone.
double playback_now(const DemoPlayback& p, const Timedemo& t);
double playback_length(const DemoPlayback& p, const Timedemo& t);
// The match's clock less the demo's own timeline, s (0 alone): what a marker is drawn on by.
double playback_shift(const DemoPlayback& p, const Timedemo& t);

// Where the demo that was picked stands and how long it is, whoever's view is watched: what "go on
// where you stopped" keeps of it.
struct WatchedPlace {
  double at_s = 0, length_s = 0;
};
WatchedPlace picked_place(const DemoPlayback& p, const Timedemo& t);

// This frame's part, after the keys are read and before the playback acts on what they asked: the
// others taken in once joined, another view asked for taken up, and a seek or a skip on the
// match's clock turned into the view's own. A step when the view changed: the frame is drawn from
// where it stands.
std::optional<TimedemoStep> together_step(DemoPlayback& p, Timedemo& t,
                                          std::vector<std::string>& say, std::string& error);
// The view's demo ran out: the match carried on in another's. None when it is over for all.
std::optional<TimedemoStep> together_carry_on(DemoPlayback& p, Timedemo& t,
                                              std::vector<std::string>& say, std::string& error);

// `demo_view` alone: the players of the match, and who has a demo of the moment.
std::vector<std::string> together_lines(const DemoPlayback& p, const Timedemo& t);

}  // namespace shooters_edge::client
