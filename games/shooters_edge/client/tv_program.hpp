// A VIEWER'S END OF A PLAYLIST ON THE AIR (docs/tv.md § A playlist on the air): the TV node's list
// of recordings and where its broadcast stands (engine/tv/playlist.hpp), turned into the demo the
// player plays. The recording on the air is fetched from the node by its hash and played from the
// moment the broadcast has reached, on the viewer's own clock, so every viewer sees the same
// thing; the next one follows when it ends. The web viewer's and the window's alike: the caller
// moves the messages (`send`, and the node's answers into `Watch`).
//
// THE VIEWER MAY LEAVE THE BROADCAST and nothing it does reaches anyone else: the next or the
// previous recording, a shuffled order, the playlist opened and any entry picked, and the demo
// player's own pause, skip and seek. It is LIVE while it plays the entry on the air within
// `kLiveSlackS` of the broadcast's moment, and `program_go_live` brings it back.
//
//   Keys (USB scancodes): A the Playlists page (the same keys), Tab the playlist (Up, Down, Enter;
//   Tab or Escape closes), `.` the next recording, `,` the previous, S shuffle, B back to live. The
//   strip's buttons do the same by the pointer, and a click on a playlist row plays it.
//
// PLAYLISTS TO BROWSE: the node's other playlists (its shelf: a whole match, a final), each with
// a title and a description. The Playlists page (A, or the strip's button) lists them; picking
// one plays its recordings in order from the first, and at its end the page comes back. The
// broadcast is the page's first row when the node has one. A node with playlists and nothing on
// the air opens on the page.
//
// A SHARED MOMENT (`program_share`): `demo=<hash>&t=<seconds>` of what is on the screen, for the
// page's address, with `list=<id>&` before it inside a playlist; `program_open_share` starts the
// viewer there instead of live, and `playlists` alone opens the Playlists page.
//
//   program_ask(send) after the hello; every frame: program_step(...), program_input(...), the
//   paced player's step (ended: program_ended), program_draw(...)
//
// ge:summary The viewer's end of a TV playlist: the entry on the air fetched and played from the
// ge:summary broadcast's moment; next, previous, shuffle, the playlist, back to live, a shared link
// ge:keywords tv playlist program viewer live back-to-live next previous shuffle playlist-panel
// ge:keywords share link moment program_step program_input program_draw program_share demo-mode
// ge:skill net replay ui
// ge:test tests/shooters_edge_tv_program_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demo_playback.hpp"
#include "shooters_edge/client/timedemo.hpp"
#include "tv/node.hpp"
#include "tv/playlist.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

inline constexpr double kLiveSlackS = 3;       // this near the broadcast's moment is live, s
inline constexpr double kLiveEndSlackS = 1.5;  // an end this near the broadcast's is live, s
inline constexpr double kStripShowS = 4;  // the strip stays this long after the pointer or a key
inline constexpr int kProgramRows = 12;   // playlist rows on the screen at once

enum class ProgramNews : uint8_t {
  none,
  loading,  // a recording was asked of the node: `line` says which
  opened,   // it came and is the demo's (`t`), at its start; a seek to its moment is asked
  failed,   // `line` says why in a player's words, `error` the detail
};

struct TvProgram {
  // What the node said.
  ge::tv::Playlist list;  // its epoch on the viewer's clock (`program_step`'s `now_s`, as ms)
  bool have = false;      // an answer came (`list` may be empty: the node has no playlist)
  int64_t answers = 0;    // of the watch's, taken
  // What plays.
  int entry = -1;          // the entry playing (-1: none yet)
  int want = -1;           // the entry asked for (-1: none)
  double want_at_s = 0;    // where it starts, s
  bool want_live = false;  // it starts at the broadcast's moment when it comes
  int fetching = -1;       // the entry the node is sending (one at a time)
  int fetching_in = -1;    // the playlist it is an entry of (as `in`)
  // The node's playlists to browse, and which one is walked (-1: the broadcast's).
  std::vector<ge::tv::NamedPlaylist> shelf;
  bool have_shelf = false;
  int64_t shelf_answers = 0;
  int in = -1;
  bool at_end = false;  // the picked playlist's last recording ended, and the page was shown
  // The order next and previous walk.
  bool shuffle = false;
  std::vector<int> order;
  uint32_t seed = 1;
  // A shared moment to open in place of the broadcast, until the playlist comes.
  std::string share_hash, share_list;
  double share_at_s = 0;
  bool share_browse = false;  // the link asked for the Playlists page
  bool started = false;       // what to open first was decided
  // The overlay.
  bool open = false;    // the playlist is up
  int cursor = 0;       // its marked row
  bool browse = false;  // the Playlists page is up
  int browse_cursor = 0;
  bool was_button = false;
  float pointer_x = -1, pointer_y = -1;  // px, as last seen
  bool settle = false;                   // a live start's seek is to be trued up once it is done
  double shown_until = 0;
};

using ProgramSend = std::function<void(std::span<const uint8_t>)>;

// True when the node has a playlist on the air or playlists to browse: the viewer plays
// recordings, not a live stream. The recordings in the list being walked.
bool program_listed(const TvProgram& p);
int program_count(const TvProgram& p);
// The playlist and the playlists to browse asked of the node (after the hello).
void program_ask(const ProgramSend& send);
// A shared moment (`[list=<id>&]demo=<hash>&t=<s>`, or `playlists`, with or without a `#`) to
// start at. False when it names none.
bool program_open_share(TvProgram& p, std::string_view text);
// Where the broadcast stands now.
ge::tv::PlaylistAt program_on_air(const TvProgram& p, double now_s);
// True while the viewer plays what is on the air at its moment.
bool program_live(const TvProgram& p, const Timedemo& t, double now_s);
// Asks: an entry from `at_s`, the broadcast, an entry `step` places along the order, shuffle
// turned on or off.
void program_play(TvProgram& p, int entry, double at_s);
void program_go_live(TvProgram& p);
void program_skip(TvProgram& p, int step);
void program_shuffle(TvProgram& p, bool on);
// A playlist of the shelf opened at its `entry` (the broadcast left); the Playlists page's row.
void program_open_list(TvProgram& p, int shelf_index, int entry, double at_s);

// One frame of it: the node's answers taken (the playlist, a fetched recording), what was asked
// carried out. On `opened` the caller starts over as for any new demo (its map, its world).
ProgramNews program_step(TvProgram& p, ge::tv::Watch& watch, Timedemo& t, DemoPlayback& playback,
                         double now_s, const ProgramSend& send, std::string& line,
                         std::string& error);
// The recording ended: the broadcast's next when it ended within `kLiveEndSlackS` of the
// broadcast's own end of it (the viewer was live), else the next along the order.
void program_ended(TvProgram& p, double now_s);
// The keys and the pointer on a `w` x `h` px target. True while the playlist or the Playlists
// page is up: the keys are its own, and the demo player gets none this frame.
bool program_input(TvProgram& p, const Timedemo& t, const PlaybackInput& in, int w, int h,
                   double now_s);
// The strip (live or not, what plays, the buttons) and the playlist when it is up.
void program_draw(ge::ui::DrawList& overlay, const TvProgram& p, const Timedemo& t, int w, int h,
                  double now_s);
// The moment on the screen as a page address's words ("": nothing plays).
std::string program_share(const TvProgram& p, const Timedemo& t);

}  // namespace shooters_edge::client
