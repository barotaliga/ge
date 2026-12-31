// THE HUB'S UPSCALING (docs/hub.md § Upscaled graphics): classic enhance run for every game the hub
// shows, from the moment it starts, into the cache the game itself keeps on this machine. What the
// game made is found made, what the hub makes the game finds, and a run cut off goes on where it
// stopped.
//
// The order: every game's letters and pictures first (the pages are written with them); then what a
// visitor looks at, its walls and right after them its figures, the last one asked about before the
// others; then every game's other walls and figures. One run at a time, on a thread that gives way
// to the hub's own. Each says what it does through `core::Busy`, by its game's name, which the
// pages show.
//
//   Enhancer e;                                  // the player's own cache
//   e.want("q2", "Quake II", install);           // once a game, as the hub starts
//   e.sooner("q2", folders);                     // a visitor opened a map: all of its own first
//   while (e.making("q2")) ...                   // more is still to come
//
// With `fs_enhance_auto 0` in the player's settings, or in a build without classic enhance, nothing
// is made: what the cache holds is still handed over.
//
// ge:summary Runs classic enhance for every game a hub shows: letters first, then what is looked at
// ge:keywords hub enhancer upscale background queue letters-first sooner map-first enhance-job busy
// ge:keywords fs_enhance_auto hub_enhancer classicenhance
// ge:skill net classicenhance
// ge:test tests/shooters_edge_hub_enhancer_test.cpp
#pragma once

#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <string_view>

namespace ge::classicenhance {
struct RunOptions;
}

namespace shooters_edge::hub {

class Enhancer {
 public:
  // `root`: the cache's (the player's own when empty). `how`: classic enhance's options, copied
  // (null: the game's own, so what one makes the other finds).
  explicit Enhancer(std::filesystem::path root = {},
                    const ge::classicenhance::RunOptions* how = nullptr);
  ~Enhancer();  // the run going on is stopped, to be taken up by the next
  Enhancer(const Enhancer&) = delete;
  Enhancer& operator=(const Enhancer&) = delete;

  // Has everything the pages and the picture draw of `game` made, from its install; once a game.
  void want(const std::string& game, const std::string& name, const std::string& install);
  // What is in these folders of `game`'s cache ("textures/<name>", "skins/<name>", "models/<name>",
  // each name by cache.hpp's `safe_name`) before the rest. A run of something else gives way when
  // one of them is news.
  void sooner(const std::string& game, const std::set<std::string>& folders);

  bool making_pictures(std::string_view game) const;  // its letters and pictures are still to come
  bool making(std::string_view game) const;           // something of it is

 private:
  struct State;
  std::unique_ptr<State> s_;
};

// The hub's own, made at the first call.
Enhancer& hub_enhancer();

// Has `game`, served from the hub's `content` folder, enhanced by it, unless the player's settings
// say that no game is to be by itself.
void enhance_shown(std::string_view content, std::string_view game);

}  // namespace shooters_edge::hub
