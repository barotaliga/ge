// THE DEMO BENCHMARK: a recorded game (demo.hpp) played back as fast as the machine draws it, at
// the settings the window has, and the frame rate it reached. The window runs it from the console
// (`timedemo <demo>`) or the command line (`-timedemo <demo>`, which quits with the report);
// the `se-timedemo` lab runs the same loop into an offscreen target.
//
// THE RULE: ONE DEMO FRAME A DRAWN FRAME, whatever the demo's own clock says (a single-player
// block, or a client recording's packet). So every machine draws the same frames and the time it
// took is the measure; the demo's clock is not waited on. The window draws every frame but shows
// only some (main.cpp: a window's present waits for the display on some platforms whatever its
// mode), and has no frame cap. A level start loads its map from the search path
// and rebuilds the world's frame, and the frames until `kSkipAfterLevel` draws later are not
// timed (the load, the pipelines' first use).
//
// THE REPORT (`bench_stats`): the frames timed and the seconds they took; the AVERAGE frame rate
// (frames over seconds), the MAX (one over the shortest frame) and the MIN (one over the
// longest); the 1% LOW and the 0.1% LOW: the slowest 1% (0.1%) of frames, at least one, as a
// frame rate over their own time; the median and 99th-percentile frame in milliseconds.
//
// THE GPU'S FRAME (`PassTimes`): each timed frame's GPU span (its first pass's start to its last
// pass's end), a frame or more late (the timer's); a GPU without timestamp queries gives none and
// the report says so. A pass's own timestamps do not say what it costs: a tiled GPU overlaps the
// passes, and each one's reading stretches over its neighbours' work.
//
// THE PRICE (`prices`): what each thing the look draws costs, found the one honest way: the demo
// played again with that thing switched off, its median frame and span against the base's. The
// base is played before and after every such run and each saving is read against the mean of the
// two around it, so a machine that warms or gets busier over the minutes does not read as a
// saving; the largest gap between two neighbouring base runs is the noise a saving has to clear.
//
// FINDING THE DEMO (`find_demo`): the name as given through the search path (a pack's
// `demo1.dem`, a loose file in the game folder), then with `.dem` added, then the first file in
// the search path whose name before its extension is the name; then the name as a path on disk.
//
// ge:summary The demo benchmark: a recording played flat out, one demo frame a drawn frame
// ge:keywords timedemo benchmark demo fps frame-rate average max min one-percent-low low
// ge:keywords percentile frame-time find_demo bench_stats bench_report timedemo_start
// ge:keywords attract_words
// ge:keywords timedemo-log bench_dump
// ge:keywords timedemo_step timedemo_mark demo_view demo_status unlocked-fps vsync-off
// ge:keywords gpu-span span_add span_report price prices price_report switch-off-pricing
// ge:keywords demo_game_dir demo_folder gamedir game-folder mod-folder fortress
// ge:keywords cl_demosnaps seek-snapshot demo-snapshot seek-back
// ge:keywords playdemo playdemo_step demo_speed demo-pace timeline demo_seek seek demo-timeline
// ge:keywords demo_drawn smooth lerp
// ge:skill shooter perf
// ge:test tests/shooters_edge_demo_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "render/view.hpp"
#include "shooter/bsp_world.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_lerp.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/hud/status.hpp"

