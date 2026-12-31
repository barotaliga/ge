// A RECORDING OF ONE VIEW AS A TIMELINE: what several views of one match are lined up by. One
// player's recording (a single-player demo, a client recording, Quake II's or Quake III Arena's
// own) is read once, level by level,
// into three kinds of marks on the view's own time, which starts at 0 on the level's first frame:
//
// - THE CLOCK: the server's time where a frame carries it. A single-player demo states it in
//   every frame, as Quake II's and Quake III Arena's recordings do, so two such views of one
//   match line up exactly; a client recording states none.
// - EVENTS: each line the server printed (a death, a pickup said aloud, talk), keyed by its text
//   with the colour bit off every letter. Every view in earshot holds the same key for the same
//   happening, at its own time. A player's frags reaching a new count is an event too
//   (`frags_key`: who and the count), which every view is told at once.
// - PATHS: where the view's own player and each player it saw stood, frame by frame: one path
//   a player, its points in time order, with nothing in it while he was out of sight (a reader
//   takes a long hole as a break). `step` is how fine the format writes a coordinate, so a fit
//   of two paths does not chase rounding. Quake II's and Quake III Arena's recordings give
//   their own player's path alone.
//
// ge:summary One view's recording read into a timeline of clock marks, events and players' paths
// ge:keywords demo-timeline view-timeline sync merge clock events paths single-view dem qwd
// ge:keywords demo_timelines print-key player-path dm2 dm_68
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_timeline_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

struct TimelineClock {
  int64_t local_ms = 0, server_ms = 0;
};
struct TimelineEvent {
  int64_t local_ms = 0;
  uint64_t key = 0;
};
struct TimelinePoint {
  int64_t local_ms = 0;
  float x = 0, y = 0, z = 0;
};
struct TimelinePath {
  int player = -1;  // a slot
  std::vector<TimelinePoint> points;
};

struct ViewMarks {
  DemoFormat format = DemoFormat::single;
  std::string map;
  int player = -1;                   // the slot whose view it is
  int64_t start_ms = 0, end_ms = 0;  // the level's first and last frame on the view's time
  float step = 0.125f;               // a coordinate's precision, units
  std::vector<TimelineClock> clock;
  std::vector<TimelineEvent> events;
  std::vector<TimelinePath> paths;  // one a player seen, slots rising
  // The level alone as a recording of the same format, when the file runs through several
  // levels (empty when it holds one: the file is the level).
  std::vector<uint8_t> alone;
};

// Whether a level's time starts (again) at a frame that reads `time`, `began` being its start so
// far and `last_ms` where its last frame lies. Its opening blocks may state no time: they read
// the clock of the level before, or 0 in a game that has gone on for long.
constexpr bool level_starts_at(double time, double began, int64_t last_ms) {
  return last_ms == 0 && (time < began || time > began + 1.0);
}

// A printed line's key: FNV-1a over its letters with the colour bit off and the line's end
// trimmed, so the same line reads the same in every view.
uint64_t print_key(std::string_view text);

// The key of slot `player`'s frags becoming `count`.
uint64_t frags_key(int player, int count);

// `recording` (any form `open_demo` takes, of one view) as a timeline a level. False with
// `error` when it does not open, holds every player's view (a multiview recording: it needs no
// lining up), or holds no frame. A recording cut short gives what it holds.
bool demo_timelines(std::vector<uint8_t> recording, std::vector<ViewMarks>& out,
                    std::string& error);

}  // namespace shooters_edge::client
