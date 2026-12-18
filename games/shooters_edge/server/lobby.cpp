// Shooter's Edge's lobby, defined: a team's colours and its place in the mod (lobby.hpp).
//
// ge:summary Shooter's Edge's lobby: a team's palette row, the team put in the user info and mod
// ge:keywords lobby_apply team_colour topcolor bottomcolor userinfo
// ge:skill shooter net
// ge:test tests/shooters_edge_lobby_test.cpp
#include "shooters_edge/server/lobby.hpp"

#include <string>

#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

int team_colour(Team t) { return t == Team::red ? 4 : t == Team::blue ? 13 : 0; }

void lobby_apply(const RulesRunner& r, const Lobby& l, int slot) {
  if (slot < 0 || slot >= kLobbySeats || !l.seats[static_cast<size_t>(slot)].used) return;
  const Team t = l.seats[static_cast<size_t>(slot)].team;
  const std::string colour = std::to_string(team_colour(t));
  r.user_info(slot, "team", team_name(t));
  r.user_info(slot, "topcolor", colour);
  r.user_info(slot, "bottomcolor", colour);
  // Rules that keep the team in their own state too (a program's field) are told by their row.
  if (const GameModule* m = rules_module(r); m != nullptr && m->lobby_team != nullptr)
    m->lobby_team(r, slot, static_cast<int>(t));
}

}  // namespace shooters_edge::server
