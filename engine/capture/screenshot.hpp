// SCREENSHOTS (docs/replays.md § Screenshots): the frame the player asks for kept as a picture
// file in the game's own folder, with no frame of the game waiting for it.
//
// - A GAME'S PART is its wiring and nothing more: the folder and the name, `add_screenshot_cvars`
//   and `add_screenshot_command` (the console's `screenshot`, which calls `request`) before the
//   console runs the command line, a key bound to `screenshot` (F12 in both games), and one call a
//   frame to render/screenshot_copy.hpp's `ScreenshotCopy`, which asks `due`, copies the frame
//   back with no stall and hands the pixels to `write` when they arrive a frame or two later.
// - THE WRITE: `write` copies the pixels and the player's settings and returns at once. A worker
//   thread of its own packs them in the format the settings name (capture/still.hpp: png, jpg,
//   avif or heic, falling back when this build or machine cannot make it) and writes the file
//   under a temporary name renamed over, so a half-written screenshot is never left. The folder
//   is made when it is missing. With `kMaxQueued` pictures already waiting a new one is refused
//   and said so, never queued without bound.
// - THE SETTINGS are the player's cvars (`add_screenshot_cvars`, archived): `scr_format` png, jpg
//   (the default: opens everywhere, a tenth of a PNG), avif or heic (jpeg is jpg; tga and pcx,
//   formats no longer written, are png); `scr_quality` 1..100 (90) for the lossy ones;
//   `scr_chroma` 444 (the default: a JPEG's colour at full size, so a HUD's coloured letters stay
//   sharp) or 420 (halved each way, about a quarter smaller); `scr_folder` another folder: a name
//   beside the game's screenshot folder ("" that one) or a whole path (`~/Desktop/quake`).
// - A NAMED ONE (`screenshot <name>`, `request(name)`): `<name>.<ext>` in the folder instead of the
//   time's name, never written over another.
// - THE NAME: `<prefix>-YYYY-MM-DD-HHMMSS.<ext>` in local time (`screenshot_stem`), then `-2`, `-3`
//   ... when that second already has one, so the folder lists in the order they were taken and no
//   screenshot is ever written over another. A template (`scr_template`, `quakeXXX`) names it
//   instead: the first free number in its X's, the time's name once every number is taken.
// - THE REPORT: each file written, or why it was not, comes back from `poll` on the game's thread
//   as a line for its console. `screenshot silent` (`request_silent`) says nothing when the file
//   is written, only when it is not (a script or a key that takes many).
// - A LEVELSHOT (`levelshot`, `request_levelshot`): the map's picture for the menus, the frame
//   scaled to `kLevelshotWidth` wide (its shape kept) and written as `levelshots/<map>.jpg` beside
//   the screenshots folder, over the map's last one: one picture a map, the newest.
//
// ge:summary Screenshots: the key's request, the settings, the frame packed and written off-thread
// ge:keywords screenshot f12 print-screen png still picture frame worker no-stall request due
// ge:keywords write poll flush screenshot_stem screenshots-folder scr_format scr_quality scr_chroma
// ge:keywords add_screenshot_cvars add_screenshot_command still_options jpeg-quality scr_folder
// ge:keywords scr_template scr_compression screenshot_template_name name-template
// ge:keywords named-screenshot screenshot-name grab take_grab remote-screenshot screenshotpng
// ge:keywords screenshotjpg screenshottga screenshot-silent request_silent levelshot
// ge:keywords request_levelshot add_levelshot_command map-picture levelshots-folder
// ge:skill replay
// ge:test tests/capture_screenshot_test.cpp
#pragma once

#include <algorithm>
#include <condition_variable>
#include <cstdint>
#include <ctime>
#include <deque>
#include <functional>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "capture/still.hpp"

namespace ge::console {
class Console;
class Cvars;
}  // namespace ge::console

