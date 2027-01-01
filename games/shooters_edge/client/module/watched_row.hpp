// A GAME'S SIDE OF RECORDING THE PLAYER YOU WATCH (`controls_record` over a demo, a match watched,
// a TV stream: docs/input.md § Another player's controls). The shared half gathers what is seen of
// him (client/demos/watched_moments.hpp); the game says where a frame of its stream has him, what a
// command of its players asked for, what the keys and the mouse need to be set to for one's own
// player to do the same, and hands in its own move, which is what works out the keys of a player
// whose recording doesn't tell them. A game with no row can't be recorded so, and says it.
//
// ge:summary A game's side of recording the player watched: his moments, commands, keys and move
// ge:keywords watched-row controls_record watched-player worked-out-keys demo-player-controls
// ge:skill input shooter
// ge:test tests/shooters_edge_watched_moments_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "input/controls_watch.hpp"
#include "replay/commands.hpp"

namespace shooters_edge::client {

struct Demo;
struct LoadedMap;

// The game's own move over the map drawn. `run` takes a command as the server would have run it.
class WatchedMove {
 public:
  virtual ~WatchedMove() = default;
  virtual ge::input::FitBody run(const ge::input::FitBody& body,
                                 const ge::input::WatchedCommand& command) = 0;
  // Before the commands of a new frame: the doors and lifts where the recording has them.
  virtual void at_frame(const Demo&) {}
  // The length of the game's own step, in seconds, where it moves him by no other; 0: any.
  virtual double picture() const { return 0; }
};

struct WatchedRow {
  ge::input::WatchHands (*hands)();
  // Where the player whose eyes the frame shows stands, how, and what it tells of his buttons.
  // False: nobody's eyes (an intermission, a free flight). His name and the time are the caller's.
  bool (*moment)(const Demo& d, ge::input::Watched& w);
  // The command as keys. `chosen` is the weapon he last asked for, -1 at first.
  ge::input::WatchedCommand (*command)(const ge::replay::PlayerCommand& c,
                                       const ge::replay::CommandLayout& layout, int& chosen);
  // What the numbers of a command our server sends beside its frames mean (the server's own
  // `command_buttons` and `command_weapons`).
  ge::replay::CommandLayout (*layout)();
  // What the server adds to a command's view, degrees down and left; null where it adds nothing.
  // None: the recording leaves it out, and it is what his commands and his view differ by.
  std::optional<std::array<double, 2>> (*turned)(const Demo& d);
  // How far the player's own commands had run at the frame, in ms of their clock; -1 or null where
  // the frame does not tell.
  int64_t (*ran_to)(const Demo& d);
  // Null when the map has nothing to move over.
  std::unique_ptr<WatchedMove> (*move)(const LoadedMap& map, const Demo& d);
  // The console lines for playing the map oneself by the match's rules ("deathmatch 1; ..."). For a
  // game whose matches are its own server's alone (GameProfile's `module_rules`): the settings
  // `hostdedicated <map>` takes after the map, name and value in turn (`g_gametype "5" ...`), on
  // one line; "" for none. What is each player's own (a side, a class) is that of `Demo::track`.
  std::string (*rules)(const Demo& d);
  // What people call a thing lying on the game's maps ("Red Armor"), by its class and its spawn
  // flags; "" for none worth a name. It is how a way is asked for (client/demos/demo_controls.hpp).
  std::string (*item)(std::string_view class_name, int flags);
  int longest_ms = 0;  // the longest stretch the game moves a player in one go; 0: any
};

// The two ways of a command over `full` (what a held key asks for): kept in proportion, so a
// diagonal stays the diagonal it was. For the rows.
struct WatchedWays {
  double forward = 0, side = 0;
};
WatchedWays watched_ways(double forward, double side, double full);
// Whether `c` holds the button its layout calls `name`.
bool watched_button(const ge::replay::PlayerCommand& c, const ge::replay::CommandLayout& layout,
                    std::string_view name);

}  // namespace shooters_edge::client
