// THE HOST PAGE'S DEDICATED SERVER (docs/servers.md § The shape; engine/server/spawn.hpp): NEW
// GAME with SERVER set to DEDICATED starts the game's own server program (`sesv`, beside the
// window) as a process of its own instead of hosting in the window, hands it the page's rules as
// a cfg, and joins it. The record in the game's state folder (`<prefs>/cli`, the player CLI's too,
// so `secli host list` sees it) lets the CLI find it again and stop it.
//
// WHAT THE WINDOW STARTED, IT STOPS (`stop_window_servers`): a server this window started (the
// program, or its own in-process one, host_local.hpp) is stopped when the window switches games
// and when it quits, so the next game finds its port free. A server the CLI or another window
// started is never this window's to stop.
//
// THE PORT is the loaded game's own (`DedicatedHost::port` 0, the window's `game_port`): 27500 for
// Quake (its server speaks QuakeWorld's protocol), 27910 for Quake II, 27960 for Quake III Arena.
// A port something else on this machine holds is passed over for the next free one (`free_port`,
// up to `kPortTries`), said to the player. A single-player arena listens on 127.0.0.1 alone: only
// the window joins it, so nothing is opened to the network.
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
// ge:keywords command-line spmap startup held-line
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
  // The port its servers listen on; 0: the loaded game's (`game_port`, filled by `now`), else
  // 27500.
  int port = 0;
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
  // The game's own port for its id (0: none known), read by `now` when `port` is 0.
  std::function<int(std::string_view id)> game_port{};
  // The window's: fills `root`, `base_game`, `mod` and `only` from the game loaded when a command
  // runs, since the window switches games without starting again; empty, the fields above stand.
  std::function<void(DedicatedHost&)> now{};
  // The window's: a match's BOTS (`cl_bots`) handed to `sebot` (client/listen/bot_children.hpp),
  // that many bots joining `server` once the window has joined it. The server seats none (Quake III
  // Arena's page asks for its own bots by name, as rules). Unset, the count is dropped.
  std::function<void(const std::string& server, int bots)> sebot_bots{};
  // The window's: its classic remix as the server's settings, set on each match it starts before
  // the rules asked, which win: a game whose matches are its own server's (`only`) takes
  // client/remix/remix.hpp's `own_server_remix` (`sv_wear`, `sv_physics`, `sv_body`), another
  // client/remix/remix_dedicated.hpp's `hosted_remix` (the cr_ settings and the installs), nothing
  // while its remix is off. Unset, none.
  std::function<std::vector<std::pair<std::string, std::string>>()> remix{};
  // The window's: whether it is joined to `address` ("127.0.0.1:<port>"). A server it is joined to
  // takes it along to the map it changes to; joining again in the middle of that loses the way.
  std::function<bool(const std::string& address)> joined{};
};

// What starting a server for `map` with the page's `settings` asks: `sv_hostname` and
// `sv_password` as its flags (the password kept out of the cfg file), `cl_bots` left to the
// window's `sebot`, the rest as cfg lines.
ge::server::SpawnAsk dedicated_ask(
    const DedicatedHost& host, const std::string& map,
    const std::vector<std::pair<std::string, std::string>>& settings);

// `hostdedicated`, `stopdedicated` and `hostline` on the window's console (`host` copied into
// them). A server started or found running is joined with `connect` on this machine's port.
void add_dedicated_commands(ge::console::Console& console, const DedicatedHost& host);

// The ports tried from the game's own when it is taken: that one and the next nine.
constexpr int kPortTries = 10;

// The first port from `first` (one of `tries`) that a UDP socket opens on at `ip` ("" every
// interface), or 0 when none does: what a server started here will be able to listen on.
int free_port(int first, const std::string& ip = "", int tries = kPortTries);

// The servers this window started told what `rules` (the window's remix, `DedicatedHost::remix`)
// now says otherwise than when they were last told, so a cr_ setting changed in the window reaches
// the match it hosts. How many lines were sent.
int window_servers_told(const std::vector<std::pair<std::string, std::string>>& rules);

// Whether this window started a server program that has not been stopped.
bool window_servers_run();

// Every server this window started stopped (its in-process one and the programs it spawned, never
// one started by the CLI or another window), so their ports are free; false when none ran. Run
// when the window switches games and when it quits.
bool stop_window_servers();

// THE COMMAND LINE'S MATCH. The configs and the command line run before the window can host
// (`+spmap q3dm1`, the word a game's own `spmap` inserts), so `hostdedicated` and `hostspmap` are
// words from the start that keep what they are asked; once the window hosts, the kept lines run in
// their order.
struct HeldHosts {
  std::vector<std::string> lines;  // each as asked: the word and its arguments
};

// `hostdedicated` and `hostspmap` on `console` keeping their lines in `held` (which outlives them)
// until add_window_dedicated's take their place.
void hold_host_words(ge::console::Console& console, HeldHosts& held);

// The kept lines run, now that the words host; whether there were any. In a window that hosts
// nothing (no prefs folder) the keeping words go away, and each line is said to be unknown.
bool run_held_hosts(ge::console::Console& console, HeldHosts& held);

// The window's: `sesv` beside it, the state and logs under the player's `prefs` folder
// (`<prefs>/cli`, `<prefs>/logs`), and the install `*root` and the game `*game` read each time a
// command runs (`+set fs_basegame q2` for Quake II), so a game switched to hosts its own matches;
// the mod's folder `*folder` too when it is not the game's base one (`--mod=missionpack`); nothing
// when there is no prefs folder. The pointers outlive the console's commands.
// `own_server` names a game's server game for those whose matches are their server's alone
// (DedicatedHost::own_server): their matches are played inside the window. `game_port` names each
// game's own port (DedicatedHost::game_port).
void add_window_dedicated(
    ge::console::Console& console, const std::string& prefs, const std::string* root,
    const profiles::GameProfile* const* game, const std::string* folder,
    std::function<const ge::server::ServerGame*(std::string_view id)> own_server = {},
    std::function<int(std::string_view id)> game_port = {},
    std::function<void(const std::string& server, int bots)> sebot_bots = {},
    std::function<std::vector<std::pair<std::string, std::string>>()> remix = {},
    std::function<bool(const std::string& address)> joined = {});

}  // namespace shooters_edge::client
