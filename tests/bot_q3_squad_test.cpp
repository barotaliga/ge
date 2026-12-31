// SEBOT ON QUAKE III ARENA (bot/q3/squad_q3.hpp): a squad of two joins our Quake III Arena server
// over the simulated network as a server it cannot read, in a match without sides: each bot loads
// the map file, builds its nav off the Quake III mirror (bot/q3/mirror.hpp), runs about the hall,
// takes a better weapon than the one it starts with, and the two fight. The mirror's own player
// (run ahead of the snapshots) stays near where the server has it, and with no mates (a game
// without sides) no bot says a team line or a word over the squad's voice.
//
// ge:summary Tests sebot's Quake III Arena row: bots join, build nav, run, arm and fight
// ge:keywords test sebot q3 squad-q3 q3-mirror live-server prediction weapon-pickup tchat
// ge:skill bots net testing
// test-links: bot_games
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bot/q3/mirror.hpp"
#include "bot/q3/squad_q3.hpp"
#include "bot/squad/squad_games.hpp"
#include "bot/squad/team.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_level.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

namespace {

namespace sh = ge::shooter;
namespace gn = ge::net;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;

}  // namespace

TEST(sebot_holds_quake_iii_arena_and_reads_its_lines) {
  const cn::SquadGame* q3 = cn::squad_game("q3");
  CHECK(q3 != nullptr && q3 == &cn::squad_q3() && q3->port == 27960);
  // A team line: name marks and colours out, the place it names left out.
  CHECK_MSG(cn::q3_squad_line("tchat \"\x19(^1ana^7\x19) (Red Armor)\x19: ^5safe ra\"") ==
                "(ana): safe ra\n",
            cn::q3_squad_line("tchat \"\x19(^1ana^7\x19) (Red Armor)\x19: ^5safe ra\""));
  CHECK(cn::q3_squad_line("chat \"bob^7\x19: ^2gg\"") == "bob: gg\n");
  CHECK(cn::q3_squad_line("print \"ana was railed by bob\n\"") == "ana was railed by bob\n");
  CHECK(cn::q3_squad_line("cs 5 \"\"").empty());
}

TEST(a_sebot_squad_joins_a_quake_iii_arena_server_runs_arms_itself_and_fights) {
  namespace sv = shooters_edge::server;
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(sv::q3_scenario_hall_file(bsp, &error), error);
  cn::Q3ServeLevel level;
  CHECK_MSG(cn::q3_serve_read_level(bsp, "hall", level, error), error);
  gn::SimNetwork net = gn::make_sim_network(4, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27960));
  auto serve = std::make_unique<cn::Q3Serve>();
  cn::Q3ServeConfig config;
  config.host.server.max_clients = 4;
  CHECK_MSG(cn::q3_serve_open(*serve, port, config, error), error);
  CHECK_MSG(cn::q3_serve_start(*serve, level), serve->fault);

  cn::BotTeamConfig bc;
  bc.game = &cn::squad_q3();
  bc.bots = 2;
  bc.team = "bots";  // no side: a match without sides
  bc.address = gn::sim_address(0, 27960);
  bc.open = [&net](gn::Transport& t, int k, std::string&) {
    gn::open_sim_transport(t, net, gn::sim_address(static_cast<uint32_t>(k + 1), 27961));
    return true;
  };
  bc.read_file = [&bsp](const std::string&, const std::string& path) {
    return path == "maps/hall.bsp" ? bsp : std::vector<uint8_t>{};
  };
  cn::BotTeam team;
  CHECK_MSG(cn::bot_team_start(team, bc, error), error);
  std::vector<sh::Vec3f> first(team.seats.size());
  float most_moved = 0, most_apart = 0;
  bool armed = false;
  int64_t now_us = 0;
  for (int f = 0; f < 3000; f++, now_us += 10'000) {  // half a minute
    gn::sim_advance(net, now_us);
    cn::q3_serve_frame(*serve, now_us);
    cn::bot_team_tick(team, now_us);
    for (size_t k = 0; k < team.seats.size(); k++) {
      const cn::BotSeat& seat = *team.seats[k];
      if (!seat.set_up || !seat.mirror) continue;
      const int me = seat.c->slot();
      const sh::Vec3f at = seat.mirror->s.sv.edicts[static_cast<size_t>(me) + 1].origin;
      if (first[k].x == 0 && first[k].y == 0) first[k] = at;
      const sh::Vec3f d = at - first[k];
      most_moved = std::max(most_moved, std::sqrt(d.x * d.x + d.y * d.y));
      const std::string held = seat.c->weapon();
      armed |= held != "-" && held != "Machinegun" && held != "Gauntlet";
      // The place run ahead against the snapshot's (at most a round trip's run off).
      const cn::Q3ClientEnd* end = cn::q3_client_of(*seat.c);
      CHECK(end != nullptr);
      if (end == nullptr || !end->stream.newest.valid) continue;
      if (end->stream.newest.player.stats[gc::kQ3StatHealth] <= 0) continue;
      const float* o = end->stream.newest.player.origin;
      const sh::Vec3f g = at - sh::Vec3f{o[0], o[1], o[2]};
      most_apart = std::max(most_apart, std::sqrt(g.x * g.x + g.y * g.y));
    }
  }
  CHECK(team.nav != nullptr);
  for (const auto& seat : team.seats) {
    CHECK(seat->set_up);
    CHECK_MSG(seat->commands > 1000, std::to_string(seat->commands));
  }
  CHECK_MSG(most_moved > 200, std::to_string(most_moved));
  CHECK_MSG(most_apart < 96, std::to_string(most_apart));
  CHECK(armed);
  // They fought: a frag on the board.
  int frags = 0;
  for (const auto& seat : team.seats) frags += std::abs(seat->c->frags(seat->c->slot()));
  CHECK_MSG(frags > 0, std::to_string(frags));
  // Without sides they have no mates: no team line, nor a word over the squad's voice.
  for (const std::string& p : team.seats[0]->c->prints())
    CHECK_MSG(p.find("enemy at") == std::string::npos && p.find("help [") == std::string::npos, p);
  CHECK(team.voice.stats.said == 0 && team.voice.waiting.empty());
  CHECK(cn::bot_team_stop(team, error));
}
