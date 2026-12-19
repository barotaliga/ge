// Sebot teams beside a server hosted in the same process (beside.hpp).
//
// ge:summary Sebot teams beside a hosted server: nodes, links and the tick
// ge:keywords beside beside_start beside_tick simulated-network sebot
// ge:skill bots net
// ge:test tests/shooters_edge_commands_ran_test.cpp
#include "bot/squad/beside.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

bool beside_start(Beside& b, const BesideConfig& cfg, std::string& error) {
  if (cfg.game == nullptr || cfg.net == nullptr) {
    error = "sebot beside a server needs its game and the server's network (BesideConfig)";
    return false;
  }
  b.sides.clear();
  uint32_t next = cfg.first_node;
  gn::SimNetwork* net = cfg.net;
  const uint32_t server_node = gn::sim_node(cfg.server);
  // A side with no team name is a free-for-all's players: each bot a side of its own, its own
  // team name and colour, so no bot takes another for a mate.
  // A free-for-all's bots take the skills in turn, one each.
  std::vector<BesideSide> sides;
  std::vector<int> ffa_bot;  // a free-for-all side's bot number, or -1
  int ffa_bots = 0;
  for (const BesideSide& side : cfg.sides) {
    if (!side.team.empty()) {
      sides.push_back(side);
      ffa_bot.push_back(-1);
      continue;
    }
    for (int i = 0; i < side.bots; i++) {
      sides.push_back({"gebot" + std::to_string(sides.size() + 1), (side.colour + 3 * i) % 14, 1});
      ffa_bot.push_back(ffa_bots++);
    }
  }
  for (size_t k = 0; k < sides.size(); k++) {
    const BesideSide& side = sides[k];
    if (side.bots <= 0) continue;
    BotTeamConfig bc;
    bc.game = cfg.game;
    bc.bots = side.bots;
    bc.team = side.team;
    bc.colour = side.colour;
    bc.name_prefix = side.team;
    if (side.bots == 1) bc.names = {side.team};
    bc.skills = cfg.skills;
    if (ffa_bot[k] >= 0 && !cfg.skills.empty())
      bc.skills = {cfg.skills[static_cast<size_t>(ffa_bot[k]) % cfg.skills.size()]};
    bc.seed = cfg.seed + 1000u * static_cast<uint32_t>(k);
    bc.first_qport = static_cast<uint16_t>(2100 + 40 * k);
    bc.ready = cfg.ready;
    bc.coop = cfg.coop;
    bc.basedir = cfg.basedir;
    bc.read_file = cfg.read_file;
    bc.address = cfg.server;
    const uint32_t first = next;
    next += static_cast<uint32_t>(side.bots);
    const double half_ms = cfg.ping_ms * 0.5;
    const uint16_t port = cfg.client_port;
    bc.open = [net, first, half_ms, port, server_node](gn::Transport& t, int i, std::string&) {
      const uint32_t node = first + static_cast<uint32_t>(i);
      gn::open_sim_transport(t, *net, gn::sim_address(node, port));
      gn::LinkConditions half;
      half.latency_ms = half_ms;
      gn::sim_set_link(*net, node, server_node, half);
      gn::sim_set_link(*net, server_node, node, half);
      return true;
    };
    auto team = std::make_unique<BotTeam>();
    if (!bot_team_start(*team, bc, error)) {
      error.insert(0, "side " + side.team + ": ");
      b.sides.clear();
      return false;
    }
    b.sides.push_back(std::move(team));
  }
  return true;
}

void beside_tick(Beside& b, int64_t now_us) {
  for (auto& t : b.sides) bot_team_tick(*t, now_us);
}

int beside_on_map(const Beside& b) {
  int n = 0;
  for (const auto& t : b.sides)
    for (const auto& s : t->seats) n += s->set_up ? 1 : 0;
  return n;
}

void beside_stop(Beside& b) {
  std::string ignored;
  for (auto& t : b.sides) bot_team_stop(*t, ignored);
  b.sides.clear();
}

}  // namespace shooters_edge::net
