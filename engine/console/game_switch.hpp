// THE SWITCH BETWEEN GAMES ONE PROGRAM LOADS (docs/console.md § Switching games): a program that
// plays several games keeps each loaded game's own settings in a layer of their own (LAYERS,
// cvar.hpp), takes that layer away when another game loads and puts the new game's in its place.
//
//   - The program's own layers are its business (the engine's, a genre's, the program's shell);
//     the game's sits on top, named `game:` and the game's id (`layer_for_game`), and only a layer
//     so named is a game's (`names_a_game`).
//   - The game's SCOPE (SCOPES, cvar.hpp), the word a player types before a colon to give that game
//     its own value of a common setting, is its base folder's name in lower case, or its id when it
//     has none (`scope_for_game`). It is set before anything of the game registers.
//   - Settings every game of the program shares go into a lower layer the first time any game
//     loads (found missing by one probe name) and stay across switches.
//   - A game module's state that must outlive a switch (a log file, a wrapped sink) is a
//     `KeptGameState`, kept by game id; every game's but the loaded one's is rested when a game
//     loads, and the loaded game's registration takes its own up again.
//   - `switch_to` drops the game layer there is and adds the new game's, and says how many settings
//     and names moved; `read_in_series` reads a config with the game's layer out of the way, so the
//     config is read in the meanings the series shares, then puts back the values that were the
//     game's own.
//
// The program hands over what is its own (`GameSwitchCalls`): its shared settings, the program
// values that only some game sets (reset on every load), the game module's registration, and what
// follows it. The switch itself stays silent in the console.
//
// ge:summary Switching games in one program: the game's layer and scope, the shared settings once,
// ge:summary kept module state, the switch's count, a config read in the series' meanings
// ge:keywords console cvar game-layer switch-game scope shared-settings kept-state module-state
// ge:keywords series config read-in-series drop-layer rest
// ge:skill console
// ge:test tests/console_game_switch_test.cpp
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "console/cvar.hpp"

namespace ge::console {

inline constexpr std::string_view kGameLayerWord = "game:";

// The game layer of the game `id` ("game:" and the id), and whether `layer` is a game's.
std::string layer_for_game(std::string_view id);
bool names_a_game(std::string_view layer);
// The game's scope: `base_folder` in lower case, or `id` in lower case when the game has none.
std::string scope_for_game(std::string_view base_folder, std::string_view id);

// What a game module keeps across switches; rested while another game is loaded.
class KeptGameState {
 public:
  virtual ~KeptGameState() = default;
  virtual void rest() {}
};

struct GameSwitchCalls {
  std::string shared_layer;  // where the settings every game shares go
  std::string shared_probe;  // one of them: missing means none are in yet
  std::function<void(Cvars&)> add_shared;
  // The program's values only some game sets, back to "no game sets this"; its game screens,
  // rules view and key names cleared.
  std::function<void()> reset_program;
  std::function<void(Cvars&, std::string_view id)> register_game;  // the game module's own
  std::function<void(std::string_view id)> after;                  // e.g. its pictures' reader
};

class GameSwitch {
 public:
  GameSwitch(Cvars& cvars, GameSwitchCalls calls);

  // The game `id` (scope `scope`) added on top of what is there.
  void add_game(std::string_view id, std::string_view scope);
  // The loaded game's layer dropped and `id`'s added; how many settings and names it touched.
  int switch_to(std::string_view id, std::string_view scope);
  // `reading` run with the game's layer away, then the game back with the values that were its own
  // restored as local changes. With no game loaded, `reading` alone.
  void read_in_series(const std::function<void()>& reading);

  // The loaded game's layer, "" before any game.
  const std::string& layer_in_use() const { return layer_; }
  const std::string& game_id() const { return id_; }

  // The kept state of `id`, null when it has none yet; `keep` stores it (the module's registration
  // does, the first time its game loads).
  KeptGameState* kept(std::string_view id);
  void keep(std::string_view id, std::unique_ptr<KeptGameState> state);

 private:
  int live_count() const;
  void rest_others();

  Cvars& cvars_;
  GameSwitchCalls calls_;
  std::string layer_, id_, scope_;
  std::map<std::string, std::unique_ptr<KeptGameState>, std::less<>> shelf_;
};

}  // namespace ge::console
