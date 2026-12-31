// THE DEMOS OF ONE MATCH PLAYED AS ONE. Two or more players recorded the same match, each through
// their own eyes. Joined, their recordings are one demo of several views: it plays on one clock,
// the match's, the view goes from one player's recording to another's at the same moment, and
// where one player's recording begins late or stops early another's carries the match on.
//
// THE FILES STAY AS THEY ARE. `join_demos` reads each one through on a thread while the one picked
// already plays: which levels it holds and whose eyes it is, a scan of it for its highlights, and
// snapshots along it, so that taking its view up at any moment is quick. The engine's merge
// (replay/sync.hpp) says where each one lies on the match's clock, from the server's clock, the
// lines and frags they all saw, or where the players stood. One that does not open, holds every
// player's view already or lies nowhere on that clock is left out, and `notes` says so.
//
// THE MATCH'S CLOCK runs in seconds through every level any of them recorded, a level's part
// beginning where the first of its recordings does. A view's own timeline (timedemo.hpp's) is
// what its recording, scan and highlights are counted on; `match_at` and `line_at` go between.
//
// A view covers a moment when its recording was running then. A switch goes only to one that does.
//
// ge:summary Several players' demos of one match joined in memory: the match's clock, who has a
// ge:summary view at a moment, one view left for another
// ge:keywords demo-together join_demos joined-match multi-view pov several-demos same-match
// ge:keywords switch-view next-view match-clock take_view cover views-series
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_together_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "replay/sync.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"

namespace shooters_edge::client {

// A level's marks as the engine's sync takes them.
ge::replay::ViewTimeline view_timeline(const ViewMarks& marks);

// One of a match's files, as read from its folder.
struct TogetherFile {
  std::string name;
  std::vector<uint8_t> bytes;
};

// A corner of a view's timeline against its level's own time: from `line_s` on, the two run
// together (the timeline leaves out a recording's stalls, the level's time does not).
struct TogetherCorner {
  double local_s = 0, line_s = 0;
};

// One level of a view's recording.
struct TogetherLevel {
  std::string map;
  int slot = -1;                     // whose eyes, in the recording's own slots
  std::string player;                // their name as it shows ("": not known)
  int64_t start_ms = 0, end_ms = 0;  // on the level's own time
  ge::replay::ViewSync sync;         // that time on the level's common clock
  int level = -1;                    // the match's level it is (-1: placed on none)
  std::vector<TogetherCorner> corners;
};

struct TogetherView {
  std::string name;  // the file's
  std::vector<TogetherLevel> levels;
  // The recording read through once, its snapshots taken; empty while it is the one playing.
  Timedemo run;
  DemoScan scan;
};

// One level of the match: where its part of the match's clock begins, how long it is, and what its
// common clock reads there.
struct TogetherSpan {
  std::string map;
  double from_s = 0, length_s = 0;
  int64_t origin_ms = 0;
};

struct Together {
  std::vector<TogetherView> views;  // [0]: the one that was picked
  std::vector<TogetherSpan> levels;
  std::vector<std::string> notes;  // the files left out, and why
  double length_s = 0;             // the match's clock from its start to its end
};

// `files` joined, the first being the one that plays. False with `error` when fewer than two of
// them lie on one clock. `module`: the game whose recordings they are. `stop` true gives up.
bool join_demos(std::vector<TogetherFile> files, const ClientModule* module,
                const std::atomic<bool>& stop, Together& out, std::string& error);

// One player's name as two recordings may write it: capitals make no difference.
bool same_name(std::string_view a, std::string_view b);

// Where on the match's clock a view's timeline stands at `line_s`, s.
double match_at(const Together& m, int view, double line_s);
// The view's timeline at `match_s`; -1 where its recording was not running.
double line_at(const Together& m, int view, double match_s);
// Whose eyes the view is at `match_s` ("" when it covers nothing there, or no name is known).
std::string player_at(const Together& m, int view, double match_s);

// The next view after `on`, in order and round, that covers `match_s` with a moment left to watch
// (`kTogetherLeastS`); -1 when none but `on` does.
inline constexpr double kTogetherLeastS = 1;
int next_view(const Together& m, int on, double match_s);
// The view through the eyes of the player named `player` at `match_s`; -1 when there is none.
int view_of(const Together& m, std::string_view player, double match_s);
// What plays at `match_s` for one watching `on`: `on` itself while it covers it, else the next
// view that does, else (`match_s` moved there) the view that begins soonest after it; -1 past
// the last.
int view_for(const Together& m, int on, double& match_s);

// The view `to` taken up at `match_s` in place of `on`, whose recording and scan `t` and `scan`
// hold and which are put back in the match. `new_level` when the level's world has to be made
// again: another map, or models in another order. `t` is unchanged on an error.
TimedemoStep take_view(Together& m, int on, int to, double match_s, Timedemo& t, DemoScan& scan,
                       std::string& error);

}  // namespace shooters_edge::client
