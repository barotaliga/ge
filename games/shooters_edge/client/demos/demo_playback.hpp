// A DEMO WATCHED IN THE WINDOW LIKE A VIDEO: the controls round `playdemo` (timedemo.hpp's paced
// playback) and the play bar over it (engine/ui/play_bar.hpp) with a marker for each of the
// tracked player's highlights (demo_highlights.hpp), found by scanning the whole demo once when it
// starts (demo_scan.hpp).
//
// THE CONTROLS, on the keys, the pointer and the console:
//
// - Space, K: `demo_pause`. Right, L: `demo_skip 15` (`demo_skip_forward`). Left, J: `demo_skip -5`
//   (`demo_skip_back`). Up, Down: `demo_speed <x>` along `kDemoSpeeds` (0.25 .. 8), 0..20 by hand.
// - Page Down, N and Page Up, P: `demo_next`, `demo_prev`, the next or last highlight's window.
// - Home, End: the start, a second before the end; `demo_seek <time>` any time ("1:23").
// - The bar: a press on the track drags the playhead, the release seeks; the button plays or
// pauses.
// - V: `demo_video`, the moment watched saved as a video with its sound (the replay on, the
//   highlight it is in, or the seconds round it); `all`, `<from> <to>`, `stop` (video_save.hpp).
// - U: `demo_video upright`, the same moment as an upright video for a phone (demo_upright.hpp).
// - `demo_highlights`: the highlights listed, everyone's, the tracked player's marked.
// - `demo_lerp 0|1|2`: each frame as read, straight between frames, or with the speed carried
//   across them (2, the default; demo_lerp.hpp).
// - `demo_bar 0|1|2`: hidden, shown a while after the pointer moves or a key (1), always.
// - `demo_clock 0|1|2`: none, the time since the demo began, the recording's own clock.
// - `demo_keys 0|1`: the watched player's held keys and the pointer's path, from a recording that
//   keeps its players' input (replay/keys_trail.hpp).
// - `demo_wait 0|1`: at the end the demo ends, or holds paused on its last frame.
// - `demo_startup <demo>`: played once at start-up in place of the title's recordings.
// - `cam_thirdperson 0|1`, `cam_dist <units>`: the player seen from behind; +forward and +back
//   (`cam_zoomaccel`, `cam_zoomspeed`) in or out; `cam_lockpos 0|1` the camera stays where it is.
// - `demo_jump <time>`, `demo_jump_end`: to a time (or on or back), two seconds before the end;
//   `demo_jump_skip_messages 0|1`: the messages a jump passes over left unshown (1) or printed.
// - `cam_autotrack 0|1`, `autotrack`: a multiview demo's view follows the hottest player;
//   `cam_hightrack 0|1` the one with the most frags.
//
// ACTION REPLAYS (demo_replays.hpp; `demo_replays`, `demo_replay`, `demo_replay_skip`): S skips the
// one on, R shows the last moment again; on a live broadcast B, or `demo_live`, goes back to live.
//
// AUTOTRACK (`cam_autotrack 1`; `autotrack` turns it on or off): the view cuts to the hottest
// player by armour, weapons, powerups, frags and his kill streak (demo_autotrack.hpp), the plan
// worked out over the whole demo the first time it is asked for. `cam_hightrack 1` follows the top
// fragger instead, moving only to someone with strictly more frags. Picking a player with
// `demo_track` turns both off; neither works on a demo of one player's view.
//
// SEVERAL PLAYERS' DEMOS OF ONE MATCH (together_play.hpp; `playdemo <demo> <demo> ...`, or a merged
// series) play as one: jump goes to the next player who has a demo of the moment, `demo_view
// <name>` to that one, and everything above runs on the match's clock.
//
// While a demo plays the pointer is free, so the bar can be pointed at. A seek stops where the
// timeline reaches its time (`demo_seek`); the step after it loads the level it crossed into.
//
// ge:summary A demo watched like a video: seek bar with highlight markers, pause, speed, skips,
// ge:summary next and previous highlight, the console's demo commands
// ge:keywords demo playback playdemo play-bar seek scrub pause resume speed demo_speed skip
// ge:keywords demo_skip demo_skip_forward demo_skip_back demo_next demo_prev demo_seek demo_pause
// ge:keywords demo_highlights demo_bar demo_track highlights markers video-player scr_demobar
// ge:keywords demo-bar-percent add_demo_commands timedemo demo_lerp demo_clock demo-clock
// ge:keywords demo_wait demo_startup startup-demo cam_thirdperson cam_dist demo_jump_end
// ge:keywords cam_autotrack autotrack cam_hightrack top-fragger demo_jump_skip_messages
// ge:keywords cam_lockpos cam_zoomaccel cam_zoomspeed third-person-zoom demo_info demo_status
// ge:keywords demo_keys keys-overlay demo_video save-video demo_view
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "console/console.hpp"
#include "hud/hud.hpp"
#include "replay/highlights.hpp"
#include "replay/viewer_face.hpp"
#include "shooter/controls.hpp"
#include "shooter/demo_transport.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/demos/demo_autotrack.hpp"
#include "shooters_edge/client/demos/demo_record.hpp"
#include "shooters_edge/client/demos/demo_replays.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/record_cvars.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/demos/together_play.hpp"
#include "shooters_edge/client/demos/video_cfg.hpp"
#include "shooters_edge/client/tv/xray.hpp"
#include "ui/play_bar.hpp"

