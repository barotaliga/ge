// THE LOADED GAME'S RECORDINGS KEPT KNOWN: the engine's library (replay/library.hpp) told what this
// game's recordings are called, how one is read (demo_facts.hpp: its last match's scoreboard, the
// map, the day) and where they lie, for DEMOS in the menu (replay/recordings_page.hpp) and the
// console's `demo_find`. One library for the window; another game loaded turns it to that game's.
//
//   DemoLibrary demos;                         // outlives the menu and the console
//   demos.attach(console, menu, prefs);
//   demos.show_game(adapter, files.vfs, folder);   // at the start and after every switch
//   demos.start();                                 // never in a measured run
//   ... each frame: demos.frame(a level is played with the menu down);
//
// THE FOLDERS (`demo_folders`) are the player's and the same in every game; each game lists the
// kinds it plays there, and a recording of another game's says so. What was read is kept in
// `<prefs>/recordings/<game>.recordings`.
//
// THE RECORDINGS IN THE GAME'S PACKS are no files: their bytes are taken once the page is opened
// and read on a thread that gives way to the game, and the page lists them by name until then.
//
// WHAT THE PAGE IS OPENED WITH (`visit`): the library and all it needs of this game, a recording's
// story as the page's (`page_story`), and what the window adds of its own in `hands`: the check
// before one plays, videos, a file shown in its folder, the maps' pictures.
//
// ON THE NET (`demo_sources`): the engine's sites told this game's words (demo_sites.hpp); one
// fetched lands in the game's `net-demos` folder, which the library searches like the rest.
//
// THE SAME WITHOUT A WINDOW: `tell_library` is all a game tells its library and its sites, for the
// window and for `secli demos find` (cli/demo_finder.hpp) alike.
//
// ge:summary The loaded game's recordings indexed for DEMOS: its reader, folders and packs' own
// ge:keywords demo-library demo index scan recordings folders demo_library show_game packed facts
// ge:keywords tell_library player_names recording_reader read_recording demo_folders pause
// ge:keywords page_story recordings-setup hands
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_library_test.cpp
#pragma once

#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core/side_work.hpp"
#include "replay/library.hpp"
#include "replay/library_marks.hpp"
#include "replay/library_settings.hpp"
#include "replay/net_recordings.hpp"
#include "replay/recordings_page.hpp"
#include "shooters_edge/client/demos/demo_story.hpp"
#include "vfs/search.hpp"

namespace ge::console {
class Console;
}
namespace shooters_edge::menu {
class GameMenu;
}

namespace shooters_edge::client {

struct GameAdapter;

// The library's reader for `game`.
ge::replay::RecordingReader recording_reader(const GameAdapter& game);

// `settings`' library and `net` told of `game`: how its recordings are read and called, `own` (its
// folder, searched with the player's folders in `settings`), the index kept in the folder `index`,
// and its words for the sites. `sites`: what only the caller knows (who asks, the proxy, the
// console); the rest of it is filled here. The own folder as the library has it.
std::string tell_library(const GameAdapter& game, const std::string& own, const std::string& index,
                         ge::replay::LibrarySettings& settings, ge::replay::NetRecordings& net,
                         ge::replay::NetRecordingsSetup sites);
// The settings DEMOS keeps, for the window and the command line alike: `demo_folders`,
// `demo_sources`, and `demo_my_names` into `my_names`. All three outlive the console.
void add_demo_settings(ge::console::Console& con, ge::replay::LibrarySettings& settings,
                       ge::replay::NetRecordings& net, std::string& my_names);
// The names a player goes by: `name`, and `more` (`demo_my_names`) with semicolons between.
std::vector<std::string> player_names(const std::string& name, const std::string& more);

// A story as the page lists it: its moments and players, and the match as the shooter's graph
// (shooter/match_timeline.hpp) with its sides. `s` outlives the answer.
void page_story(const ge::shooter::MatchStory& s, ge::replay::RecordingStory& out);

class DemoLibrary {
 public:
  DemoLibrary() = default;
  ~DemoLibrary() { drop_packed(); }
  DemoLibrary(const DemoLibrary&) = delete;
  DemoLibrary& operator=(const DemoLibrary&) = delete;

  // The setting and commands on `con`, the library shown by `menu`'s DEMOS; `prefs` the player's
  // settings folder ("": nothing is kept between launches). All outlive this but `prefs`.
  void attach(ge::console::Console& con, menu::GameMenu& menu, const std::string& prefs);
  // What the window hands the page besides (`check`, `films`, `reveal`, `map_picture`).
  ge::replay::RecordingsSetup& hands() { return hands_; }
  // What the page is opened with, now.
  ge::replay::RecordingsSetup visit();
  // The game loaded: its recordings from now on, in `folder` (its install) and the player's
  // folders, and those in `files`' packs.
  void show_game(const GameAdapter& game, const ge::vfs::SearchPath& files,
                 const std::string& folder);
  void start() { library_.start(); }
  // One frame: no file is begun while `playing`; the packs' recordings go to the page once read.
  void frame(bool playing);
  // The packs' recordings read before it returns (a lab's picture of them).
  void finish_packed();

  ge::replay::RecordingLibrary& library() { return library_; }
  ge::replay::NetRecordings& net() { return net_; }
  // One was watched up to `at_s` of its `length_s` (0 unknown), or to its `end`: kept for the next
  // time. `path` as it was asked for: a file's or a packed one's name.
  void watched(const std::string& path, double at_s, double length_s, bool end);
  // The selected recording's moments and players (H and P on the page).
  DemoStories& stories() { return stories_; }
  // One's story read before it returns (a lab's picture of it).
  void story_now(const ge::replay::RecordingFacts& facts) {
    stories_.now(facts.path, packed(facts.path));
  }

 private:
  struct Packed;
  DemoStories stories_;
  ge::replay::RecordingsSetup hands_;
  const ge::replay::RecordingStory* story(const ge::replay::RecordingFacts& facts);
  ge::replay::RecordingStory told_;
  ge::replay::RecordingMarks marks_;
  // The names the player goes by: `name`'s and `demo_my_names`', as last read from them.
  void read_names();
  ge::replay::MyMatches mine_;
  std::string my_names_, named_;  // the setting; what `mine_` was read from
  ge::console::Console* con_ = nullptr;
  void read_packed();
  void drop_packed();
  void show_packed();
  bool packed(const std::string& path) const;
  // A packed one written out for a copy to share: asked on a thread of the page's, its bytes read
  // by the next `frame`, for the packs may be another game's by then.
  bool write_packed(const std::string& path, const std::string& target, std::string& why);
  struct Wanted {
    std::string path;
    std::promise<std::vector<uint8_t>> bytes;  // none: it is no longer there
  };
  std::mutex wanted_use_;
  std::vector<std::shared_ptr<Wanted>> wanted_;

  menu::GameMenu* menu_ = nullptr;
  std::string index_, shown_;                // the index's folder; the game and install listed
  std::shared_ptr<const GameAdapter> game_;  // a copy: the window switches its own
  const ge::vfs::SearchPath* files_ = nullptr;
  bool playing_ = false;
  std::shared_ptr<Packed> packed_;
  ge::replay::LibrarySettings settings_;
  ge::replay::RecordingLibrary library_;  // its threads end before what they read
  ge::replay::NetRecordings net_;         // last: it tells the library
};

}  // namespace shooters_edge::client