namespace ge::capture {

struct ScreenshotSettings {
  std::string format = "jpg";  // scr_format: png, jpg, avif, heic (jpeg is jpg; tga, pcx png)
  int32_t quality = 90;        // scr_quality: 1..100
  int32_t chroma = 444;        // scr_chroma: 444 full, 420 halved (JPEG)
  std::string folder;          // scr_folder: "" the writer's own; a name beside it; a whole path
  std::string name_template;   // scr_template: "" by the time; X's numbered ("quakeXXX")
  int32_t compression = 6;     // scr_compression: 0 a PNG's rows stored, 1..9 packed
};

// scr_format, scr_quality, scr_chroma, scr_folder, scr_template and scr_compression bound to `s`,
// archived (the player's to keep).
void add_screenshot_cvars(console::Cvars& cvars, ScreenshotSettings& s);
// The settings as the writer's options; an unknown format is JPEG, said in `note`.
StillOptions still_options(const ScreenshotSettings& s, std::string& note);

class Screenshots;
// The console's `screenshot`: the next frame shown taken by `writer`; `where` names its folder in
// the command's help ("<game folder>/screenshots/").
void add_screenshot_command(console::Console& console, Screenshots& writer, std::string_view where);

// screenshotjpg, screenshotpng and screenshottga: the next frame in that format, named or not.
void add_screenshot_format_commands(console::Console& console, Screenshots& writer);

// The console's `levelshot`: the map `map_name` answers ("" none loaded) pictured for the menus.
void add_levelshot_command(console::Console& console, Screenshots& writer,
                           std::function<std::string()> map_name);

// `<prefix>-YYYY-MM-DD-HHMMSS` for the local time `t`.
std::string screenshot_stem(std::string_view prefix, const std::tm& t);

// A screenshot's name by the player's template (`scr_template`): its last run of X's replaced by
// `n`, zero-padded to the run's length ("quakeXXX" and 7: "quake007"); the template itself when it
// has no X; "" when `n` does not fit the run.
std::string screenshot_template_name(std::string_view tpl, int n);

class Screenshots {
 public:
  static constexpr int kMaxQueued = 4;  // pictures waiting for the worker before one is refused
  static constexpr int kLevelshotWidth = 512;  // a levelshot's width; its height keeps the shape

  // Screenshots written to `dir` (made when the first is written) as `<prefix>-<time>.<ext>`, in
  // the format `settings` names when each is handed in (the defaults when null; it must outlive
  // the writer).
  Screenshots(std::string dir, std::string prefix, const ScreenshotSettings* settings = nullptr);
  Screenshots(const Screenshots&) = delete;
  Screenshots& operator=(const Screenshots&) = delete;
  ~Screenshots();  // the pictures still waiting are written first

  // The key was pressed: the next frame drawn is taken.
  void request() {
    if (std::find(asked_names_.begin(), asked_names_.end(), "") == asked_names_.end())
      asked_names_.emplace_back();  // pressed twice before a frame: one picture
    asked_ = file_asked_ = true;
  }
  // A GRAB: the next frame drawn kept in memory instead of a file (a server asked for a picture
  // of the player's screen), scaled to `width` x `height` and packed as JPEG at `quality`; read
  // it with `take_grab` once the worker has it. False when one is already waiting.
  bool grab(int width, int height, int quality);
  // The grab's bytes, once (false: none ready). An empty picture means the frame could not be
  // packed.
  bool take_grab(std::vector<uint8_t>& out);
  // The same, named `name` (`screenshot <name>`, a match's scoreboard): `<folder>/<name>.<ext>`,
  // `-2`, `-3` ... when that is taken; several named before the next frame are each written from
  // it; a folder in the name is made. False, with the reason in `why`, for a name that leaves the
  // folder (`..`, a path from the root) or is empty.
  bool request(std::string name, std::string* why);
  // The next picture's file written without a line in `poll` (a fault is still said).
  void request_silent() {
    request();
    silent_ = true;
  }
  // The map `map`'s levelshot from the next frame: `<folder's parent>/levelshots/<map>.jpg`,
  // scaled, over the last one. False, with the reason in `why`, for a map name that leaves the
  // folder or is empty.
  bool request_levelshot(std::string map, std::string* why);
  // The levelshot's path for `map` (beside the screenshots folder).
  std::string levelshot_path(std::string_view map) const;
  // The next picture asked for in `format` (png, jpg, tga) and, above 0, at `quality`, whatever
  // the settings say (screenshotpng, screenshotjpg).
  void request_format(std::string format, int quality = 0) {
    asked_format_ = std::move(format);
    asked_quality_ = quality;
  }
  // Whether a picture is asked for and not yet taken (a window keeps drawing until it is, so a
  // `screenshot` just before `quit` is still written).
  bool asked() const { return asked_; }
  // Whether this frame is the one to copy back; true once a request, then false until the next.
  // The names, the format and the grab asked for so far go with that copy: the next `write` takes
  // them, so a name asked while one copy is still coming back is written from the frame after,
  // and a copy with nothing of its own left to write writes nothing.
  bool due();
  // The copy `due` asked for could not be made this frame: what it carried waits for the next.
  void retry();
  // The frame's pixels (RGBA8, rows top to bottom, no padding) handed to the worker, named by the
  // local time now. False, with the reason in the next `poll`, when too many are waiting.
  bool write(uint32_t width, uint32_t height, std::span<const uint8_t> rgba);
  // The lines the worker has to report since the last call (a file written, or why not).
  std::vector<std::string> poll();
  // Block until every picture handed in is written (the end of a session, a test).
  void flush();

