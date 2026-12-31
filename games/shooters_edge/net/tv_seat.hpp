// OUR TV'S SEAT ON A SERVER IT WATCHES. A server of the game that no broadcast carries is watched
// by our TV node as a spectator, and a Quake II, Quake III Arena or later server's status answer
// lists that seat like any player, with the score of whoever it follows: nothing in the answer
// tells it apart but its name. So the seat has one name on every server, and whoever reads a
// server's answer for a page marks the entries of that name as spectators (`mark_tv_seats`).
// QuakeWorld's answer says who only watches, so its seat needs no name of its own.
//
// ge:summary Our TV's seat on a server it watches: its name, and it marked in a status answer
// ge:keywords tv seat spectator watcher name roster status-answer mark_tv_seats kTvSeatName
// ge:skill net
// ge:test tests/shooters_edge_hub_plays_test.cpp
#pragma once

#include <string_view>

#include "net/server_list.hpp"

namespace shooters_edge::net {

// The node's name on the hub, and its seat's where a name may be this long.
inline constexpr std::string_view kTvSeatName = "Shooter's Edge TV";
// The seat's where a server keeps no more than 15 letters of a name (Quake II).
inline constexpr std::string_view kTvSeatNameShort = "ShootersEdge TV";

constexpr bool is_tv_seat(std::string_view name) {
  return name == kTvSeatName || name == kTvSeatNameShort;
}

// The entries of our TV's seats made spectators: counted there, and on no team.
inline void mark_tv_seats(ge::net::ServerInfo& info) {
  for (ge::net::ServerPlayer& p : info.roster) {
    if (p.spectator || !is_tv_seat(p.name)) continue;
    p.spectator = true;
    p.bot = false;
    p.team.clear();
    if (info.players > 0) info.players--;
    info.spectators++;
  }
}

}  // namespace shooters_edge::net
