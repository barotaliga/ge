// The window's own listen server as one game's network row gives it (`NetModule::listen`,
// net/net_module.hpp): the server game its matches run on, the coop door, a campaign's text save,
// filled into the listen server's options (client/listen.hpp). The window, the hub's page play
// and the web viewer take the home game's (`home_listen`), so none of them names a game's server.
//
// ge:summary A game row's listen server: its options filled in, and the home game's taken
// ge:keywords module-listen listen-server listen-options home-listen net-module module-table
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

namespace shooters_edge::client {
struct ListenOptions;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

struct ModuleListen {
  // `out` filled with its listen server's options. Null: the game hosts no listen server of ours.
  void (*options)(client::ListenOptions& out) = nullptr;
};

// The listen server's options of the home game (the first SE_GAMES names); the defaults when it
// has none.
void home_listen(client::ListenOptions& out);

}  // namespace shooters_edge::net