  const std::string& dir() const { return dir_; }
  // Another folder for the pictures from the next one taken (another game opened); called on the
  // thread that hands them in, as `write` is. The folder, as `dir`.
  const std::string& set_dir(std::string dir) {
    dir_ = std::move(dir);
    return dir_;
  }

 private:
  struct Job {
    std::string path;  // "": a grab, kept in `grabbed_`
    int grab_width = 0, grab_height = 0;
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
    StillOptions options;
    std::string note;     // why the format is not the one asked for
    bool silent = false;  // no line when written
    int fit_width = 0;    // above 0: scaled to this width, its shape kept (a levelshot)
  };
  // What one copy back writes: the names asked before it (none: by the time), whether a file and
  // a grab were asked for, and the picture's own format.
  struct Taken {
    std::vector<std::string> names;
    bool file = false, grab = false;
    std::string format;
    int quality = 0;
    bool silent = false;
    std::string level;  // a levelshot of this map ("": none)
  };
  void work();
  std::string next_path(std::string_view ext, const std::string& named, const std::string& tpl);
  std::string folder() const;                 // `dir_`, or the settings' folder beside it
  bool taken(const std::string& path) const;  // handed out already (`handed_`)

  std::string dir_;
  std::string prefix_;
  const ScreenshotSettings* settings_ = nullptr;
  bool asked_ = false;
  bool file_asked_ = false;                      // a file was asked for (not only a grab)
  bool grab_wanted_ = false, grab_out_ = false;  // a grab asked for; one in the worker or ready
  int grab_width_ = 0, grab_height_ = 0, grab_quality_ = 70;
  bool grab_ready_ = false;
  std::vector<uint8_t> grabbed_;
  // The names asked for since the last frame taken, each written from that frame ("": by the
  // time); two asked before a frame is drawn are both kept, never the first lost.
  std::vector<std::string> asked_names_;
  std::string asked_format_;  // the next picture's own format ("": the settings')
  int asked_quality_ = 0;
  bool silent_ = false;              // the next picture's file written without a line
  std::string asked_level_;          // the map whose levelshot the next frame is ("": none)
  std::deque<Taken> taken_;          // the copies `due` started, oldest first, each one's own asks
  std::vector<std::string> handed_;  // the paths handed to the worker, written or not yet
  std::string last_stem_;            // the second the last name was taken in, and its count
  int last_count_ = 0;

  std::mutex mutex_;
  std::condition_variable wake_, idle_;
  std::deque<Job> jobs_;
  std::vector<std::string> lines_;
  bool busy_ = false;
  bool stop_ = false;
  std::thread worker_;  // started by the first write
};

}  // namespace ge::capture
