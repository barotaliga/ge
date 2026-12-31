// SEBOT CLIENTS BESIDE A HOSTED SERVER, FOR A TEST OR A LAB: our QuakeWorld server
// (shooters_edge/games/q1/net/qw_game.hpp) hosted on a simulated network with sebot clients
// (bot/squad/beside.hpp) as its players. On the built-in arena (or no map named) it hosts the
// furnished halls written to a scratch game folder, since a sebot reads its map from a file; a map
// of the server's root is read by the bots from that same root. `frame` advances the network to
// the server's clock, runs the server's frame and ticks the bots; `wait` runs frames until the
// bots all play.
//
// ge:summary Sebot clients as the players of our QuakeWorld server hosted on a simulated network
// ge:keywords server_beside hosted-server sebot beside halls players qw-game simulated-network
// ge:skill bots net
// ge:test tests/shooters_edge_qw_stats_test.cpp
#pragma once

#include <string>
#include <vector>

#include "bot/squad/beside.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"

namespace shooters_edge::net {

struct ServerBeside {
  std::string root;  // the server's game folder (a scratch one holding id1/maps/halls.bsp)
  ge::net::SimNetwork net = ge::net::make_sim_network(5, {});
  ge::net::Transport port;
  ge::server::Server s;
  Beside bots;
  int wanted = 0;
  uint32_t first_node = 1;  // the first bot's node (set before opening, past the caller's own)
  bool ready = false;       // the bots say `ready` on each map (a lobby's warmup)
};

constexpr uint16_t kBesidePort = 27500;

// `c` opened on port 27500 of the network (`r.net`, made first by the caller when its seed or
// conditions matter) and `sides` started toward it, their bots' skills `skills`. A map "arena" or
// "" becomes the halls in the scratch folder `scratch` under the temp folder. False with `error`.
bool server_beside_open(ServerBeside& r, ge::server::ServerConfig c, const std::string& scratch,
                        const std::vector<BesideSide>& sides, std::string& error,
                        const std::vector<std::string>& skills = {"expert"});
// One frame of the network, the server and the bots.
void server_beside_frame(ServerBeside& r);
// Frames until every bot plays (at most `frames`); false with `error` if some never did.
bool server_beside_wait(ServerBeside& r, std::string& error, int frames = 770);
void server_beside_close(ServerBeside& r);

}  // namespace shooters_edge::net
