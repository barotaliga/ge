// WHAT HAPPENS IN A RECORDING (menu/demos_story.hpp), read off all of it beside the menu:
// - the shooter's highlights (demo_highlights.hpp): multi-kills, long shots, air kills, streaks;
// - POWER RUNS: a player's quad (each game's own, `ClientModule::demo_power`) with two kills or
//   more in it, from when he took it;
// - LEAD CHANGES: the side or the player in front passed by another who is still in front
//   `kLeadHeldS` later, so a lead swapped back and forth over one kill is one change at most;
// - the players it can be watched through (a recording of every player; one player's own has none).
//
// `DemoStories` reads one at a time on a thread that gives way to the game: the last asked for is
// the next read, and one no longer wanted is given up part way. The last `kKept` stay known.
//
//   DemoStories stories;
//   stories.show_game(adapter, files);                   // at the start and after every switch
//   const menu::DemosStory& s = stories.of(path, packed);  // asked each frame it is shown
//
// ge:summary A recording read for its moments, power runs, lead changes and players, off-thread
// ge:keywords demo-story read_demo_story demo_stories quad-run lead-change moments highlights
// ge:keywords jump-to-moment players eyes background thread
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_story_test.cpp
#pragma once

#include <condition_variable>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "core/side_work.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/menu/demos_story.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

struct GameAdapter;

inline constexpr double kLeadHeldS = 10;  // a new lead held this long is a change, s
inline constexpr int kRunKills = 2;       // a power run's kills, at least
inline constexpr int kMostMoments = 60;   // the best so many are kept

// `opened` read to its end. False with the reason when a frame does not read, and with none when
// `job` was given up.
bool read_demo_story(const Demo& opened, menu::DemosStory& out, std::string& error,
                     const ge::core::SideJob* job = nullptr);

class DemoStories {
 public:
  static constexpr size_t kKept = 16;
  DemoStories() = default;
  ~DemoStories() { stop(); }
  DemoStories(const DemoStories&) = delete;
  DemoStories& operator=(const DemoStories&) = delete;

  // The game whose recordings are asked for; `files`, its packs, must outlive this.
  void show_game(const GameAdapter& game, const ge::vfs::SearchPath& files);
  // The story of the recording at `path` (`packed`: inside the game's packs), being read when it
  // is not known yet. The answer stands until the next call.
  const menu::DemosStory& of(const std::string& path, bool packed);
  // `of`'s, read before it returns (a lab's picture).
  const menu::DemosStory& now(const std::string& path, bool packed);
  void stop();

 private:
  struct Known {
    std::string path;
    menu::DemosStory story;
  };
  struct Ask {
    std::string path;
    std::vector<uint8_t> bytes;  // of a packed one; else read by the thread
    std::shared_ptr<const GameAdapter> game;
    std::shared_ptr<ge::core::SideJob> job;
  };
  void work();
  bool take(const std::string& path);
  static menu::DemosStory read(Ask ask);

  std::shared_ptr<const GameAdapter> game_;
  const ge::vfs::SearchPath* files_ = nullptr;
  std::list<Known> known_;  // the last used first
  menu::DemosStory reading_;

  std::mutex mu_;
  std::condition_variable wake_, done_;
  std::thread thread_;
  std::unique_ptr<Ask> next_;                   // under `mu_`
  std::unique_ptr<Known> made_;                 // under `mu_`
  std::shared_ptr<ge::core::SideJob> at_work_;  // under `mu_`
  bool end_ = false;                            // under `mu_`
  std::string asked_;                           // the one waited for
};

}  // namespace shooters_edge::client
