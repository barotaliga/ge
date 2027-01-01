// A TEAM OF BOTS ON A SERVER IT CANNOT READ (bot/squad/team.hpp): four
// bots join our classic server over the simulated network as a server somewhere else (the team
// reads nothing but what each client is sent and the map file it loads), set up on the map, say
// `ready`, play and talk. The console takes a line for one bot (`bot2 skill novice`: that bot set
// up again as a novice, the others untouched), refuses a bot that is not there with the next step,
// and answers `report` with every bot's line. The team's picture (bot/squad/team_view.hpp) is drawn
// at the asked size with each bot in its colour.
//
// ge:summary Tests: a bot team joins a server, sets up, readies, plays; the console; the team view
// ge:keywords test bot-team live-server console per-bot-settings ready team-view picture
// ge:skill bots net testing
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "bot/q1/match.hpp"
#include "bot/q1/squad_q1.hpp"
#include "bot/squad/nav_job.hpp"
#include "bot/squad/team.hpp"
#include "bot/squad/team_view.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "quakec/entity_text.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/server/bsp_map.hpp"

namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace gn = ge::net;

TEST(a_bot_team_joins_a_server_sets_up_readies_and_takes_console_lines) {
  // The fixture halls furnished for a team game, as a map file the bots load too.
  ge::bsp::Fixture fx = ge::bsp::sample_fixture();
  std::vector<ge::quakec::EntityBlock> blocks;
  std::string error;
  CHECK(ge::quakec::parse_entity_text(cn::kTeamHallsEntities, blocks, error));
  for (const ge::quakec::EntityBlock& b : blocks) {
    ge::bsp::Entity e;
    e.pairs = b.pairs;
    if (e.get("classname") != "worldspawn") fx.entities.push_back(e);
  }
  std::vector<uint8_t> bsp;
  CHECK(ge::bsp::write_bsp(fx, ge::bsp::Family::v29, &bsp, &error));
  ge::quakec::Progs progs;
  CHECK(cl::baseline_progs(progs, error));
  std::unique_ptr<cl::LoadedMap> map = cl::map_from_bytes(bsp, "halls", error);
  CHECK(map != nullptr);
  if (!map) return;
  sv::QcServerOptions so;
  so.loop.max_edicts = 1024;
  sv::RulesRunner rules = sv::qc_runner(sv::make_qc_server(progs, so, error));
  rules.console("deathmatch 1");
  rules.console("teamplay 1");
  CHECK(rules.start(map->spec, error));
  sv::use_map_sets(*sv::qc_of(rules), map->bsp);

  gn::LinkConditions lan;
  gn::conditions_preset("lan", lan);
  gn::SimNetwork net = gn::make_sim_network(1, lan);
  gn::Transport st;
  gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
  auto server = std::make_unique<cn::QwServer>();
  cn::ServerConfig scfg;
  CHECK(cn::qw_start(*server, rules, st, scfg, error));

  cn::BotTeamConfig bc;
  bc.game = &cn::squad_q1();
  bc.bots = 4;
  bc.team = "blue";
  bc.colour = 13;
  bc.address = gn::sim_address(0, cn::kPortServer);
  bc.open = [&net](gn::Transport& t, int k, std::string&) {
    gn::open_sim_transport(t, net, gn::sim_address(static_cast<uint32_t>(k + 1), cn::kPortClient));
    return true;
  };
  bc.read_file = [&bsp](const std::string&, const std::string& path) {
    return path == "maps/halls.bsp" ? bsp : std::vector<uint8_t>{};
  };
  cn::BotTeam team;
  CHECK(cn::bot_team_start(team, bc, error));
  int64_t now = 0;
  const auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) {
      now += 13000;
      gn::sim_advance(net, now);
      cn::qw_frame(*server, now);
      cn::bot_team_tick(team, now);
    }
  };
  run(2300);  // half a minute
  CHECK(team.nav != nullptr);
  // A server with no lobby has no `ready`: none is said to it.
  for (const auto& s : team.seats) {
    CHECK(s->set_up);
    CHECK(!s->said_ready);
    CHECK(s->commands > 1000);
  }
  // A lobby's warmup ("Standby" in the server's info): each bot says it is ready.
  cn::qw_set_serverinfo(*server, "status", "Standby");
  run(100);
  for (const auto& s : team.seats) CHECK(s->said_ready);
  bool ready_line = false;
  for (const std::string& l : team.log) ready_line |= l.find(": ready") != std::string::npos;
  CHECK(ready_line);
  // While it waits they show off (bot/brain/warmup.hpp); the match on, each has its own way back.
  int shown = 0;
  for (int i = 0; i < 20; i++) {
    run(100);
    for (const auto& s : team.seats) shown += s->warmup.on ? 1 : 0;
  }
  CHECK(shown > 0);
  cn::qw_set_serverinfo(*server, "status", "20 min left");
  run(100);
  for (const auto& s : team.seats) CHECK(!s->warmup.on);

  // One bot's setting: that bot alone set up again.
  cn::bot_team_command(team, "bot2 skill novice");
  CHECK(team.seats[1]->skill == ge::shooterbots::AimSkill::novice && team.seats[1]->reset);
  CHECK(team.seats[0]->skill == ge::shooterbots::AimSkill::expert && !team.seats[0]->reset);
  run(10);
  CHECK(team.seats[1]->set_up && !team.seats[1]->reset);
  const size_t before = team.log.size();
  cn::bot_team_command(team, "bot9 skill expert");
  CHECK(team.log.size() == before + 1 && team.log.back().find("no bot9") != std::string::npos);
  cn::bot_team_command(team, "report");
  const std::string report = team.log.back();
  for (const auto& s : team.seats) CHECK(report.find(s->name) != std::string::npos);

  // A map learnt on a thread of its own (`nav_beside`): not one tick waits for it, the bots stand
  // connected meanwhile, and set up once it is there with the nav the tick would have built.
  cn::BotTeam beside;
  bc.nav_beside = true;
  bc.bots = 1;
  bc.name_prefix = "aside";
  bc.first_qport = 3100;
  bc.open = [&net](gn::Transport& t, int, std::string&) {
    gn::open_sim_transport(t, net, gn::sim_address(20, cn::kPortClient));
    return true;
  };
  CHECK(cn::bot_team_start(beside, bc, error));
  for (int i = 0; i < 60000 && !beside.nav; i++) {
    now += 13000;
    gn::sim_advance(net, now);
    cn::qw_frame(*server, now);
    cn::bot_team_tick(beside, now);
    if (!beside.learning) continue;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK_MSG(beside.nav != nullptr,
            "the map learnt beside the ticks never came: " + beside.map_error);
  // The line it starts with, not the ticks that saw it at work: this small map can be learnt before
  // the tick that began it looks.
  bool began = false;
  for (const std::string& l : beside.log) began |= l.find("bots: learning ") != std::string::npos;
  CHECK(began);
  if (beside.nav)
    CHECK(ge::shooterbots::nav_hash(beside.nav->nav.graph) ==
          ge::shooterbots::nav_hash(team.nav->nav.graph));
  // Given up part way (the map changed, or the process stops): no nav, and it says so.
  cn::NavJob job;
  job.loaded = std::make_unique<cn::SquadMap>();
  CHECK(cn::read_squad_map(bsp, "halls", *job.loaded, error));
  job.rest = team.seats[0]->c->mirror();
  CHECK(job.rest->start(*job.loaded, error));
  job.rest->at_rest = true;
  job.rest->baselines = true;
  job.rest->update();
  job.nav = std::make_unique<cn::TeamNav>();
  job.book = &bc.game->book();
  job.start_class = bc.game->start_class;
  job.stop = true;
  cn::nav_job_start(job, true);
  job.worker.join();
  CHECK(job.done && !job.built);
  CHECK_MSG(job.error.find("stopped") != std::string::npos, "a stopped build said: " + job.error);

  // The picture: the asked size, the first bot's colour on it.
  cn::TeamView view;
  const ge::lab::Picture p = cn::team_view(view, team, 960, 540);
  CHECK(p.width == 960 && p.height == 540);
  int64_t first = 0;
  for (size_t i = 0; i + 3 < p.rgba.size(); i += 4)
    first += p.rgba[i] == 80 && p.rgba[i + 1] == 200 && p.rgba[i + 2] == 255 ? 1 : 0;
  CHECK(first > 20);
  CHECK(cn::bot_team_stop(team, error));
}
