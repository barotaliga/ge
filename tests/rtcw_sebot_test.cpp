// STANDALONE BOTS ON RETURN TO CASTLE WOLFENSTEIN'S SERVER (bot/rtcw/): four of them join our
// match server over the simulated network, as they would a stranger's. They part into two even
// sides with an engineer on each, learn the hall's objectives off its file, and the Allies'
// engineer walks up to the Axis's store, lays dynamite in it and arms it, while the rest fight.
//
// ge:summary Tests standalone bots in a Return to Castle Wolfenstein match: sides, classes, charges
// ge:keywords test sebot rtcw squad-rtcw match objectives dynamite sides classes simulated-network
// ge:skill bots net testing
// test-links: bot_games
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bot/rtcw/squad_rtcw.hpp"
#include "bot/squad/squad_games.hpp"
#include "bot/squad/team.hpp"
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/text.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace {

namespace br = ge::bsp;
namespace cn = shooters_edge::net;
namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace gn = ge::net;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr uint16_t kPort = 27960;

// A walled hall: the Axis at one end with their store beside them, the Allies at the other, a wall
// with two ways round it between.
std::vector<uint8_t> hall() {
  br::BrushWorld world;
  world.models.resize(2);
  const auto box = [&world](size_t model, sh::Vec3f lo, sh::Vec3f hi) {
    world.models[model].push_back(br::box_brush(&lo.x, &hi.x));
  };
  box(0, {-720, -400, -16}, {720, 400, 0});
  box(0, {-720, -400, 256}, {720, 400, 272});
  for (const float side : {-1.f, 1.f}) {
    box(0, {side * 712 - 8, -400, 0}, {side * 712 + 8, 400, 256});
    box(0, {-720, side * 392 - 8, 0}, {720, side * 392 + 8, 256});
  }
  box(0, {-16, -160, 0}, {16, 160, 256});
  box(1, {-560, 180, 0}, {-460, 280, 64});
  const auto stands = [&world](const char* kind, const char* at) {
    world.entities.push_back({{{"classname", kind}, {"origin", at}}});
  };
  for (const char* at : {"-600 -200 24", "-600 -80 24", "-500 -200 24"}) {
    stands("team_CTF_redplayer", at);
    stands("team_CTF_redspawn", at);
  }
  for (const char* at : {"600 200 24", "600 80 24", "500 200 24"}) {
    stands("team_CTF_blueplayer", at);
    stands("team_CTF_bluespawn", at);
  }
  world.entities.push_back({{{"classname", "trigger_objective_info"},
                             {"model", "*1"},
                             {"spawnflags", "1"},
                             {"track", "the store"},
                             {"target", "store"}}});
  world.entities.push_back({{{"classname", "target_relay"}, {"targetname", "store"}}});
  world.entities.push_back({{{"classname", "script_multiplayer"}, {"scriptname", "game_manager"}}});
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  return bytes;
}

}  // namespace

TEST(sebot_reads_what_a_wolfenstein_server_says) {
  const cn::SquadGame* game = cn::squad_game("rtcw");
  CHECK(game == &cn::squad_rtcw() && game->port == kPort);
  CHECK(cn::rtcw_squad_line("chat \"bob^7: ^2gg\" 0") == "bob: gg\n");
  CHECK(cn::rtcw_squad_line("tchat \"[lof](ana^7) (the store): ^5cover me\" 1") ==
        "(ana): cover me\n");
  CHECK(cn::rtcw_squad_line("print \"ana was killed by bob\n\"") == "ana was killed by bob\n");
  CHECK(cn::rtcw_squad_line("print \"ana [lon]joined the Axis team.[lof]\n\"") ==
        "ana joined the Axis team.\n");
  CHECK(cn::rtcw_squad_line("cs 5 \"\"").empty());
}

TEST(a_wolfenstein_map_s_objectives_have_places_to_stand) {
  br::Map map;
  std::string why;
  CHECK_MSG(br::read_bsp(hall(), &map, &why), why);
  br::BrushTracer tracer(map);
  cn::RtcwWork work;
  cn::rtcw_work_learn(work, map, tracer);
  CHECK(work.grounds.size() == 1 && work.poles.empty() && work.drops.empty());
  if (work.grounds.empty()) return;
  const cn::RtcwGroundSeen& store = work.grounds[0];
  CHECK(store.side == cn::kRtcwSideAxis && store.blows && store.places.size() > 1);
  for (const sh::Vec3f& p : store.places)
    CHECK_MSG(p.x > -610 && p.x < -410 && p.y > 130 && p.y < 330 && p.z > 23 && p.z < 26,
              std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.z));
}

