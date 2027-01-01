// ACTION REPLAYS OVER WHAT IS WATCHED (docs/replays.md § Action replays): the shooter's moments
// shown again in slow motion, by themselves or by a key, while a recording or a live broadcast is
// watched; and a live match paused, rewound and brought back to live. The engine's live view
// (replay/live_view.hpp) decides; this file is the hands: it finds the moments, seeks, sets the
// pace and puts the camera on whose moment it is.
//
// A RECORDING (`replay_recorded`, before `playback_step`'s own step): the scan the bar's markers
// come from holds every player's moments. In a recording of every player any of them is shown, the
// camera moved to his; in one player's own recording only what he did himself. The match waits.
//
// A LIVE BROADCAST (`watch_live_step`): a second reader (live_scan.hpp) finds the moments in the
// newest bytes; the picture runs about two seconds behind it. A viewer who joins in the middle is
// sent the level from its start and goes to what is on now at once; a picture that fell
// `kLostLiveS` behind (a page in the background) does the same. Until the watcher picks a player
// the view of a match of every player follows the hottest one, as autotrack does.
//
// ANOTHER PLAYER'S EYE, LIVE. A broadcast that a game writes out as one player's recording
// (`ClientModule::live_eye`) has nobody else's view in it. The replay's own recording is made from
// the blocks received, through the eye of whose moment it is, from the keyframe before it. It
// takes the watched demo's place while the replay is on (`DemoReplays::aside` keeps the
// watcher's), its timeline laid on the match's by the game's clock. `watched_demo` is the
// watcher's own either way: the broadcast's new blocks go there.
//
// WHOSE EYES. The player whose moment it is, unless he was dead by its last kill (his grenade went
// off after him): then whoever that kill met, since the dead man's view is the floor
// (`replay_eye`).
//
// NOT TWICE. A run of kills watched live through the killer's eyes is no replay
// (`drop_watched_streaks`); seen through another's, or missed, it is.
//
// THE CAMERA is the watcher's again after a replay. Autotrack and the top fragger stand aside while
// one is on; a player picked during one is who is watched after it.
//
// Off until a window or a page says a person watches (`DemoReplays::watched`): a film, a
// benchmark and a test play as they always did.
//
// ge:summary Action replays over a watched demo or broadcast: the moments, the seek, the camera
// ge:keywords action-replay replay demo_replays live rewind back-to-live tv watch slow-motion
// ge:keywords follow camera aside other-eye watch_live_step replay_recorded skip
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_replays_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "replay/highlights.hpp"
#include "replay/live_view.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/tv/live_scan.hpp"
#include "tv/node.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

struct DemoPlayback;
struct PlaybackInput;
struct TvLive;

// A match of many players has a big moment every fifteen seconds: a replay is for the one just
// seen, and not the next right after it.
inline constexpr double kReplayRestS = 30;   // the least watching between two, s
inline constexpr double kReplayStaleS = 20;  // a moment older than this is only asked for, s
// A live picture further behind the newest moment than this goes to live, s.
inline constexpr double kLostLiveS = 6;

// The level a live match's picture was made for, and whose eyes it was last seen through.
struct LevelSeen {
  std::string map;
  std::vector<std::string> models;
  int player = -1;
};

// What a step of a live match that came to `s` asks of the picture. A broadcast that writes one
// eye starts that eye's recording over when another player is picked: a level start to the reader,
// and the same place to the viewer, who keeps the world he has instead of waiting for it again.
TimedemoStep keep_level(LevelSeen& seen, const DemoState& s, TimedemoStep step);

struct DemoReplays {
  DemoReplays() { view.settings.rest_s = kReplayRestS, view.settings.stale_s = kReplayStaleS; }
  ge::replay::LiveView view;
  bool watched = false;  // a person watches: moments replay
  bool hold = false;     // none starts by itself now (a menu, the scoreboard, the live map)
  bool on_air = false;   // the recording is on the air, watched at its moment (tv_program.hpp)
  bool live = false;     // the last step was a live broadcast's: the bar has its live button
  double played = -1;    // the recording this frame played, s, while the view sets the pace
  // A recording's:
  std::vector<ge::replay::Highlight> moments;
  bool found = false;
  // A broadcast's: which (`TvLive::opened`), its scan, and where each block of its stream begins
  // with how far the match had come before it.
  struct BlockAt {
    size_t at = 0;
    bool keyframe = false;
    double edge_s = 0;
  };
  int64_t live_of = 0;
  std::unique_ptr<LiveScan> scan;
  std::vector<BlockAt> blocks;
  size_t header_end = 0, blocks_end = 0;
  // The camera: the watcher's own player while a replay has it on another.
  // Whose eyes the match was watched through and from when to when, the newest last (no replay's):
  // a run of kills watched as it happened is not shown again.
  struct Eyes {
    int slot = -1;
    double from_s = 0, to_s = 0;
  };
  std::vector<Eyes> eyes;
  bool away = false;
  int own_track = -1, on_track = -1;
  LevelSeen level;                  // of the live match
  std::unique_ptr<Timedemo> aside;  // the watcher's own demo while a replay plays another eye
};

// The match watched through `slot`'s eyes at `playhead_s`, a frame of play or a jump after the
// last; not called while a replay is on.
void note_eyes(DemoReplays& r, int slot, double playhead_s);

// The runs of kills in `list` that were watched, most of each run's kills through the killer's own
// eyes, replay no more by themselves (`replay_worth` 0; the replay key still shows them). A moment
// of another kind (an air gib) is worth seeing again from its start.
void drop_watched_streaks(const DemoReplays& r, std::vector<ge::replay::Highlight>& list);

// Everything forgotten for another recording or broadcast, a demo kept aside too; the settings
// stay.
void replays_reset(DemoReplays& r);

// The demo a broadcast's new blocks grow: `t`, or the one kept aside.
Timedemo& watched_demo(DemoPlayback& p, Timedemo& t);

// Whether an action replay is on.
inline bool replay_on(const DemoReplays& r) { return r.view.mode == ge::replay::LiveMode::replay; }

// The key that skips a replay taken out of this frame's `pressed` while one is on, before anything
// else the key does (a playlist shuffles on it).
void take_skip_key(DemoPlayback& p, std::span<bool> pressed);

// When the player in `slot` last fought by `until_s`: hurt, killing or dying; -1 when never.
double last_fight_s(const DemoScan& scan, int slot, double until_s);

// The player whose eyes show moment `h`.
int replay_eye(const DemoScan& scan, const ge::replay::Highlight& h);

// One frame of a recording before its own step: the replay's step, or nothing when the recording
// plays as ever. `length_s` is the recording's.
std::optional<TimedemoStep> replay_recorded(DemoPlayback& p, Timedemo& t, double wall_dt_s,
                                            double now_s, double length_s, std::string& error);

// One frame of a live broadcast: the keys, pointer and bar of a recording with the live button,
// the replays, then the picture moved on. The newest bytes are `watched_demo`'s already
// (tv_live.hpp).
TimedemoStep watch_live_step(DemoPlayback& p, Timedemo& t, const TvLive& live,
                             const ge::tv::Watch& watch, const PlaybackInput& in, int w, int h,
                             double wall_dt_s, double now_s, std::vector<std::string>& say,
                             std::string& error);

// The tag over the picture while a replay is on: whose moment it is and what.
void draw_replay_words(ge::ui::DrawList& overlay, const DemoReplays& r,
                       const std::array<std::string, 32>& names, float x, float y, float scale);

}  // namespace shooters_edge::client
