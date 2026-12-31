// The window's own listen server as one game's network row gives it (`NetModule::listen`,
// net/net_module.hpp): the server game its matches run on, the coop door,
// filled into the listen server's options (client/listen/listen.hpp), and the administrator's words
// in the window's console. The window, the hub's page play and the web viewer take the home game's
// (`home_listen`), the window the game it plays
// (`played_listen`), so none of them names a game's server.
//
// ge:summary A game row's listen server: its options filled in, and the home game's taken
// ge:keywords module-listen listen-server listen-options home-listen net-module module-table
// ge:keywords played-listen played-game
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <string_view>

namespace ge::console {
class Console;
}  // namespace ge::console

namespace shooters_edge::client {
struct Listen;
struct ListenOptions;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

struct Remote;

struct ModuleListen {
  // `out` filled with its listen server's options. Null: the game hosts no listen server of ours.
  void (*options)(client::ListenOptions& out) = nullptr;
  // The administrator's words in the window's console for the match it hosts and the server it
  // joins (`users`, `status`, `kick`, `rcon`...). Null: none.
  void (*commands)(ge::console::Console& con, client::Listen& l, Remote& r) = nullptr;
  // Whether its lobby seats the window's own player (his `ready` counts, the match waits for him).
  // One that seats only those who joined over the network starts its match without him.
  bool seats_host = false;
};

// The listen server's options of the home game (the first SE_GAMES names); the defaults when it
// has none.
void home_listen(client::ListenOptions& out);
// The game parts of the listen server's options (its server game, its coop door)
// set to the window's played game's (`window_module`), the home game's while that game hosts none;
// the rest of `out` (the window's own settings) kept. Called at the start and at each game switch.
void played_listen(const Remote& r, client::ListenOptions& out);
// The listen server's options of game `id`'s row ("q2"); the defaults when it hosts none.
client::ListenOptions game_listen_options(std::string_view id);
// The home game's administrator's words added to the window's console (none when it has none).
void home_listen_commands(ge::console::Console& con, client::Listen& l, Remote& r);

}  // namespace shooters_edge::net
