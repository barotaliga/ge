// BOTS IN A MATCH A PAGE HOSTS (docs/hub.md § Playing in a browser): the window starts `sebot`
// beside itself for its bots; a browser's page has no second program, so the bots run in the page,
// joining the match over a network simulated in memory as any client would.
//
//   PageBots bots;
//   page_bots_open(bots, squad_game("q1"), files, opt);   // before listen_start: `opt.transport`
//   page_bots_add(bots, l, "average", error);       // the page's button
//   n = page_bots_advance(bots, l, dt, cmd);        // in place of listen_advance
//
// THE FIRST BOT LEARNS THE MAP while nothing else runs (a page has one thread): the caller paints
// what is being done before the frame that takes it (`page_bots_learning`). Every later bot plays
// on what the first one learnt, and a new map is learnt once more.
//
// ge:summary Bots inside a match a browser's page hosts, on a network simulated in memory
// ge:keywords page_bots page-bots play-in-browser addbot web listen-server simulated-network sebot
// ge:skill bots net
// ge:test tests/shooters_edge_page_bots_test.cpp
#pragma once

#include <memory>
#include <string>

#include "bot/squad/team.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "shooters_edge/client/listen/listen.hpp"

namespace shooters_edge::net {

struct PageBots {
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport port;  // the match's
  const SquadGame* game = nullptr;
  const client::SearchPath* files = nullptr;
  bool lobby = false;             // the match has a warmup the bots say `ready` in
  std::unique_ptr<BotTeam> team;  // none until the first is asked for
};

// The match's port opened in memory and set as `opt.transport` (`opt.lobby` set before). `b` and
// `files` outlive the match.
void page_bots_open(PageBots& b, const SquadGame* game, const client::SearchPath& files,
                    client::ListenOptions& opt);
// One more bot of `skill` ("" the last one's; first: average). False, and `error` in a player's
// words, once the match has started or the server is full.
bool page_bots_add(PageBots& b, client::Listen& l, const std::string& skill, std::string& error);
// The bots in the match or on their way into it.
int page_bots_count(const PageBots& b);
// Whether the bots have still to learn the map: a frame soon takes seconds (12 s on dm2 in a busy
// container's browser).
bool page_bots_learning(const PageBots& b);
// listen_advance with the network and the bots run beside each of the match's frames.
int page_bots_advance(PageBots& b, client::Listen& l, double wall_s,
                      const ge::shooter::MoveCmd& cmd);

}  // namespace shooters_edge::net
