// Sebot clients beside a hosted server (server_beside.hpp).
//
// ge:summary Sebot clients as a hosted server's players: the halls, the port, the frame
// ge:keywords server_beside hosted-server sebot beside halls
// ge:skill bots net
// ge:test tests/shooters_edge_qw_stats_test.cpp
#include "bot/q1/server_beside.hpp"

#include <filesystem>

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"

namespace shooters_edge::net {

bool server_beside_open(ServerBeside& r, ge::server::ServerConfig c, const std::string& scratch,
                        const std::vector<BesideSide>& sides, std::string& error,
                        const std::vector<std::string>& skills) {
  if (c.map.empty() || c.map == "arena") {
    r.root = (std::filesystem::temp_directory_path() / scratch).string();
    if (!team_halls_folder(r.root, error)) return false;
    c.map = "halls";
    c.root = r.root;
  } else {
    r.root = c.root.empty() ? "." : c.root;
  }
  ge::net::open_sim_transport(r.port, r.net, ge::net::sim_address(0, kBesidePort));
  if (!ge::server::server_open(r.s, qw_game(), c, &r.port, nullptr, error)) return false;
  BesideConfig bc;
  bc.game = &squad_q1();
  bc.net = &r.net;
  bc.server = ge::net::sim_address(0, kBesidePort);
  bc.sides = sides;
  bc.skills = skills;
  bc.seed = c.seed;
  bc.first_node = r.first_node;
  bc.ready = r.ready;
  bc.basedir = r.root;
  r.wanted = 0;
  for (const BesideSide& side : sides) r.wanted += side.bots;
  return beside_start(r.bots, bc, error);
}

void server_beside_frame(ServerBeside& r) {
  ge::net::sim_advance(r.net, r.s.now_us);
  ge::server::server_frame(r.s);
  beside_tick(r.bots, r.s.now_us);
}

bool server_beside_wait(ServerBeside& r, std::string& error, int frames) {
  for (int f = 0; f < frames && beside_on_map(r.bots) < r.wanted; f++) server_beside_frame(r);
  const int on = beside_on_map(r.bots);
  if (on >= r.wanted) return true;
  error = std::to_string(on) + " of " + std::to_string(r.wanted) + " sebots on the map after " +
          std::to_string(frames) + " frames";
  return false;
}

void server_beside_close(ServerBeside& r) {
  beside_stop(r.bots);
  ge::server::server_close(r.s);
}

}  // namespace shooters_edge::net
