// QUAKE III ARENA'S BOTS THAT FILL THE SERVER (`bot_minplayers`): every ten seconds of the level,
// outside the intermission, the rules count who is playing (bots and people) and ask for one bot
// more or one bot fewer to bring the count to the setting:
//
// - a free for all counts everyone, a tournament everyone (a spectating bot leaves first), a team
//   game each side apart, red first, both sides asked for in one count; single player fills
//   nothing (its arenas seat their own, q3_ladder_start);
// - the count is held under the server's player limit (half of it, less one, a side);
// - a bot more is one of the roster no bot of that side already plays, picked at random by the
//   rules' own random draw, at `g_spSkill`, on the side short of players;
// - a bot fewer is the lowest seat's bot on the side with too many.
//
// The rules only ask; whoever seats the bots (the window's room) adds and lets them go.
//
// ge:summary Quake III Arena's bot_minplayers: bots asked for or let go every ten seconds
// ge:keywords q3 bots bot_minplayers g_spskill fill-server min-players q3_bot_wish
// ge:keywords q3_ladder_start arena-bots q3_bot_unseated addbot-random
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_bots_test.cpp
#pragma once

#include <string>
#include <vector>

namespace shooters_edge::server {

struct Q3Server;

// What the rules ask of the seats: bots to add (each as the words after `addbot`) and the slots of
// bots to let go.
struct Q3BotWish {
  std::vector<std::string> add;
  std::vector<int> remove;
};

// A single-player level started (`restart`: the same one again): its arena's limits asked of the
// server's console, and its bots (none on a restart) kept to join at their times
// (q3_arenas.hpp). Nothing for another game, or a map no arena plays.
void q3_ladder_start(Q3Server& s, bool restart);
// Whether the rules may ask for bots at all: bots enabled, and `bot_minplayers` above 0 or an
// arena's bots still to join.
bool q3_bots_wanted(const Q3Server& s);
// A roster bot that no bot on `side` (-1: any side) plays yet, picked by the rules' own random
// draw; empty when every one plays. `addbot` with no name seats one of these.
std::string q3_bot_unseated(Q3Server& s, int side);
// The count's ask, once every ten seconds of the level (empty between counts); in single player,
// the arena's bots whose time has come.
Q3BotWish q3_bot_wish(Q3Server& s);

}  // namespace shooters_edge::server
