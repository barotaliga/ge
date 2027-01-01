// A DEMO OR A MOMENT OF ONE SAVED AS A VIDEO FROM THE GAME (docs/shooters-edge.md § A demo as a
// video): V on DEMOS' selected demo, V or `demo_video` over what is watched. The video is the one
// `-demovideo` makes, and is made by it: the game's own program started again beside the window,
// with no window, on a device of its own, at the lowest priority, so the menus and a match played
// meanwhile keep their frames. One is made at a time; the others wait their turn.
//
//   VideoSaver saver;                              // outlives the menu and the console
//   std::string said = saver.save(ask, place);     // what to tell the player
//   ... each frame: for (line : saver.frame(now)) console.print(line);
//   saver.words("demos/duel.mvd")                  // "Saving the video: 42%, about 3 minutes
//   left."
//
// WHAT THE TWO SAY TO EACH OTHER: the program writes `video:` lines to its log (`VideoLine`: how
// far it is, the file it saved, why it could not), which the window reads four times a second.
// `--beside=<pid>` on its command line turns them on, names the file (`video_file`) and ends it
// when that process, the window, is gone.
//
// THE FILES go into `videos` in the player's own folder, named for the demo and the moment. While
// one is made it is `.video-<pid>.part.<ext>`, so a folder never holds half a video under a real
// name; what a window that crashed left there goes when the next one starts.
//
// ge:summary Demos and moments saved as videos from the menu or while watching, beside the game
// ge:keywords video_save save-video video-saver demo_video film export progress cancel queue
// ge:keywords beside child-process part-file videos-folder video_moment video_line
// ge:skill replay shooter
// ge:test tests/shooters_edge_video_save_test.cpp
#pragma once

#include <cstddef>
#include <deque>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::replay {
struct Highlight;
}

namespace shooters_edge::client {

// What to make a video of.
struct VideoAsk {
  std::string demo = {};        // as `find_demo` takes it
  std::string name = {};        // the file's name without its extension; "": the demo's
  double from_s = 0, to_s = 0;  // on the demo's timeline; `to_s` 0: all of it
  double length_s = 0;          // how long the video will be (0: not known)
  int track = -1;               // the player followed; -1: the program's choice
  bool temporary = false;       // `demo` was written for this alone, and goes with it
  bool upright = false;         // 1080x1920, for a phone (demo_upright.hpp)
};

// Where the game stands: the program, and what its command line opens the same game with.
struct VideoPlace {
  std::string program = {};  // "": this program
  std::string game = {};     // a content profile's id ("q2")
  std::string basedir = {};  // that game's install
  std::string folder = {};   // the game folder played ("ctf")
  std::string home = {};     // the player's data folder (`fs_homedir`)
  std::string videos = {};   // where the videos go
  std::string logs = {};     // where the program's log goes; "": the system's temporary folder
  // Settings the player gave in this window alone, a name and a value each ("demo_video_size").
  std::vector<std::pair<std::string, std::string>> sets = {};
};

enum class VideoState : unsigned char { waiting, making, saved, failed };

struct SavedVideo {
  VideoAsk ask;
  VideoPlace place;
  VideoState state = VideoState::waiting;
  double at_s = 0, of_s = 0;  // made so far, and in all (0: not known)
  double since = 0;           // the app's clock when it was begun, s
  std::string file = {};      // saved: the video
  std::string why = {};       // failed
};

// A line of its report: the file is H.264 with AAC, which phones play too.
inline constexpr std::string_view kPlaysAnywhere = "demovideo: it plays on phones too";

// One line the program tells the window.
struct VideoLine {
  enum class Kind : unsigned char { none, at, saved, failed } kind = Kind::none;
  double at_s = 0, of_s = 0;
  std::string words = {};  // the file, or why
};
std::string video_line(const VideoLine& l);
VideoLine read_video_line(std::string_view line);

// The game's program started again beside the window for `job` (its flags): the same game, install,
// folder and settings, ended with the process `beside`.
std::vector<std::string> program_args(const VideoPlace& place, const std::vector<std::string>& job,
                                      long beside);
// The command line that makes `ask` for the window that is process `beside`.
std::vector<std::string> video_args(const VideoAsk& ask, const VideoPlace& place, long beside);
// What a player is told of a saved video before he puts it up: the sites that do not take one so
// long (an upright one), and the command that makes a WebM one every phone plays.
std::vector<std::string> upload_notes(const std::string& file, double length_s, bool upright);
// This process, as `video_args` takes it.
long this_process();

// `<folder>/<name>.<ext>`, or `<name>-2` and on when there is one already.
std::filesystem::path video_file(const std::filesystem::path& folder, const std::string& name,
                                 std::string_view ext);
// The file it is until it is whole, and those in `folder` whose program is gone removed.
std::filesystem::path video_part(const std::filesystem::path& folder, long pid,
                                 std::string_view ext);
void drop_old_parts(const std::filesystem::path& folder);

// THE MOMENT V SAVES while a demo is watched at `now`: the replay on (`on`, null none), else the
// highlight the playhead is in, else the ten seconds before it and the five after. On a demo
// `length_s` long.
struct VideoMoment {
  double from_s = 0, to_s = 0;
};
VideoMoment video_moment(const ge::replay::Highlight* on,
                         std::span<const ge::replay::Highlight> found, double now, double length_s);

class VideoSaver {
 public:
  VideoSaver() = default;
  ~VideoSaver() { stop_all(); }
  VideoSaver(const VideoSaver&) = delete;
  VideoSaver& operator=(const VideoSaver&) = delete;

  // `ask` made once those before it are; what to tell the player.
  std::string save(VideoAsk ask, const VideoPlace& place);
  // The video of the whole of `demo` waiting or being made; stopped when it was (what to say in
  // the answer, "" there was none). `stop_all`: every one.
  bool making(std::string_view demo) const;
  std::string stop(std::string_view demo);
  std::string stop_all();
  // One frame at the app's clock: the next one begun, how far the program is read; what ended.
  std::vector<std::string> frame(double now);
  // How the video of `demo` stands, else the one being made; "" when there is nothing to tell.
  std::string words(std::string_view demo) const;
  // The video saved last of `demo`; "" none.
  std::string saved(std::string_view demo) const;
  // The video of the whole of `demo`, else a moment of it that is saved; null: neither.
  const SavedVideo* of(std::string_view demo) const;
  const std::deque<SavedVideo>& all() const { return videos_; }

 private:
  SavedVideo* current();
  void begin(SavedVideo& v, double now);
  void end(SavedVideo& v, VideoState state, std::string words, std::vector<std::string>& say);
  void read_log(SavedVideo& v, std::vector<std::string>& say);
  void halt(SavedVideo& v);

  std::deque<SavedVideo> videos_;  // in the order asked for; the ended ones stay to be told of
  long pid_ = 0;                   // the program making `current()`; 0 none
  std::string log_;
  std::size_t log_read_ = 0;
  double look_ = 0;  // the app's clock of the next look at the log
  double now_ = 0;
};

}  // namespace shooters_edge::client