namespace shooters_edge::client {

inline constexpr int kSkipAfterLevel = 3;     // frames not timed after a level starts
inline constexpr double kMostPlayStep = 0.1;  // playback: the most wall time one frame counts, s
// Playback: a frame further ahead of the clock than this is not waited for (the clock joins it), s
inline constexpr double kMostPlayAhead = 3;

struct BenchStats {
  int64_t frames = 0;
  double seconds = 0;
  double avg_fps = 0, max_fps = 0, min_fps = 0, low1_fps = 0, low01_fps = 0;
  double p50_ms = 0, p99_ms = 0;
};

// The report over the timed frames' lengths, s each.
BenchStats bench_stats(std::span<const double> frame_s);
// The report as lines for the console and the terminal: what was played and at what.
std::vector<std::string> bench_report(const std::string& demo, const std::string& setup,
                                      const BenchStats& s);

// A timedemo's result as the record appended to `timedemo.log`, a small XML
// block: `timedemo` with the local `date` (YYYY-MM-DDTHH:MM:SS), `system` (`os`, the hardware
// `setup`), `client` (the game's name and the renderer), `demo` (its name as opened) and `result`
// (`frames`, `time` as PT<s>S and `fps`, six decimals).
std::string bench_dump_record(const std::string& demo, const std::string& setup,
                              const BenchStats& s, const std::string& date);
// The record appended to `path`; false with the player's line when it cannot be written.
bool bench_dump(const std::filesystem::path& path, const std::string& record, std::string& error);
// The local time now as YYYY-MM-DDTHH:MM:SS.
std::string local_date_now();

// The window's last line: its frames, their mean and the longest (a hitch a load or a stall made).
std::string run_line(int64_t frames, double seconds, double longest_s, int w, int h,
                     unsigned errors);

// The GPU's span of each timed frame over a run, ms, and each pass's own time by its name (the
// frames it ran in; on a tiled GPU passes overlap, so they add up to more than the span).
struct PassTimes {
  std::vector<double> span_ms;
  std::vector<std::pair<std::string, std::vector<double>>> pass_ms;
  uint64_t timed_frame = 0;  // the frame read last (world_frame's number), so none counts twice
};
// A frame's GPU span (NaN, not measured, left out).
void span_add(PassTimes& p, double ms);
// A pass's GPU time in a frame (NaN, not measured, left out).
void pass_add(PassTimes& p, std::string_view name, double ms);
// The report's GPU line: the median span, or that this GPU has no timestamp queries.
std::string span_report(const PassTimes& p);
// One line a pass, the dearest first: its mean a timed frame (0 in the frames it did not run),
// its median where it ran and in how many frames; empty when nothing was timed.
std::vector<std::string> pass_report(const PassTimes& p, size_t frames);

// One run of a price: what was switched off (empty for the base) and its medians, ms (span NaN
// when the GPU has no timestamp queries).
struct PriceRun {
  std::string name;
  double frame_p50_ms = 0;
  double span_p50_ms = 0;
};
// What switching a thing off saved against the base: the frame's and the span's, ms.
struct Price {
  std::string name;
  double frame_ms = 0;
  double span_ms = 0;
};
// Each run's saving against the base runs either side of it (`bases`: one more than `off`, base
// i played before off i), the most saved first.
std::vector<Price> prices(std::span<const PriceRun> bases, std::span<const PriceRun> off);
// The largest gap between two neighbouring base runs' median frames, ms.
double price_noise(std::span<const PriceRun> bases);
// The price as lines: the base runs' spread (the noise) and each saving, most first, each run's
// name followed by `what` (" off": "r_water off saves ..."; "" for a name that says it all).
std::vector<std::string> price_report(std::span<const PriceRun> bases, std::span<const Price> saved,
                                      std::string_view what = " off");
// The median of `v` (0 when empty).
double median_of(std::vector<double> v);

// The demo `name` (see above) as bytes; `found` says where it came from. False with the places
// tried and the next step.
// `extensions` are tried in order on a name without one (the game's, profiles/game_profile.hpp).
bool find_demo(const SearchPath& files, const std::string& name,
               std::span<const std::string_view> extensions, std::vector<uint8_t>& out,
               std::string& found, std::string& error);

// THE DEMO'S GAME FOLDER: a multiplayer recording names the game folder its server ran
// (`DemoState::game`: "fortress" for a team mod), and the mod's models,
// sounds and maps live there. The folder to play it from, given the window opened on `opened`
// (the `-game` asked, the base folder when none was) under `basedir`: `recorded` when the window
// is on the base folder and `<basedir>/<recorded>` exists (the base kept under it, as `-game`
// mounts it); else `opened`, so a `-game` asked wins. `note` is the console's line when the
// recorded folder is not there (empty otherwise, and for the game's multiplayer folder, which its
// servers name and which adds nothing the base lacks): the demo then plays on the folder opened.
// `content` is the recording's game's content row: its base folder and its multiplayer folder.
std::string demo_game_dir(const std::string& basedir, const std::string& opened,
                          const std::string& recorded, std::string& note,
                          const ge::classic::content::Profile& content);

// The window's side of it: the folder a demo's level loads from, kept across its levels. At each
// level start `demo_folder` mounts `demo_game_dir`'s answer when it changed (`path`, null while
// the demo plays from `window`), the lines for the console in `say` (the folder mounted, the note
// once, a folder that did not open), and returns the search path to load from. A recording of the
// other program than the one whose packs the window holds (`DemoState::multiplayer`) has the folder
// mounted as that program does. The recording's
// game is its module's (`DemoState::module`); a recording no module began plays from `window`.
struct DemoFolder {
  std::unique_ptr<SearchPath> path;
  std::string game;  // the folder `path` is ("": the window's)
  std::string note;  // the last note said
};
const SearchPath& demo_folder(DemoFolder& f, const std::string& basedir, const std::string& opened,
                              const DemoState& s, const SearchPath& window,
                              std::vector<std::string>& say);
// The same before a level is read, for a reader that opens sounds and pictures first (a video): the
// packs of the program that made `d`, which a copy of it read to its first level says. The mod
// folder it names is not followed.
const SearchPath& demo_program(DemoFolder& f, const std::string& basedir, const std::string& opened,
                               const Demo& d, const SearchPath& window,
                               std::vector<std::string>& say);

// THE TIMELINE: the seconds a play bar, a seek and a highlight are placed on. The demo's own
// clock starts over at each level and may stall (a long pause in a recording), so the timeline
// moves on by each frame's step of the demo's clock, held to 0..`kTimelineGap`, and not at all at
// a level's first frame. It is the clock `-demovideo`'s pictures run on (demo_video.hpp), so a
// time read off the bar names the same moment in a video.
inline constexpr double kTimelineGap = 0.25;  // the most one demo frame moves the timeline, s

struct DemoTimeline {
  double t = 0;      // s
  double last = -1;  // the last frame's own demo time (-1: a level's first frame next)
  // A frame read; `new_level` when it starts a level.
  // `time` is the frame's on the playback's clock (under 0: the state's own).
  void frame(const DemoState& s, bool new_level, double time = -1);
};

// WHAT THE FRAMES READ SINCE THE LAST DRAW CARRIED, kept while `Timedemo::hear` is on (playdemo):
// a drawn frame reads several demo frames, and each frame's sounds, voices, prints and centre
// message last only until the next is read (demo.hpp), so they are gathered here for the window
// to play and show (demo_heard.hpp), then emptied. A seek drops what it read past.
struct DemoHeard {
  std::vector<DemoSound> started;
  std::vector<std::pair<int, int>> stopped;
  std::vector<DemoVoice> voice;
  std::vector<DemoPrint> prints;
  std::string centre;  // the last centre message; empty when none
  void clear() { *this = {}; }
};

// A SEEK SNAPSHOT: the demo as read up to a moment (its bytes left out: they are the demo's own),
// where its timeline stood and the levels started by then. A seek back starts from the last one
// at or before its time instead of from the demo's start.
struct DemoSnap {
  Demo demo;
  DemoTimeline timeline;
  int levels = 0;
};

struct PackingFiles;  // demo_archive.hpp

struct Timedemo {
  std::string name;                // as asked
  std::string found;               // where it was read from
  std::vector<std::string> tries;  // the game's own lines for the search (GameAdapter::demo_tries)
  // It did not open for want of another program's files the game can fetch (packing_fetch.hpp).
  const PackingFiles* needs = nullptr;
  Demo demo;
  Demo start;  // the demo as opened, which a seek back starts again from
  // A demo series (demo.hpp's DemoSeries): each next recording becomes `start`, and the timeline
  // where it began is where a seek back to its start lands.
  DemoTimeline entry_timeline;
  bool entry_begun = false;  // a series' next recording began: the window scans it again
  // Snapshots every `snap_every_s` of the timeline as the frames are read (`cl_demosnaps`; 0
  // none), in timeline order: a seek back starts from the last one before it.
  std::vector<DemoSnap> snaps;
  double snap_every_s = 0;
  DemoTimeline timeline;        // where the frames read have reached
  std::vector<double> frame_s;  // the timed frames, s
  PassTimes passes;             // the timed frames' GPU spans
  int skip = 0;                 // frames still to go untimed
  int levels = 0;               // the level starts the window has loaded
  uint64_t last_ns = 0;         // the last mark (0: none yet)
  bool active = false;
  bool quit_after = false;  // the command line's run: quit with the report
  bool paced = false;       // played at the demo's pace (playdemo), not flat out
  double clock = -1;        // the paced run's demo clock, s (-1: not started)
  bool hear = false;        // gather each frame's sounds and prints into `heard`
  DemoHeard heard;
  bool seek_prints = false;  // a seek keeps the prints it reads past (`demo_jump_skip_messages 0`)
  bool seek_stops_at_intermission = false;  // the next seek ends where an intermission starts
  // Drawn between frames (demo_lerp.hpp; playdemo's `demo_lerp`): every frame read is kept.
  bool smooth = false;
  DemoLerp lerp;
  // THE SECOND READER, some frames ahead of the first (demo_peek), for the curve and the pace
  // (demo_lerp.hpp). `ahead_at` are the frames it read that the first has not come to: where each
  // left the reader. It starts again as a copy of the first (`ahead_on` false) when the first came
  // to another frame than it did: a seek, another player followed, the next recording of a series.
  struct AheadAt {
    size_t pos = 0;
    int64_t frames = 0;
    double time = 0;
  };
  Demo ahead;
  std::deque<AheadAt> ahead_at;
  SteadyClock ahead_steady;
  bool ahead_on = false;
  bool ahead_held = false;  // it stands at a frame not to be kept (a level's first, a fault)
  bool seeking = false;
  // The last frame read's time on the playback's clock: its own, or a client's recording's on the
  // steady clock while it is drawn on the curve (demo_lerp.hpp § A STEADY CLOCK). The paced run,
  // the timeline and the frames kept all run on it.
  double time = -1;
  SteadyClock steady;
  // Told every frame read with a map to show, but for those a seek passes over: for whoever follows
  // the watched player frame by frame (watched_moments.hpp). Empty: nobody does.
  std::function<void(const Demo&)> each_frame;
};

// The end of a run, told: a paced one says it ended or why it stopped; a timed one `say`s its
// report (kept in `dump_log` as well while `dumps` is set), prints its GPU spans, or says why it
// stopped early. True when the run failed (stopped early by anything but the player).
bool bench_end_report(ge::console::Console& c, const Timedemo& bench, const std::string& why,
                      bool by_player, const std::string& setup, int dumps,
                      const std::filesystem::path& dump_log,
                      const std::function<void(const std::string&)>& say);

// What the window draws of `t`: a paced run with `smooth` between its last two frames at its
// clock (demo_lerp.hpp), else the last frame as read.
const DemoState& demo_drawn(Timedemo& t);

// The word before a demo's console line, named for what asked: the title's own run
// (`menu_attract`), `playdemo` or `timedemo`.
std::string demo_asked_by(bool for_attract, bool play);

// `name` found and opened by the game's adapter (game_adapter.hpp); the run begins at the next
// step.
bool timedemo_start(const SearchPath& files, const std::string& name, Timedemo& t,
                    std::string& error, const GameAdapter& game = home_adapter());

// The title loop's recordings in `list` that the game's files hold, in order: a game's own list
// names every release's (Quake II's demo release has one, the full game two of its own), and each
// install holds only some. None held: the whole list, so the first one's absence is told.
std::vector<std::string> attract_words(const std::string& list, const SearchPath& files,
                                       const GameAdapter& game);

// WHAT A PLAYED DEMO GIVES WAY TO: something else asked for this frame (a map, a save, a game
// folder, a server joined, another demo). A demo playing is stopped for it; a title demo asked
// for and not started yet is never started, so a `map` typed or run from a cfg as the title's
// demo is about to start is not held behind the whole demo.
struct AskedElsewhere {
  bool map = false;     // the map asked for changed this frame
  bool save = false;    // a save asked for
  bool folder = false;  // a game folder asked for
  bool joined = false;  // a server joined this frame
  bool demo = false;    // another demo asked for
};
// What `AskedElsewhere::demo` is told against: the demo waiting (`ask`) when it is the title's own
// (`attract`), as it was before the frame's queued commands (`unfed`) when they asked for another
// (`fed`); "" for any other, which is always an ask of the player's: the command line and a
// commands file ask before the frame looks.
inline std::string demo_asked_before(const std::string& ask, const std::string& unfed, bool fed,
                                     bool attract) {
  if (!attract) return {};
  return fed && !unfed.empty() ? unfed : ask;
}
// The menu is put away for a map or a recording asked for this frame, typed in the console as
// much as picked from a page: the player asked to see it. A title recording (`attract`) plays
// behind the menu instead. A server joined puts it away the same way (typed in the console, or
// on the command line of a window started straight into a match), except while the server
// browser is up (`browsing`): that page says itself whether it stays over the match joined.
inline bool menu_gives_way(const AskedElsewhere& a, bool attract, bool browsing = false) {
  return a.map || (a.demo && !attract) || (a.joined && !browsing);
}
inline bool demo_gives_way(const AskedElsewhere& a) {
  return a.map || a.save || a.folder || a.joined || a.demo;
}

enum class TimedemoStep : uint8_t {
  frame,      // draw this frame
  new_level,  // load `t.demo.state.map`, then draw this frame
  end,        // the demo is over: report
  error,      // a frame did not read: report what was timed and the error
};
// The next demo frame. Its `effects` hold every temporary entity read since the last step (the
// signon's frames before a map too), for the effects (demo_fx.hpp).
TimedemoStep timedemo_step(Timedemo& t, std::string& error);
// The frames after the last one read, up to `kPaceLook` past it and at least one, read ahead by the
// second reader into the curve's `coming` (demo_lerp.hpp's `lerp_ahead`); the first is left as it
// stood. `timedemo_step` calls it for every frame it keeps while `smooth` and the curve are on.
void demo_peek(Timedemo& t);

// PLAYBACK AT THE DEMO'S OWN PACE (`playdemo <demo>`): the same run, but each drawn frame reads
// the demo frames up to the demo's clock moved on by the frame's wall time (at most
// `kMostPlayStep`) times `speed` (`demo_speed`, 0..20; 0 pauses), none when the clock has not
// reached the next one. A level start stops the step there as `new_level` and sets the clock to
// that level's time; the frames are not timed. The state's `effects` are every frame's read this
// step (none when none was read).
TimedemoStep playdemo_step(Timedemo& t, double wall_dt_s, double speed, std::string& error);

// SEEKING: the demo stood at the first frame at or after `timeline_s` on the timeline (a frame
// before the last one read starts again from the last snapshot at or before it, else from
// `start`; every frame up to it is read, nothing drawn), the paced clock set to it. `new_level`
// when the level is not the one it was on (load `t.demo.state.map`); `end` when the demo ends
// before it (left on its last frame); `error` as the step's.
TimedemoStep demo_seek(Timedemo& t, double timeline_s, std::string& error);

// A frame presented at `now_ns`: its length is timed unless it is one of the untimed frames.
void timedemo_mark(Timedemo& t, uint64_t now_ns);

// The view of the demo's eye: its look, the window's field of view `fov_y` (rad); Quake II's
// kick angles on it while `kick` (cl_kickangles).
ge::render::FrameView demo_view(const DemoState& s, double fov_y, double time_s, bool kick = true);
// The HUD's snapshot from the demo's stats.
hud::Status demo_status(const DemoState& s, double t);
// The liquid the player stands in, read off the level's point hull where the stream does not say
// it (Quake's and QuakeWorld's: Quake II's frame does): `water_level` 1 at the feet, 2 at the
// waist, 3 over the eyes, and `liquid` 1 water, 2 slime, 3 lava, as a local game counts them.
void demo_liquid(hud::Status& h, const DemoState& s, const ge::shooter::BspWorld& world);

}  // namespace shooters_edge::client
