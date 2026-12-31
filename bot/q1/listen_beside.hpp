// SEBOT CLIENTS IN THE WINDOW'S OWN MATCH, FOR A TEST OR A LAB: the window's listen server
// (shooters_edge/client/listen/listen.hpp) hosted on the furnished halls with its port on a
// simulated network, and sebot clients (bot/squad/beside.hpp) joining it as players would. The bots
// read the halls from memory; `frame` advances the network to the match's clock, runs the window's
// frame and ticks the bots.
//
// ge:summary Sebot clients joining the window's own match on the halls, for tests and labs
// ge:keywords listen_beside listen-server window-match sebot beside halls lobby players
// ge:skill bots net
// ge:test tests/shooters_edge_lobby_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "bot/squad/beside.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/client/listen/listen.hpp"

namespace shooters_edge::net {

struct ListenBeside {
  std::vector<uint8_t> bsp;  // the halls
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport port;
  Beside bots;
  int wanted = 0;
  bool ready = false;
};

// The halls made and the window's port opened on the network (`opt.transport`). False with
// `error` when the map does not build.
bool listen_beside_open(ListenBeside& b, client::ListenOptions& opt, std::string& error);
// The halls as a map the window starts or changes to.
std::unique_ptr<client::LoadedMap> listen_beside_map(const ListenBeside& b, std::string& error);
// `n` sebot clients of a free for all started toward the window's port (`ready`: they say it).
bool listen_beside_bots(ListenBeside& b, int n, bool ready, std::string& error,
                        const std::vector<std::string>& skills = {"expert"}, uint32_t seed = 1);
// One frame of the window (the player's `cmd`) and the bots.
void listen_beside_frame(ListenBeside& b, client::Listen& l, const ge::shooter::MoveCmd& cmd);
// Frames until every bot is in the match (and has said `ready` when asked to), at most `frames`;
// whether they all are.
bool listen_beside_wait(ListenBeside& b, client::Listen& l, int frames = 1500);

}  // namespace shooters_edge::net
