// SEBOT COMPANIONS IN THE WINDOW'S OWN GAME, FOR A TEST OR A LAB: the window's single-player game
// (Quake's campaign, Quake II's single player) with its port on a simulated network, and sebot
// clients of `coop` "escort" or "helper" (bot/squad/team.hpp) joining it as the window's `addbot`
// starts them: the game turned cooperative for them (client/listen/listen.hpp's `listen_coop_port`,
// `listen_company_port`), their maps read from the window's own files. `company_frame` advances
// the network to the game's clock, runs the window's frame and ticks the companions.
//
// ge:summary Sebot companions joining the window's single-player game, for tests and labs
// ge:keywords company companion escort helper sebot beside coop single-player addbot removebot
// ge:skill bots net
// ge:test tests/shooters_edge_coop_sebot_q2_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "bot/squad/beside.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"

namespace shooters_edge::net {

struct Company {
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport port;
  const SquadGame* game = nullptr;
  const ge::classic::content::SearchPath* files = nullptr;  // where the companions read the maps
  std::vector<std::unique_ptr<Beside>> joined;  // one sebot process each, in the order added
  uint32_t seed = 1;
  uint32_t added = 0;  // companions ever added: each joins from a network node of its own
};

// The window's port opened on the network (`opt.transport`) for companions of `game`, who read
// the maps from `files` (outliving the company).
void company_open(Company& c, const SquadGame& game, const ge::classic::content::SearchPath& files,
                  client::ListenOptions& opt);
// One companion of `skill` and `coop` ("escort", "helper") started toward the window's game, as
// its `addbot` does: false with `error` when the game takes none.
bool company_add(Company& c, client::Listen& l, const std::string& skill, const std::string& coop,
                 std::string& error);
// The last one added says goodbye (`removebot`); false when none is here.
bool company_remove(Company& c);
// Those set up and in the game now (none signing on to the next map).
int company_on_map(const Company& c);
// One frame of the window (the player's `cmd`) and the companions.
void company_frame(Company& c, client::Listen& l, const ge::shooter::MoveCmd& cmd);
// Frames until every companion added is on the map, at most `frames`; whether they all are.
bool company_wait(Company& c, client::Listen& l, int frames = 3000);
// The seat of the `k`th companion added (null: none, or not joined yet).
const BotSeat* company_seat(const Company& c, size_t k);

}  // namespace shooters_edge::net
