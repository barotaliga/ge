// EVERY GAME'S SERVERS BROWSED SIDE BY SIDE (docs/hub.md § Several games on one hub): one browse
// (browse.hpp) for each game of the hub whose servers speak a status protocol of their own, each on
// a UDP socket of its own, so no game's answer is ever read by another's query. They fill one index
// and one list of results. A hub of one game has one.
//
// THE WORDS: a game's masters are `hub_browse_master_<game>` and its servers by hand
// `hub_browse_server_<game>`; the settings with no game's name are the first game's, added to its
// own. `shared` in either is that game's masters of the servers folder every program shares and
// those its own install names (main.hpp's `hub_shared_masters`).
//
// A SHARE EACH: a game may fill no more than its part of the index (`PollerConfig::max_nodes` over
// the games browsed), so one with hundreds of servers leaves the others room.
//
//   browses_open(b, spec, options, shown, max_nodes, at, lines, error)   a socket a game
//   every turn: browses_update(b, poller, now, unix_s)
//
// ge:summary Every game's servers browsed side by side: a socket, a query and a share a game
// ge:keywords hub browse browses several-games per-game query socket share masters
// ge:keywords hub_browse_master_game hub_browse_server_game crowding one-line-a-game
// ge:skill net
// ge:test tests/hub_browses_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "hub/browse.hpp"
#include "hub/main.hpp"
#include "hub/spec.hpp"
#include "net/transport.hpp"

namespace ge::hub {

struct GameBrowse {
  std::string name;  // the game as its log line says it ("": the hub has one)
  Browse browse;
  net::Transport socket;
};

struct Browses {
  // Each at an address of its own: a browse keeps a pointer to its socket.
  std::vector<std::unique_ptr<GameBrowse>> games;
  Results results;  // the matches seen to finish, every game's in one list
};

// A socket that asks for a hub served on `at` (poller.hpp's `asking_from`; any port) and a browse
// for each game that has servers to ask. `shown`: the games the hub shows (config.hpp's
// `hub_games`; empty: all), the others not browsed. `lines`: words that named nothing and what each
// game asks, for the log. False with `error` when a socket does not open, or when servers are named
// for a game that has no query of its own.
bool browses_open(Browses& b, const HubSpec& spec, const HubOptions& o,
                  const std::vector<std::string>& shown, int max_nodes, const net::Address& at,
                  int64_t now_us, std::vector<std::string>& lines, std::string& error);
void browses_update(Browses& b, Poller& p, int64_t now_us, int64_t unix_s);
// The status lines, one a game (browse.hpp's `browse_line` under the game's name).
std::vector<std::string> browses_lines(const Browses& b);
void browses_close(Browses& b);

}  // namespace ge::hub
