// CLASSIC REMIX ON A DEDICATED SERVER (`sesv`, M18u13c): the same cr_ settings the window's own
// match plays (client/remix/remix.hpp), set as the server's rules (server.cfg, `+set cr_items q2`,
// `--cr_items=q2`), and the settings that say which game is served and where each game is
// installed, as the window has them (`fs_basegame`, `fs_basedir_<id>`: installs.hpp). The served
// game's install is the server's `--root` (or its `fs_basedir_<id>` on the command line); the
// other game's `fs_basedir_<id>` is the remix's.
//
// - **The rules** (`remix_rules`): every cr_ setting a server takes, with the window's words and
//   defaults (`bind_remix`), but `cr_menu`, which is the player's own; then `fs_basegame` and
//   each `fs_basedir_<id>`.
// - **The settings** (`remix_of_rules`): the rules as set, read into the window's `RemixSettings`.
// - **Opened** (`open_server_remix`): the other game, the first whose `fs_basedir_<id>` is set,
//   checked as the window checks two installs (both full games), its files opened under the
//   played game's and the parts worn (`remix_dress`): the same `RemixFiles` the window's
//   match plays from. The server then reads a map through it (`load_remixed_map`), sets the worn
//   lines on its rules (`server_remix_lines`) and tells every client in its server info
//   (`remix_info_lines`), so our client joining reads the remix back (`remix_told`).
//
// ge:summary Classic remix on a dedicated server: the cr_ rules, the games' installs, the remix
// ge:keywords remix dedicated-server sesv fs_basedir fs_basegame remix_rules remix_of_rules
// ge:keywords hosted_remix window-hosts
// ge:keywords open_server_remix server_remix_lines other-install remix_install cr_bots
// ge:skill shooter enhance
// ge:test tests/shooters_edge_remix_dedicated_test.cpp
#pragma once

#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/cvar.hpp"
#include "server/server.hpp"
#include "shooters_edge/client/remix/remix.hpp"

namespace shooters_edge::client {

// Every cr_ setting a dedicated server takes as its rules, then `fs_basegame` and the installs.
std::span<const ge::server::GameRule> remix_rules();

// The window's own classic remix as the rules of a server it starts: every cr_ setting of
// `remix_rules` as `window` holds it, then the install of each other game of `games` (`played`'s
// is the server's root). A server of a game whose matches are its own server's is given
// remix.hpp's `own_server_remix` instead.
std::vector<std::pair<std::string, std::string>> hosted_remix(const ge::console::Cvars& window,
                                                              std::string_view played,
                                                              std::span<const KnownGame> games);

// Whether `rule` is one of `remix_rules`' (the server reads it, the mod never sees it).
bool is_remix_rule(std::string_view rule);

// The remix the server's rules as set ask for (an unset rule at the window's default).
RemixSettings remix_of_rules(const std::map<std::string, std::string>& rules);

// The remix the server's rules ask for, opened into `r` for `played` (a content profile's id) at
// the server's install `root`, its game folder `game`; `mod_rules`: a mod's own program plays.
// The console's line about it, "" when cr_enabled is off. Off when the rules or the installs do
// not allow it, the line saying why in the game's words.
std::string open_server_remix(RemixFiles& r, const std::map<std::string, std::string>& rules,
                              std::string_view played, const std::string& root,
                              const std::string& game, bool mod_rules);

// THE CR_ RULES OF A SERVER THAT RUNS. Every map starts with the rules as they stand
// (`remix_map_starts`); one changed during a map applies at once as far as the window's own match
// would take it (client/remix/remix_live.hpp), the rest said to wait (`remix_rules_moved`).
struct RunningRemix {
  std::string played, root, game;  // as `open_server_remix` takes them
  bool mod_rules = false;
  std::map<std::string, std::string> opened;  // the rules the files were last opened by
  RemixSettings taken, seen;                  // as the map played started, and as last looked at
  bool installs_said = false;                 // the console was told an install moved
  std::vector<std::string> on;                // the remix's lines the running rules hold
  std::map<std::string, std::string> before;  // what the settings those lines set had been
  bool began = false;                         // a map was read: `cr_bots` stays what it was then,
  std::string bots;                           // the guests' seats being made as the server starts
};

// A map is about to be read with the server's `rules`: the remix opened again when they moved
// since it last was. The console's line, "" when nothing moved.
std::string remix_map_starts(RemixFiles& r, RunningRemix& s,
                             const std::map<std::string, std::string>& rules);

// The lines that bring rules that hold `s.on` to the remix as it is now (a game whose rules live
// through its maps), and `s.on` with them. `cvars`: the running rules' settings; a setting one of
// the server's own `rules` names is left alone.
std::vector<std::string> remix_lines_now(const RemixFiles& r, RunningRemix& s,
                                         const std::map<std::string, std::string>& rules,
                                         const ge::console::Cvars& cvars);

// The server's `rules` moved while a map is played: what applies at once dressed, the lines for the
// running rules returned; `said` takes the console's lines (why it stays off, what waits).
std::vector<std::string> remix_rules_moved(RemixFiles& r, RunningRemix& s,
                                           const std::map<std::string, std::string>& rules,
                                           const ge::console::Cvars& cvars,
                                           std::vector<std::string>& said);

// The install of the game `id` the server's rules name (its `fs_basedir_<id>`, `~` and a
// relative folder resolved from the folder the server runs in): "" when none, or `id` is "".
std::string remix_install(const std::map<std::string, std::string>& rules, std::string_view id);

// The lines a server's rules take each map while `r` is on, as the window's match takes them
// (listen.cpp): the worn arsenal and physics (left out while a mod's own rules play, but for
// `cr_over_mods`' physics), then the server info that tells the remix to every client.
std::vector<std::string> server_remix_lines(const RemixFiles& r);

}  // namespace shooters_edge::client
