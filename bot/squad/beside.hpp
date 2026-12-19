// SEBOT CLIENTS BESIDE A SERVER IN THE SAME PROCESS: a test or a lab that wants players moving on
// a server it hosts itself (ours, run frame by frame) starts sebot teams (bot/squad/team.hpp) on
// the same simulated network, each bot on its own node with half the ping each way, and ticks
// them after every server frame. The bots join as any client would, so what the test sees is what
// a server with real players sees: they connect, take a slot, load the map from the packs the
// server names (`basedir`) or from `read_file`, and play.
//
// SIDES: each side is one sebot process (its own team name, colour and seed); two sides are the
// two teams of a team game. A side with no team name is a free-for-all's players: each of its bots
// a process of its own, named and teamed gebot<k>, so none takes another for a mate.
//
// THE CLOCK: the server's. After `server_frame`, `beside_tick(b, s.now_us)`; the network is
// advanced to the server's clock before its frame, as it is for every client.
//
// ge:summary Sebot teams beside a server hosted in the same process, on its simulated network
// ge:keywords beside beside_start beside_tick test-players lab-players simulated-network sebot
// ge:keywords hosted-server players-moving bots-join in-process
// ge:skill bots net
// ge:test tests/shooters_edge_commands_ran_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "bot/squad/team.hpp"
#include "net/address.hpp"
#include "net/sim_network.hpp"

namespace shooters_edge::net {

struct BesideSide {
  std::string team;  // "": a free-for-all's players
  int colour = 4;
  int bots = 0;
};

struct BesideConfig {
  const SquadGame* game = nullptr;     // bot/<id>/squad_<id>.hpp; must be set
  ge::net::SimNetwork* net = nullptr;  // the server's network; must be set
  ge::net::Address server;             // the server's address on it
  std::vector<BesideSide> sides;       // one sebot process each
  std::vector<std::string> skills = {
      "expert"};      // cycled over each side's bots (a free for all's: over all its bots)
  uint32_t seed = 1;  // side k's seed + 1000 k
  double ping_ms = 40;
  uint32_t first_node = 1;  // the bots' nodes from here on, one each
  uint16_t client_port = 27001;
  bool ready = false;   // say `ready` on the map (a match mod's lobby)
  std::string coop;     // "escort": the bots are a co-op campaign's companions (team.hpp)
  std::string basedir;  // the packs the maps are read from, unless `read_file`
  std::function<std::vector<uint8_t>(const std::string& gamedir, const std::string& path)>
      read_file;
};

struct Beside {
  std::vector<std::unique_ptr<BotTeam>> sides;
};

// Every side's bots started toward `cfg.server`. False with `error` when the config lacks its
// game or network, or a side does not start.
bool beside_start(Beside& b, const BesideConfig& cfg, std::string& error);
// One tick of every side at the server's clock.
void beside_tick(Beside& b, int64_t now_us);
// The bots set up on the map now (joined and playing).
int beside_on_map(const Beside& b);
// Every bot disconnected.
void beside_stop(Beside& b);

}  // namespace shooters_edge::net
