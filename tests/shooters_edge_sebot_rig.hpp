// Tests' rig: our QuakeWorld server (q1/net/qw_game.hpp) hosted in the test on the simulated
// network, on the furnished halls written to a scratch game folder, with sebot clients beside it
// (bot/squad/beside.hpp) as its players. `frame` advances the network to the server's clock, runs
// the server's frame and ticks the bots; `wait` runs frames until the bots all play.
//
// ge:summary Tests' rig: our QuakeWorld server on the halls with sebot clients as its players
// ge:keywords test rig sebot beside hosted-server halls players qw-game simulated-network
// ge:skill bots testing
#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "bot/squad/beside.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"

namespace ge::test {

struct SebotServer {
  std::string root;  // the scratch game folder: id1/maps/halls.bsp
  ge::net::SimNetwork net = ge::net::make_sim_network(5, {});
  ge::net::Transport port;
  ge::server::Server s;
  shooters_edge::net::Beside bots;
  int wanted = 0;
};

// `c` (its map the halls, its root the scratch folder `name` under the temp folder) opened on port
// 27500 of the simulated network, and `sides` started toward it (their bots' skills `skills`).
inline bool sebot_server_open(SebotServer& r, ge::server::ServerConfig c, const std::string& name,
                              const std::vector<shooters_edge::net::BesideSide>& sides,
                              std::string& error,
                              const std::vector<std::string>& skills = {"expert"}) {
  r.root = (std::filesystem::temp_directory_path() / name).string();
  if (!shooters_edge::net::team_halls_folder(r.root, error)) return false;
  c.map = "halls";
  c.root = r.root;
  ge::net::open_sim_transport(r.port, r.net, ge::net::sim_address(0, 27500));
  if (!ge::server::server_open(r.s, shooters_edge::net::qw_game(), c, &r.port, nullptr, error))
    return false;
  shooters_edge::net::BesideConfig bc;
  bc.game = &shooters_edge::net::squad_q1();
  bc.net = &r.net;
  bc.server = ge::net::sim_address(0, 27500);
  bc.sides = sides;
  bc.skills = skills;
  bc.seed = c.seed;
  bc.basedir = r.root;
  r.wanted = 0;
  for (const auto& side : sides) r.wanted += side.bots;
  return shooters_edge::net::beside_start(r.bots, bc, error);
}

inline void sebot_server_frame(SebotServer& r) {
  ge::net::sim_advance(r.net, r.s.now_us);
  ge::server::server_frame(r.s);
  shooters_edge::net::beside_tick(r.bots, r.s.now_us);
}

// Frames until every bot plays (at most `frames`); false with `error` if some never did.
inline bool sebot_server_wait(SebotServer& r, std::string& error, int frames = 770) {
  for (int f = 0; f < frames && shooters_edge::net::beside_on_map(r.bots) < r.wanted; f++)
    sebot_server_frame(r);
  const int on = shooters_edge::net::beside_on_map(r.bots);
  if (on >= r.wanted) return true;
  error = std::to_string(on) + " of " + std::to_string(r.wanted) + " sebots on the map after " +
          std::to_string(frames) + " frames";
  return false;
}

inline void sebot_server_close(SebotServer& r) {
  shooters_edge::net::beside_stop(r.bots);
  ge::server::server_close(r.s);
}

}  // namespace ge::test
