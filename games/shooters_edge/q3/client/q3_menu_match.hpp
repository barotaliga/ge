// A MATCH A MOD'S OWN MENUS START, ON THE GAME'S SERVER: a Quake III Arena menu module starts a
// match as the game's own menus do, by setting the rules (`g_gametype 6`, `capturelimit 8`) and
// running `map <name>` and then the bots' `addbot` lines, all on one console that the game's
// server shares. The window's matches are played on the game's own server program
// (host_dedicated.hpp), so the lines are carried over to it:
//
//   wait ; wait ; map mpteam1          ->  hostdedicated mpteam1 g_gametype 6 capturelimit 8
//   addbot Gaunt 3 Blue                ->  hostline addbot Gaunt 3 Blue
//
// - **The rules** handed with the map are the settings the menus wrote that a server reads: the
//   game's rules (`g_`), the bots' (`bot_`), the server's (`sv_`) and the match's limits
//   (`fraglimit`, `timelimit`, `capturelimit`), each with its value at the time of the map.
// - **The server's own words** after the map (`addbot`, `kick`) go to the server's console.
// - `wait` is dropped; every other line is the window's, as typed.
//
// ge:summary A mod's own menus' match started on the game's server: map, rules and bots handed over
// ge:keywords q3 hosted-menus start-server hostdedicated hostline addbot g_gametype mod-menu
// ge:keywords team-arena create-server match-rules
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_menu_match_test.cpp
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace shooters_edge::client {

// Whether a setting of this name is one the server reads (a rule, a limit, the bots').
bool q3_menu_rule_name(std::string_view name);

// The console text `text` (lines and `;`-joined commands) the menus ran, with a map started on the
// game's server: `rules` the settings handed with it (name and value, in order) and the server's
// own words after it run on its console. Text that starts no map comes back as it was.
std::string q3_menu_match_text(std::string_view text,
                               const std::vector<std::pair<std::string, std::string>>& rules);

}  // namespace shooters_edge::client
