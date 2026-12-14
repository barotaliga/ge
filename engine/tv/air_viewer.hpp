// TUNING IN TO A TV NODE (docs/tv.md § Tuning in to playlists). A spectator's client holds
// two things the node publishes, the schedule it is airing and the named playlists it offers, and
// chooses which recording to run: the scheduled one, downloaded by content hash and started at the
// offset the schedule implies, or another the spectator steps to (forward, back, in random order,
// inside a chosen playlist), returning to the schedule on request.
//
//   - Node replies arrive through `Watch` (node.hpp). Each `air_step` absorbs them, settles the
//     first thing to show (a link someone sent, the schedule, or the menu of playlists), pulls in a
//     big playlist's items, downloads the recording asked for and gives it to the game.
//   - The request calls (`air_play`, `air_live`, `air_skip`, `air_shuffle`, `air_open_list`) only
//     record an intent; the following step acts on it, with a single download in flight.
//   - When a recording finishes (`air_ended`) the client advances: around the schedule, staying in
//     sync if it was in sync, or to the next item of the chosen playlist until none remain.
//   - `air_moment` turns the current view into a link text another spectator can open.
//
// The game supplies its recording player (`AirPlayer`) and the sentences shown to people
// (`AirWords`). Input and drawing sit in air_viewer_screen.hpp.
//
// ge:summary A spectator tuning in to a TV node: schedule and playlists absorbed, the aired
// ge:summary recording downloaded by hash and synced, stepping, random order, back in sync
// ge:keywords tv playlist viewer watcher broadcast on-air live shelf fetch hash shuffle next prev
// ge:keywords shared-moment long-playlist true-up step
// ge:skill net replay
// ge:test tests/tv_air_viewer_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "tv/node.hpp"
#include "tv/playlist.hpp"

namespace ge::tv {

// What the client needs from the game's recording player.
struct AirPlayer {
  // Starts `bytes` under the name `title` with the game's usual pacing, smoothing and audio;
  // returns false and fills `why` if this build cannot run it.
  std::function<bool(std::vector<uint8_t> bytes, std::string_view title, std::string& why)> open;
  std::function<bool()> active;        // true while something runs
  std::function<double()> timeline_s;  // playhead in seconds
  std::function<bool()> seek_pending;
  std::function<void(double t_s)> seek;
  std::function<void(bool paused)> pause;
  std::function<void(double x)> speed;
};

// Sentences shown to people, each given the recording's title.
struct AirWords {
  std::function<std::string(std::string_view)> loading = [](std::string_view t) {
    return "Loading " + std::string(t) + "...";
  };
  std::function<std::string(std::string_view)> gone = [](std::string_view t) {
    return "The TV no longer has " + std::string(t) + ".";
  };
  std::function<std::string(std::string_view)> unreadable = [](std::string_view t) {
    return std::string(t) + " cannot be read here.";
  };
  std::function<std::string(std::string_view)> unplayable = [](std::string_view t) {
    return std::string(t) + " cannot be played here.";
  };
};

struct AirFromNode {
  Playlist air;  // the schedule; its start time is in client milliseconds
  bool air_came{false};
  int64_t air_taken{0};
  std::vector<NamedPlaylist> shelf;
  bool shelf_came{false};
  int64_t shelf_taken{0};
};

struct AirPlay {
  int list{-1};  // chosen playlist index; -1 means the schedule
  int playing{-1};
  int wanted{-1};
  double wanted_from_s{0};
  bool wanted_live{false};
  int fetching{-1};  // item whose download is in flight
  int fetching_list{-1};
  std::optional<int> fetching_entries;  // big playlist whose items are still arriving
  bool reached_end{false};              // chosen playlist has nothing left
  std::vector<int> order;
  uint32_t seed{1};
  bool shuffled{false};
};

struct AirOpening {
  std::string hash;
  double t_s{0};
  std::string list_id;
  bool page_asked{false};
  bool decided{false};
};

struct AirListing {
  int list{-1};  // big playlist whose items are requested; -1 when idle
  int entry{0};
  double t_s{0};
  std::string hash;
  bool asked{false};
};

struct AirOverlay {
  bool panel{false};
  int panel_row{0};
  bool page{false};
  int page_row{0};
  float pointer_x{-1}, pointer_y{-1};
  bool was_down{false};
  bool true_up{false};
  double strip_until_s{0};
};

struct AirViewer {
  AirFromNode node;
  AirPlay play;
  AirOpening opening;
  AirListing listing;
  AirOverlay overlay;
};

// Items that stepping moves through: a chosen playlist when there is one, otherwise the schedule.
const std::vector<PlaylistEntry>& air_entries(const AirViewer& v);
int air_count(const AirViewer& v);
bool air_on(const AirViewer& v);        // the schedule is not empty
bool air_showing(const AirViewer& v);   // finished recordings rather than a stream
int air_page_rows(const AirViewer& v);  // menu length: playlists, plus a schedule row on top

// Parses link text (`list=`, `demo=`, `t=`, or "playlists"); false when it selects nothing.
bool air_read_moment(AirViewer& v, std::string_view text);
// Requests sent once connected: schedule first, playlist menu second.
std::vector<std::vector<uint8_t>> air_first_asks();

// Which item the schedule is on, and how far in, at client time `now_s`.
PlaylistAt air_broadcast(const AirViewer& v, double now_s);
bool air_live(const AirViewer& v, double now_s, double timeline_s);

void air_play(AirViewer& v, int entry, double at_s);
void air_live_again(AirViewer& v);
void air_skip(AirViewer& v, int by);
void air_shuffle(AirViewer& v, bool on);
void air_open_list(AirViewer& v, int list, int entry, double at_s, std::string_view hash = {});

enum class AirOutcome : uint8_t { idle, loading, opened, failed };

struct AirResult {
  AirOutcome outcome{AirOutcome::idle};
  std::string line;    // shown on screen
  std::string detail;  // written to the log
};

// Per frame: absorb replies, settle the start, page a big playlist, resync, then download and run.
AirResult air_step(AirViewer& v, Watch& w, const AirPlayer& player, const AirWords& words,
                   double now_s, const std::function<void(std::vector<uint8_t>)>& send);
// Called by the game when its recording finishes.
void air_ended(AirViewer& v, double now_s);
// Link text for what is on screen; empty when no item is running.
std::string air_moment(const AirViewer& v, const AirPlayer& player);

}  // namespace ge::tv