TEST(standalone_bots_part_into_sides_and_arm_dynamite_at_the_store) {
  const std::vector<uint8_t> bsp = hall();
  gn::SimNetwork net = gn::make_sim_network(4, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  auto serve = std::make_unique<cn::RtcwMpServe>();
  cn::RtcwServeConfig config;
  config.host.server.max_clients = 8;
  config.rules.game_type = gc::kRtcwGameObjective;
  config.rules.engineer_charge_ms = 4000;
  std::string error;
  CHECK_MSG(cn::rtcw_serve_open(*serve, port, config, error), error);
  br::Map map;
  CHECK_MSG(br::read_bsp(bsp, &map, &error), error);
  br::BrushTracer tracer(map);
  CHECK_MSG(cn::rtcw_serve_level(*serve, "mp_hall", map.entity_text, sv::rtcw_brush_collide(tracer),
                                 &map),
            serve->fault);

  cn::BotTeamConfig bc;
  bc.game = &cn::squad_rtcw();
  bc.bots = 4;
  bc.team = "";  // the bots even the sides out
  bc.address = gn::sim_address(0, kPort);
  bc.open = [&net](gn::Transport& t, int k, std::string&) {
    gn::open_sim_transport(t, net, gn::sim_address(uint32_t(k + 1), kPort + 1));
    return true;
  };
  bc.read_file = [&bsp](const std::string&, const std::string& path) {
    return path == "maps/mp_hall.bsp" ? bsp : std::vector<uint8_t>{};
  };
  cn::BotTeam team;
  CHECK_MSG(cn::bot_team_start(team, bc, error), error);
  float strays = 0;
  bool lit = false;  // the Allies' engineer armed what he laid
  int64_t now_us = 0;
  constexpr int64_t kStepUs = 10'000, kLongestUs = 90'000'000;
  for (; now_us < kLongestUs && !lit; now_us += kStepUs) {
    gn::sim_advance(net, now_us);
    serve->serve_frame(now_us);
    cn::bot_team_tick(team, now_us);
    for (const auto& seat : team.seats) {
      if (!seat->set_up || !seat->mirror) continue;
      lit = lit || cn::rtcw_seat_of(*seat->c)->work.armed > 0;
      const auto& told = cn::rtcw_client_of(*seat->c)->stream.newest;
      if (!told.valid || !cn::rtcw_plays(told.player)) continue;
      const float* o = told.player.origin;
      const sh::Vec3f at = seat->mirror->s.sv.edicts[size_t(seat->c->slot()) + 1].origin;
      strays = std::max(strays, sh::length(at - sh::Vec3f{o[0], o[1], o[2]}));
    }
  }
  std::string report = cn::bot_team_report(team);
  for (const std::string& line : team.log) report += line + "\n";
  std::array<int, 3> heads{}, engineers{};
  for (const auto& seat : team.seats) {
    CHECK_MSG(seat->set_up && seat->commands > 1000, report);
    const int32_t slot = seat->c->slot();
    if (slot < 0) return;
    CHECK(g3::info_get(serve->rules.seats[size_t(slot)].info, "*bot") == "1");  // the hub's mark
    const int32_t side = serve->rules.seats[size_t(slot)].team;
    CHECK_MSG(side == 1 || side == 2, std::to_string(side));
    if (side != 1 && side != 2) continue;
    ++heads[size_t(side)];
    engineers[size_t(side)] +=
        serve->rules.game.clients[size_t(slot)].stats[gc::kRtcwStatPlayerClass] ==
        gc::kRtcwMpEngineer;
  }
  CHECK_MSG(heads[1] == 2 && heads[2] == 2, report);
  CHECK_MSG(engineers[1] == 1 && engineers[2] == 1, report);
  CHECK_MSG(lit, report);
  CHECK_MSG(strays < 96, std::to_string(strays));
  CHECK(cn::bot_team_stop(team, error));
}
