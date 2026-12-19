// Sebot clients in the window's own match (listen_beside.hpp).
//
// ge:summary Sebot clients joining the window's own match: the halls, the port, the frame
// ge:keywords listen_beside listen-server sebot beside halls
// ge:skill bots net
// ge:test tests/shooters_edge_lobby_test.cpp
#include "bot/q1/listen_beside.hpp"

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "server/server.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

bool listen_beside_open(ListenBeside& b, client::ListenOptions& opt, std::string& error) {
  if (!team_halls_bsp(b.bsp, error)) return false;
  gn::open_sim_transport(b.port, b.net, gn::sim_address(0, 27500));
  opt.transport = &b.port;
  return true;
}

std::unique_ptr<client::LoadedMap> listen_beside_map(const ListenBeside& b, std::string& error) {
  return client::map_from_bytes(b.bsp, "halls", error);
}

bool listen_beside_bots(ListenBeside& b, int n, bool ready, std::string& error,
                        const std::vector<std::string>& skills, uint32_t seed) {
  BesideConfig bc;
  bc.game = &squad_q1();
  bc.net = &b.net;
  bc.server = gn::sim_address(0, 27500);
  bc.sides = {{"", 4, n}};
  bc.skills = skills;
  bc.seed = seed;
  bc.ready = ready;
  const std::vector<uint8_t>* bsp = &b.bsp;
  bc.read_file = [bsp](const std::string&, const std::string& path) {
    return path == "maps/halls.bsp" ? *bsp : std::vector<uint8_t>{};
  };
  b.wanted = n;
  b.ready = ready;
  return beside_start(b.bots, bc, error);
}

void listen_beside_frame(ListenBeside& b, client::Listen& l, const ge::shooter::MoveCmd& cmd) {
  if (l.match) gn::sim_advance(b.net, ge::server::server_next_us(*l.match));
  client::listen_frame(l, cmd);
  if (l.match) beside_tick(b.bots, l.match->now_us);
}

bool listen_beside_wait(ListenBeside& b, client::Listen& l, int frames) {
  const auto settled = [&b] {
    if (beside_on_map(b.bots) < b.wanted) return false;
    for (const auto& t : b.bots.sides)
      for (const auto& s : t->seats)
        if (b.ready && !s->said_ready) return false;
    return true;
  };
  const ge::shooter::MoveCmd idle;
  int on = 0;
  for (int f = 0; f < frames && on < 20; f++) {  // settled for 20 frames: their words arrive
    listen_beside_frame(b, l, idle);
    on = settled() ? on + 1 : 0;
  }
  return on >= 20;
}

}  // namespace shooters_edge::net
