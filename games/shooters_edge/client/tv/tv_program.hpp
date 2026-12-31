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
// A LONG PLAYLIST (a demo source's folder of thousands) comes as its title, count and the key of
// its entries; they are fetched from the node when it is picked, then it plays as any other.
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

#include "shooters_edge/client/demos/demo_playback.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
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
  // The fields lie widest first (the struct is copied for a picture); they read in groups:
  // WHAT THE NODE SAID. `list` is its playlist, its epoch on the viewer's clock (`program_step`'s
  // `now_s`, as ms); `have`: an answer came (`list` may be empty: no playlist on the air);
  // `answers`: of the watch's, taken. `shelf` is its playlists to browse, `have_shelf` and
  // `shelf_answers` the same for them; `in` the one walked (-1: the broadcast's).
  // WHAT PLAYS. `entry` plays (-1: none yet); `want` is asked for (-1: none) from `want_at_s`,
  // or at the broadcast's moment when `want_live`; `fetching` is the entry the node is sending
  // (one at a time), an entry of the playlist `fetching_in` (as `in`). `at_end`: the picked
  // playlist's last recording ended, and the page was shown.
  // THE ORDER next and previous walk: `order`, a shuffle of `seed` when `shuffle`.
  // A SHARED MOMENT to open in place of the broadcast, until the answers come: `share_hash` from
  // `share_at_s`, in the playlist `share_list`; `share_browse`: the link asked for the Playlists
  // page. `started`: what to open first was decided.
  // A LONG PLAYLIST'S ENTRIES (`NamedPlaylist::entries_key`) are fetched before it plays:
  // `listing` is the shelf's playlist asked for (-1: none), to open at `listing_entry` from
  // `listing_at_s`, or at the recording `listing_hash` when that is set; `listing_asked`: the get
  // went out (it is `fetching` -3 while it comes).
  // THE OVERLAY. `open`: the playlist is up, `cursor` its marked row; `browse`: the Playlists
  // page is up, `browse_cursor` its marked row; the pointer as last seen, px; `settle`: a live
  // start's seek is to be trued up once it is done; the strip shows until `shown_until`.
  int64_t answers = 0;
  double want_at_s = 0;
  int64_t shelf_answers = 0;
  double share_at_s = 0;
  double shown_until = 0;
  double listing_at_s = 0;
  std::vector<ge::tv::NamedPlaylist> shelf;
  std::vector<int> order;
  ge::tv::Playlist list;
  std::string share_hash, share_list, listing_hash;
  int entry = -1;
  int want = -1;
  int fetching = -1;
  int fetching_in = -1;
  int in = -1;
  int listing = -1;
  int listing_entry = 0;
  uint32_t seed = 1;
  int cursor = 0;
  int browse_cursor = 0;
  float pointer_x = -1, pointer_y = -1;
  bool have = false;
  bool want_live = false;
  bool have_shelf = false;
  bool at_end = false;
  bool shuffle = false;
  bool share_browse = false;
  bool started = false;
  bool open = false;
  bool browse = false;
  bool was_button = false;
  bool settle = false;
  bool listing_asked = false;
  bool replay_live = false;  // the action replay on began at the broadcast's moment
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
// A long playlist's entries are fetched first, and `hash` (when set) names the entry instead.
void program_open_list(TvProgram& p, int shelf_index, int entry, double at_s,
                       std::string_view hash = {});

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
// After the paced player's step: at the broadcast's moment an action replay is a live match's
// (demo_replays.hpp): it waits for quiet however long, and the viewer is back at the broadcast's
// moment after it.
void program_replays(TvProgram& p, const Timedemo& t, DemoPlayback& playback, double now_s);
// Whether the whole strip shows at `now_s` (the mouse pointer with it): a while after the pointer
// moved or a key, and while the playlist or the Playlists page is up. Else the badge alone.
bool program_strip_shown(const TvProgram& p, double now_s);
// The strip (live or not, what plays, the buttons) and the playlist when it is up.
void program_draw(ge::ui::DrawList& overlay, const TvProgram& p, const Timedemo& t, int w, int h,
                  double now_s);
// The moment on the screen as a page address's words ("": nothing plays).
std::string program_share(const TvProgram& p, const Timedemo& t);

}  // namespace shooters_edge::client
