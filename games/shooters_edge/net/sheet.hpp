// OUR SERVERS' SETTINGS SHEET (engine/server/sheet.hpp): the rows a player on one may read and
// change, read from the game's rules and votes. Every game's server of ours builds its sheet here;
// a game adds its own rows after (Quake's each player's aids, games/q1/net/qw_sheet.hpp) and sends
// it its own way.
//
// THE ROWS: the map (a vote: `vote map <name>`), then the rules a vote may change here (the
// vote's lists and the game's check say which: engine/server/vote.hpp), each on its page: the
// match's (`deathmatch`, `teamplay`, `fraglimit`, `timelimit`, overtime, midair) on the first,
// the player aids on PLAYER HELP (the rocket jump helpers and the aim help's leeway), the move's
// settings on MOVEMENT, the rest on RULES. A rule the server is started with (its endpoint's) is
// never offered; the first page's rules are shown even when the lists keep them from a vote, so
// the match's limits are always on view. The values are the server's now: what a vote made, else
// what the rules run with.
//
// ge:summary Our servers' settings sheet rows (every game's): the map, the rules, their pages
// ge:keywords server-settings settings-sheet votable player-help rules_sheet_rows rules_sheet_group
// ge:skill net shooter
// ge:test tests/shooters_edge_sheet_test.cpp
#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>

#include "server/server.hpp"
#include "server/sheet.hpp"

namespace shooters_edge::net {

// The page the player aids are on.
inline constexpr std::string_view kSheetHelp = "Player help";

// What the rows are read from: the game's rules, each one's value now and whether the server is
// started with it, the vote's lists and the map.
struct RulesSheetFacts {
  std::span<const ge::server::GameRule> rules;
  std::function<std::string(std::string_view name)> value;
  std::function<bool(std::string_view name)> fixed;  // set when the server starts
  const ge::server::VoteSettings* vote = nullptr;
  std::string map;
  std::string ruleset;  // sv_ruleset: the ruleset a player keeps to ("" any), a fixed row
};

// The page a rule is on: "" the first, else its words ("Player help", "Movement", "Rules").
std::string rules_sheet_group(std::string_view name);
// The sheet's rows (the map, the ruleset, the rules) into `out`, a new revision.
void rules_sheet_rows(const RulesSheetFacts& facts, ge::server::SettingsSheet& out);

}  // namespace shooters_edge::net
