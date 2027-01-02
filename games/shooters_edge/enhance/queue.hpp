// WHAT IS ENHANCED, AND IN WHICH ORDER, while a game is played: the game itself, and every other
// game it wears something of (its menu, its monsters: classic remix). One run (`EnhanceJob`) at a
// time, what is seen first made first:
//
//   1. the game's pictures (its letters, menus and status bar), when it borrows from another;
//   2. each borrowed game's pictures;
//   3. everything else of the game (its pictures too when nothing is borrowed);
//   4. of each borrowed game whose things are worn, not its pictures alone: the models and sounds.
//
// A borrowed game's walls are made once it is the one played. The rebaked light is made only when
// the picture reads it (`Wants::light`, the living light off): minutes of work a map.
//
// Everything a cache holds up to date is skipped, so each start of the game asks for all of it, and
// a program with a newer way to draw makes an older cache again by itself.
//
// What is borrowed may change at any time (`borrow`): a newly borrowed game's pictures go ahead of
// a long run, which is stopped and taken up again after them where it was.
//
// `poll`, called each frame, says what has been written since (the pictures, or something the
// world draws or sounds with), what failed, and when all is done. It never waits.
//
// ge:summary The order the played game and the ones it borrows from are enhanced in, one at a time
// ge:keywords enhance queue background-enhance borrowed remix cr_menu order pictures-first
// ge:keywords auto-enhance fs_enhance_auto stale-cache remake poll
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_queue_test.cpp
#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "shooters_edge/enhance/pipeline.hpp"
#include "shooters_edge/enhance/progress.hpp"

namespace ge::enhance {

// Another game the played one borrows from.
struct Borrowed {
  std::string install;  // its folder
  std::string name;     // the game in the player's words
  bool things = false;  // more than what is drawn on the screen: its monsters, items, sounds
  bool map = false;     // one of its maps is played: its walls and floors
  bool operator==(const Borrowed&) const = default;
};

struct Wants {
  std::string install;  // the played game's folder
  std::string name;     // the game in the player's words
  std::vector<Borrowed> borrowed;
  bool light = false;  // the rebaked light too
};

class EnhanceQueue {
 public:
  // `how`: every run's options (its stages are the queue's own).
  explicit EnhanceQueue(RunOptions how = {}) : how_(std::move(how)) {}

  // Starts over what `wants` asks for, into the cache at `root`. A run already on what comes first
  // goes on; one of something else is stopped, and the queue goes on when it has.
  void start(Wants wants, std::filesystem::path root);
  // What the played game borrows changed; nothing before a `start`.
  void borrow(std::vector<Borrowed> borrowed);

  struct News {
    std::string install;  // whose
    std::string name;
    bool pictures = false;  // its 2D pictures were written
    bool world = false;     // something the world is drawn or heard with was
    std::string error;      // why its run failed; the queue goes on with the other games
    bool done = false;      // nothing is left to do
  };
  std::optional<News> poll();

  // Whether anything asked for is still to be made: until `poll` tells the end of it, done, failed
  // or stopped.
  bool working() const { return live_; }
  // How often all asked for came to its end with something new for the world: what was read before
  // the last time is out of date.
  int rounds() const { return rounds_; }

  // The run going on or the last one; null before the first.
  const EnhanceJob* job() const { return job_.get(); }
  // The install that run is of, and its game.
  const std::string& install() const { return leg_.install; }
  const std::string& name() const { return leg_.name; }
  // The played game's folder, as last started ("" before).
  const std::string& played() const { return wants_.install; }

 private:
  struct Leg {
    std::string install, name;
    std::vector<Stage> stages;
  };
  std::optional<Leg> next() const;
  bool go_on();                 // the next leg started; false when none is left
  void give_way_to_the_next();  // the leg running stopped when another comes before it

  RunOptions how_;
  Wants wants_;
  std::filesystem::path root_;
  std::map<std::string, std::set<Stage>> made_;  // by install, this start
  std::set<std::string> failed_;
  Leg leg_;
  std::unique_ptr<EnhanceJob> job_;
  std::set<Stage> told_;      // the leg's stages `poll` has told of
  bool live_ = false;         // a leg was started and its end not taken
  bool fresh_world_ = false;  // something was made for the world since the last round
  int rounds_ = 0;
  bool stopped_ = false;  // by the queue itself, to be taken up again
};

}  // namespace ge::enhance
