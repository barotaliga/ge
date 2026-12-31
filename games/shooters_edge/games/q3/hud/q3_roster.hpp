// QUAKE III ARENA'S MATCH AS THE MENU SEES IT: who is in the match the window has joined, by slot,
// with their side and, for a bot, its skill. The game's screen writes it as it draws each frame of
// a joined match (q3_game_screen.cpp); the in-game pages read it (q3_pages.cpp): REMOVE BOTS lists
// the bots, TEAM ORDERS the bots on the player's own side, and the in-game page dims TEAM ORDERS
// outside a team game or while the player watches.
//
// A bot is named on those pages by a LABEL: its name without colour marks or spaces (a menu line
// is one console word), and `#2`, `#3`... after it when an earlier bot has the same one, so two
// bots both called Sarge are still told apart. `q3_roster_slot` turns a label back into the slot.
//
// TEAM ORDERS speaks to the bots in team chat, in the words they listen for: `i am the leader`,
// `<who> follow me`, `<who> camp here` and the rest, `<who>` being a bot's name or Everyone. The
// flag game has orders of its own (defend the base, get the enemy flag); the team game roams.
//
// ge:summary Quake III Arena's joined match for the menus: players by slot, side, bot skill, labels
// ge:keywords q3 roster match-players remove-bots team-orders bot-label q3_roster q3_roster_bots
// ge:keywords q3_roster_slot clientkick q3_order_names q3_order_line say_team bot-orders
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_menu_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::hud {

struct Q3RosterPlayer {
  std::string name;   // as the player wrote it, colour marks and all
  int slot = 0;       // the client number the server knows the player by
  int team = 0;       // 0 free, 1 red, 2 blue, 3 watching
  int bot_skill = 0;  // 1 to 5 for a bot, 0 for a person
};

struct Q3Roster {
  std::vector<Q3RosterPlayer> players;  // in slot order
  int own_slot = -1;                    // the window's own player; -1 while no match is joined
  int game_type = 0;                    // g_gametype's number: 3 and up play in teams
};

// The match the window has joined last (empty before one is).
Q3Roster& q3_roster();

// The labels of the match's bots, in slot order; with `team` 1 or 2, only those on that side.
std::vector<std::string> q3_roster_bots(const Q3Roster& roster, int team = 0);

// The slot of the bot `label` names (as `q3_roster_bots` writes it), or -1.
int q3_roster_slot(const Q3Roster& roster, std::string_view label);

// The window's own player's side: 0 free, 1 red, 2 blue, 3 watching (3 while it is not in the
// list).
int q3_roster_own_team(const Q3Roster& roster);

// The orders TEAM ORDERS offers in game type `game_type`, as the page shows them: the flag
// game's (4) or the team game's (any other).
std::vector<std::string> q3_order_names(int game_type);

// What `order` (an order's shown words, spaces left out, any case) to `who` ("Everyone" or a bot's
// label) says in team chat, or "" when either is unknown.
std::string q3_order_line(const Q3Roster& roster, std::string_view who, std::string_view order);

}  // namespace shooters_edge::hud
