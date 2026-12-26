// WHAT THE STAGING LAB (`se-stage`) ASKS OF A GAME: the few things a served level's picture needs
// that no client can ask for by a command: a player stood exactly somewhere, a body set on fire,
// the things near a spot used or broken. Everything else the lab does through what every game
// already has (its row of `NetModule`: the server, the join, the recording).
//
// EACH GAME'S ANSWERS are one file in its own module's labs (`<id>/labs/stage_hooks_<id>.cpp`),
// registered as it loads, so a build without the game has no row and the lab names the games it
// has. A game to come adds that one file: its numbers, its names and four short functions.
//
// Every `state` is the game's own on its server (`ge::server::Server::state`); places are map
// units, angles degrees, a slot the server's.
//
// ge:summary The hooks a game's module answers for se-stage: place, burn, use, break, arm, fixture
// ge:keywords lab se-stage stage-hooks staging place-player set-on-fire use-things break-things
// ge:keywords stage_hooks stage_games add_stage_game porting-a-game
// ge:skill labs shooter
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "shooter/vec.hpp"

namespace shooters_edge::net {
struct Remote;
}  // namespace shooters_edge::net

namespace shooters_edge::client {
struct DemoState;
}  // namespace shooters_edge::client

namespace shooters_edge::labs {

// One thing near a spot that was used or broken.
struct StageTouched {
  std::string what;  // its class, as the map names it
  ge::shooter::Vec3f at;
};

struct StageHooks {
  std::string_view id;  // the game's module ("q1")
  float eye = 22;       // units from a standing player's origin up to his eyes
  // The lines a player types (with cheats on) to hold weapon `key`, its rounds with it. The lab
  // then presses the key.
  std::vector<std::string> (*arm)(int key) = nullptr;
  // The player stood at `origin` looking `yaw`, `pitch` (down positive), at rest and killing no
  // one there.
  void (*place)(void* state, int slot, ge::shooter::Vec3f origin, float yaw, float pitch) = nullptr;
  // His body burns for the next tenth of a second: the look alone, no harm. Asked ten times a
  // second for as long as he is to burn.
  void (*burn)(void* state, int slot) = nullptr;
  // Everything within `radius` of `at` that is neither a player nor a monster: used as a player
  // pressing it would (`breaks` false), or broken as enough harm would. What was reached is
  // added to `out`.
  void (*near)(void* state, int slot, ge::shooter::Vec3f at, float radius, bool breaks,
               std::vector<StageTouched>& out) = nullptr;
  // The server's settings under which its breakable things exist ("name value;name value"), set
  // when something is to be broken; "" always.
  std::string_view break_server = "";
  // A line said hangs no sign: the game shows one while a player types instead.
  bool sign_typed = false;
  // Typed by the camera's player when he can be hurt, so he lives through a hit or two.
  const char* armour = nullptr;
  // s between two lines a player types: a server that drops the lines of one who types faster.
  double word_gap = 0;
  // Asked of the camera's client as it joins: its recording keeps what only our own client draws
  // (null: the game's recordings keep everything).
  void (*keep_all)(shooters_edge::net::Remote& camera) = nullptr;
  // How many bodies the camera's client sees burning in this frame, in a game that sends no
  // `ge_burning` for it (null: it does).
  int (*alight)(const shooters_edge::client::DemoState& seen) = nullptr;
  // A small level of our own written as an install under `root`, for a run with no paks: a hall
  // with a door or a button and, where the game has such a thing, something that breaks.
  // Its map's name; "" with the reason in `error`.
  std::string (*fixture)(const std::filesystem::path& root, std::string& error) = nullptr;
  // Where a body stands in it, and whether it holds something that breaks.
  ge::shooter::Vec3f stand{120, 200, 24};
  bool fixture_breaks = true;
};

// A module's row (a static of its file: `const bool kAdded = add_stage_game(kRow);`).
bool add_stage_game(const StageHooks& row);
// The game's row, or null when this build has none for it.
const StageHooks* stage_hooks(std::string_view id);
// The games with a row, by id in order.
std::vector<std::string> stage_games();

// Whether a thing's box `lo`..`hi` is within `radius` of `at`.
bool stage_within(ge::shooter::Vec3f at, float radius, ge::shooter::Vec3f lo,
                  ge::shooter::Vec3f hi);

// THE FIXTURES' HALL for a game of brush maps: two rooms and a doorway between them, written as
// `<base>/maps/stage.bsp` of `family`. `things` are three brush entities' keys: the slab that
// closes the doorway, the plate on the west wall, the crate on the floor. The map's name, "" with
// the reason in `error`.
using StageKeys = std::vector<std::pair<std::string, std::string>>;
std::string stage_hall(const std::filesystem::path& base, ge::brush::Family family,
                       const std::vector<StageKeys>& things, std::string& error);

}  // namespace shooters_edge::labs