namespace shooters_edge::client {

using ge::shooter::kDemoSpeeds;  // the speeds Up and Down step along
using ge::shooter::parse_clock;
inline constexpr double kBarShowS = 3;  // the bar stays this long after the pointer or a key, s

// A video asked for over the demo watched (video_save.hpp): the moment it is at, all of it, or a
// piece of its timeline.
struct VideoWish {
  enum class Of : uint8_t { none, moment, all, piece } of = Of::none;
  double from_s = 0, to_s = 0;
  bool upright = false;  // 9:16, for a phone
};

// The shooter's transport (shooter/demo_transport.hpp: speed, pause, track, skips, the asks) with
// this game's demo beside it.
struct DemoPlayback : ge::shooter::DemoTransport {
  RecordSettings record;  // demo_pack, demo_pack_level (record_cvars.hpp)
  VideoSettings video;    // demovideo_ (video_cfg.hpp), read by -demovideo alone
  double video_fov = 0;   // demo_video_fov, degrees (0: the picture's own, demo_upright.hpp)
  VideoWish video_wish;   // V and `demo_video`, taken by the window (main_videos.cpp)
  XraySettings xray;      // demo_xray: players through walls while watching (xray.hpp)
  double rate = 1;        // times `speed`: the live map's fly (0 while it dives, then catching up)
  // The demo's own clock for its effects, the fire and the held weapon, s (playback_fx_step).
  double fx_t = 0;
  // The world is being made again because the look changed (`r_reload`, a quality that needs
  // other files): the recording stands until it is there (`playback_held`).
  bool remaking = false;
  bool held = false;  // this frame the recording stands behind a load (`playback_held`)
  // The demo playing:
  DemoScan scan;
  int scans = 0;                      // recordings scanned so far: another is on when it changes
  ge::replay::Highlights highlights;  // the tracked player's
  std::vector<ge::ui::PlayBarMarker> markers;
  int marked_for = -2;  // the slot `highlights` was finished for
  // The pointer and the bar:
  ge::ui::PlayBarPointer pointer;
  float pointer_x = -1, pointer_y = -1;  // px
  double shown_until = 0;                // the app's clock, s
  float bar_bottom_px = 0;               // the bar sits this far up, over the HUD (`hud_inset`)
  bool list_ask = false;
  // The engine's demo_clock and demo_keys (replay/viewer_words.hpp) in `overlays.settings`: the
  // clock at the left edge two lines above the HUD's top, a cell a line's height.
  ge::replay::ViewerFace overlays;
  int hold_end = 0;      // `demo_wait`: at the end, paused on the last frame rather than ended
  std::string startup;   // `demo_startup`: played once at start-up when nothing else is asked
  int third_person = 0;  // `cam_thirdperson`: the watched player seen from behind
  float behind = 100;    // `cam_dist`: how far behind, units
  float side = 0;        // `cam_side`: how far to the player's left, units (negative: right)
  float up = 0;          // `cam_up`: how far above his eye, units
  int lock_pos = 0;      // `cam_lockpos`: the third-person camera stays put, turned to the player
  float zoom_accel = 2000, zoom_top = 300;  // `cam_zoomaccel`, `cam_zoomspeed`: units/s², units/s
  float zoom_speed = 0;                     // the zoom's speed now, units/s
  ge::console::Cvar* dist_cvar = nullptr;   // `cam_dist`, written when a zoom ends
  ge::console::Cvars* cvars = nullptr;
  // The table of every player (demo_info.hpp): `demo_info`, `demo_info_setup`, its header; at the
  // top left, in the clock's cells.
  int info = 0, info_header = 0;
  std::string info_setup;
  int status = 0;  // `demo_status`: the watched player's record (demo_record.hpp), at the top left
  // Gathered as the demo plays, by the game whose recording it is (null: none keeps one yet).
  std::shared_ptr<DemoRecord> watched;
  static constexpr int bench_dumps = 1;           // each timedemo's result kept in timedemo.log
  const PlaceNames* places = nullptr;             // the table's `%l` (null: someplace)
  const ge::console::Console* console = nullptr;  // the table's words
  // The keys over the demo (`demo_keys`, hud/keys_overlay.hpp): the watched player's held keys and
  // the pointer's path, read off the recording the first time they are asked for (`keys_state` 0
  // not tried, 1 read, -1 none: the reason said once).
  int keys_state = 0;
  std::shared_ptr<const ge::replay::InputTrack> keys_read;
  int autotrack = 0;   // `cam_autotrack`: the view follows the hottest player
  int hightrack = 0;   // `cam_hightrack`: the view follows the top fragger
  AutotrackPlan plan;  // autotrack's, worked out the first time it is on
  // The recording's matches (`demo_match`), read the first time they are asked for.
  std::optional<std::vector<ge::shooter::DemoMatch>> matches;
  int plan_state = 0;     // 0 not tried, 1 made, -1 refused (the reason said once)
  TogetherPlay together;  // the other players' demos of this match
  DemoReplays replays;    // the action replays, and a broadcast's way back (demo_replays.hpp)
  // The jumps made so far: a seek, a replay begun or left, another eye's recording taken. What is
  // drawn off the frames before lets go of them when it changes (demo_video.hpp's demo_fx_jump).
  uint32_t jumps = 0;
  // The player's f_demomatchstart, run on `hooks` when the recording's match starts (its
  // `DemoState::match_starts` grows).
  ge::console::Console* hooks = nullptr;
  int64_t match_starts = 0;
};

// The slot `cam_hightrack` rides in `s`: the playing player (no spectator) with the most frags,
// kept while no one has strictly more than the one ridden (`riding`); -1 with no one playing.
int high_track_slot(const DemoState& s, int riding);

// A demo clock's words: whole seconds as hh:mm:ss, the hours past 99 starting again at 0.
std::string demo_clock_text(double s);

// The third person's distance now (`cam_thirdperson` on: `cam_dist`, else 0), `watching` true for a
// demo, TV or a server joined as a spectator (playing, the view is always your own).
float third_person_units(const DemoPlayback& p, bool watching);
struct DemoEyes;
// The rig's third person from the settings: its distance (third_person_units), `cam_side` and
// `cam_lockpos`.
void third_person_eyes(const DemoPlayback& p, bool watching, DemoEyes& e);

// One frame of the third person's zoom: `dir` 1 in (+forward), -1 out (+back), 0 none; the speed
// grows at `cam_zoomaccel` to `cam_zoomspeed`, `cam_dist` never below 0, its cvar written when the
// zoom ends. Nothing while `cam_thirdperson` is off.
void zoom_third_person(DemoPlayback& p, int dir, double dt_s);
// The zoom's way off the move keys: +forward in (1), +back out (-1), both or neither 0.
inline int zoom_of(const ge::shooter::Moves& m) { return (m.forward ? 1 : 0) - (m.back ? 1 : 0); }

// A frame's keys and pointer, as the window has them: the keys by scancode, the pointer in px.
struct PlaybackInput {
  std::span<const bool> pressed;  // went down this frame, by scancode (empty: none)
  float x = -1, y = -1;           // px
  bool button = false;            // the left button held
  int zoom = 0;                   // +forward held (1) or +back (-1): cam_dist in or out
  bool jump = false;              // +jump went down: the next player of a joined match
  bool tapped(int scancode) const {
    return scancode >= 0 && static_cast<size_t>(scancode) < pressed.size() &&
           pressed[static_cast<size_t>(scancode)];
  }
};

// The console's demo commands and cvars (the table above), bound to `p`; `demo_track` also sets
// `bench`'s tracked player; the recording's `demo_pack` cvars bind to `p.record`.
void add_playback_commands(ge::console::Console& console, DemoPlayback& p, Timedemo& bench);
// `pause` typed over a demo played (`line` the console's unknown line): it stops where it is or
// plays on (a timed one runs on). True when it took the line.
bool playback_pause_word(DemoPlayback& p, const Timedemo& bench, const std::string& line);
// This frame's step of `p.fx_t`, advanced by it: on the demo's clock (`demo`: a demo played, not a
// game joined or a timed run) the wall's `dt` at the demo's speed, 0 while it is held (paused, or
// behind the menu), so its effects, fire and held weapon freeze with it; else the wall's `dt`.
double playback_fx_step(DemoPlayback& p, bool demo, double dt);
// `timedemo <demo>` (into `ask`) and `playdemo <demo>` (into `ask`, with `paced` set unless
// `timedemo 1` was given: then every demo played is timed until `timedemo 0`); the window starts
// what they ask for at its next frame. Both must outlive `console`.
// `others`: the further demos `playdemo` named, more players' of the same match.
void add_demo_commands(ge::console::Console& console, std::string& ask, bool& paced,
                       std::vector<std::string>* others = nullptr);

// The demo `t` just started: scanned for its highlights. False with the reason (the demo still
// plays, with no markers).
bool playback_begin(DemoPlayback& p, const Timedemo& t, std::string& error);

// The wall time a frame of playback moves by: none while the recording stands behind a load, so
// it never plays unseen; else `dt`. It stands while `loading` (the level's world is being made)
// with nothing of it to draw yet (`unseen`) or with the whole world made again (`p.remaking`,
// which ends with the load); a model that arrives while the old world still draws holds nothing.
// Kept in `p.held`, so the recording's effects stand with it (`playback_fx_step`).
inline double held_dt(DemoPlayback& p, bool loading, bool unseen, double dt) {
  p.remaking = p.remaking && loading;
  p.held = loading && (unseen || p.remaking);
  return p.held ? 0 : dt;
}
// True, once, when the world was asked to be made again (`asked`, taken): `p.remaking` from then.
inline bool remake_asked(DemoPlayback& p, bool& asked) {
  const bool was = asked;
  asked = false;
  return was ? (p.remaking = true) : false;
}

// One frame of playback: the keys and the pointer read (on a `w` x `h` px target), a seek, skip or
// jump asked carried out, then the demo moved on by `wall_dt_s` at the speed (none while paused).
// `now_s` is the app's clock. Lines for the console in `say`.
TimedemoStep playback_step(DemoPlayback& p, Timedemo& t, const PlaybackInput& in, int w, int h,
                           double wall_dt_s, double now_s, std::vector<std::string>& say,
                           std::string& error);

// Their parts, a broadcast's step's too (demo_replays.hpp's `watch_live_step`): the keys, the
// pointer and the bar read into `p`'s asks (`live`: the bar has its live button, B goes back to
// live); the view on the player autotrack or the top fragger is at; and the watched player's record
// (`demo_status`) moved on a frame.
void playback_controls(DemoPlayback& p, const PlaybackInput& in, int w, int h, double length_s,
                       double now_s, bool live);
void playback_follow(DemoPlayback& p, Timedemo& t, std::vector<std::string>& say);
// Whether the view follows the action in `s`: asked for, or a live match of every player whose
// watcher picked nobody, or picked one who has left.
bool follows_action(const DemoPlayback& p, const DemoState& s);
void playback_record(DemoPlayback& p, const Demo& d);

// Whether the play bar shows at `now_s`: always under `demo_bar 2`; under 1 while paused or dragged
// and for kBarShowS after the pointer moved or a key.
bool playback_bar_shown(const DemoPlayback& p, double now_s);
// Whether the mouse pointer shows over what is watched: as the bar of `demo_bar 1` does, also where
// the bar never shows (then no pause holds it) or, as Quake II's (`scr_demobar`), always.
bool playback_pointer_shown(const DemoPlayback& p, double now_s);
// The pointer at `x`, `y` px this frame: a move shows it for kBarShowS. Whether it shows by that
// alone, which is all a joined server's spectator has (no bar, no pause); `playback_controls` reads
// it for what is played.
bool playback_pointer_seen(DemoPlayback& p, float x, float y, double now_s);

// The play bar into `overlay` when it shows, and the demo clock when it is on.
void playback_draw(ge::ui::DrawList& overlay, const DemoPlayback& p, const Timedemo& t, int w,
                   int h, double now_s);

// How far up the bar sits to clear the HUD: the height from the screen's bottom to the top of
// the HUD's boxes in its lower third (0 when there are none), px.
float hud_inset(std::span<const ge::hud::Placed> placed, int height);

// The highlights as console lines: time, who, what (everyone's when `all`).
std::vector<std::string> highlight_lines(const DemoPlayback& p, bool all);

}  // namespace shooters_edge::client
