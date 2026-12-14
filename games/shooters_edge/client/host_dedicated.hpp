// THE HOST PAGE'S DEDICATED SERVER (docs/servers.md § The shape; engine/server/spawn.hpp): NEW
// GAME with SERVER set to DEDICATED starts the game's own server program (`sesv`, beside the
// window) as a process of its own instead of hosting in the window, hands it the page's rules as
// a cfg, and joins it. It keeps running when the window quits; the record in the game's state
// folder (`<prefs>/cli`, the player CLI's too, so `secli host list` sees it) lets the next window,
// or the CLI, find it again and stop it.
//
//   hostdedicated <map> [<setting> <value>]...  started (or, already running, joined) and joined
//   stopdedicated                                the one this machine started on the port, stopped
//   hostspmap <map> [<setting> <value>]...      a single-player arena (`spmap`) on a fresh server
//                                                (one running is stopped first), in a game whose
//                                                matches are its own server's alone
//   hostline <line>                              a line run on that one's console
//
// The words printed are a player's: what happened and what to do, never a command's syntax.
//
// ge:summary The host page's dedicated server: sesv started with the page's rules, joined, stopped
// ge:keywords hostdedicated stopdedicated host-page dedicated-server spawn sesv new-game join
// ge:keywords state-folder prefs-cli hostline hostspmap single-player-arena
// ge:skill net ui
// ge:test tests/shooters_edge_host_dedicated_test.cpp
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "server/server.hpp"
#include "server/spawn.hpp"

namespace shooters_edge::profiles {
struct GameProfile;
}

namespace shooters_edge::client {

struct DedicatedHost {
  std::string program;  // the server program's path (sesv beside the window)
  std::string root;     // the install folder the server reads (its --root)
  std::string state;    // where its record goes (`<prefs>/cli`)
  std::string logs;     // where its log goes (`<prefs>/logs`)
  // The game the server plays when it is not the server's default (Quake's): its id, passed as
  // `+set fs_basegame <id>`; "" the default.
  std::string_view base_game;
  int port = 27500;
  // The mod's folder the window plays over the game's base folder (Team Arena's `missionpack`),
  // passed as `--mod=<folder>`, so the server plays the same files; "" the base game.
  std::string mod{};
  // The game's matches are its own server's alone (profiles::GameProfile's `module_rules`): the
  // window cannot host one itself, so a missing server program is said and nothing is started.
  bool only = false;
  // A game whose matches are its own server's (`only`) plays them on that server inside the window
  // (host_local.hpp) when the window can name it: the loaded game's id to its server game (null:
  // none in this build). Unset, such a game's server is the program beside the window.
  std::function<const ge::server::ServerGame*(std::string_view id)> own_server{};
  std::string game_id{};  // the loaded game's id (filled by `now`)
  // The window's: fills `root`, `base_game`, `mod` and `only` from the game loaded when a command
  // runs, since the window switches games without starting again; empty, the fields above stand.
  std::function<void(DedicatedHost&)> now{};
};

// What starting a server for `map` with the page's `settings` asks: `sv_hostname`, `sv_password`
// and `sv_bots` as its flags (the password kept out of the cfg file), the rest as cfg lines.
ge::server::SpawnAsk dedicated_ask(
    const DedicatedHost& host, const std::string& map,
    const std::vector<std::pair<std::string, std::string>>& settings);

// `hostdedicated`, `stopdedicated` and `hostline` on the window's console (`host` copied into
// them). A server started or found running is joined with `connect` on this machine's port.
void add_dedicated_commands(ge::console::Console& console, const DedicatedHost& host);

// The window's: `sesv` beside it, the state and logs under the player's `prefs` folder
// (`<prefs>/cli`, `<prefs>/logs`), and the install `*root` and the game `*game` read each time a
// command runs (`+set fs_basegame q2` for Quake II), so a game switched to hosts its own matches;
// the mod's folder `*folder` too when it is not the game's base one (`--mod=missionpack`); nothing
// when there is no prefs folder. The pointers outlive the console's commands.
// `own_server` names a game's server game for those whose matches are their server's alone
// (DedicatedHost::own_server): their matches are played inside the window.
void add_window_dedicated(
    ge::console::Console& console, const std::string& prefs, const std::string* root,
    const profiles::GameProfile* const* game, const std::string* folder,
    std::function<const ge::server::ServerGame*(std::string_view id)> own_server = {});

}  // namespace shooters_edge::client
