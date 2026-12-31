// LAB `antilag-q1`: does Quake's server hit whom the shooter saw? A player with the lightning gun
// fires at one who strafes, aiming where the newest packet he has shows him, over the simulated
// network at each ping, with `sv_antilag` 0 and 1 (shooter/labs/lag_report.hpp).
//
// ge:summary Lab: lag compensation on Quake's server: shots that hit, by ping, off and on
// ge:keywords lab antilag lag-compensation q1 qw sv_antilag ping hit-share lightning
// ge:skill shooter net labs
// ge:test tests/shooters_edge_qw_server_play_test.cpp
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/labs/lag_report.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/sim/arena.hpp"

namespace {

namespace cn = shooters_edge::net;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace pg = ge::quakec;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr int64_t kTickUs = 13000;
constexpr int kSettleTicks = 150;
constexpr float kStock = 100, kWhole = 5000, kBolt = 16;  // the bolt leaves this over his middle
constexpr float kLightning = 64;                          // its bit in the items held

sh::labs::LagRun play(int ping_ms, bool on, double seconds) {
  sh::labs::LagRun out;
  pg::Progs progs;
  if (!sv::baseline_mod(progs, out.error)) return out;
  sv::QcServerOptions options;
  options.loop.max_edicts = 512;
  auto qc = sv::make_qc_server(progs, options, out.error);
  if (qc == nullptr) return out;
  sv::server_command(*qc, "localinfo rules q1");
  sv::server_command(*qc, "deathmatch 1");
  for (const std::string& line :
       shooters_edge::profiles::arsenal_lines(shooters_edge::profiles::kQ1Arsenal))
    sv::server_command(*qc, line);
  std::vector<sh::Brush> brushes;
  for (const sh::RangeBox& b : sh::labs::kLagBoxes)
    brushes.push_back(shooters_edge::sim::box_brush(b.lo, b.hi));
  const sh::ModelData course = sh::build_brush_model(brushes);
  sv::MapSpec map;
  map.name = "course";
  map.models = {course.model()};
  map.entities = R"({ "classname" "worldspawn" }
{ "classname" "info_player_start" "origin" "0 0 24" }
{ "classname" "info_player_deathmatch" "origin" "0 0 24" }
{ "classname" "info_player_deathmatch" "origin" "400 0 24" })";
  if (!sv::load_map(*qc, map, out.error)) return out;
  gn::LinkConditions line;
  line.latency_ms = ping_ms / 2.0;
  gn::SimNetwork net = gn::make_sim_network(1, line);
  gn::Transport socket, ends[2];
  gn::open_sim_transport(socket, net, gn::sim_address(0, cn::kPortServer));
  const sv::RulesRunner rules = sv::qc_runner_over(*qc);
  auto server = std::make_unique<cn::QwServer>();
  cn::ServerConfig cfg;
  cfg.antilag = on ? 1 : 0;
  cfg.antilag_exact = true;  // he aims at the very frame
  if (!cn::qw_start(*server, rules, socket, cfg, out.error)) return out;
  auto clients = std::make_unique<cn::QwClientEnd[]>(2);
  int64_t now = 0;
  sh::labs::LagStrafe strafe;
  bool shooting = false, choosing = false;
  const auto tick = [&](int count) {
    now += kTickUs;
    gn::sim_advance(net, now);
    for (int c = 0; c < count; c++) cn::client_tick(clients[c], now);
    cn::qw_frame(*server, now);
  };
  for (int c = 0; c < 2; c++) {
    gn::open_sim_transport(ends[c], net,
                           gn::sim_address(static_cast<uint32_t>(c + 1), cn::kPortClient));
    cn::ClientConfig cc;
    cc.name = c == 0 ? "Ana" : "Ben";
    cc.qport = static_cast<uint16_t>(100 + c);
    cc.seed = c + 1;
    cc.brain = [&, c](int) {
      sh::MoveCmd m;
      if (c == 1) {
        m.side = static_cast<int16_t>(320 * strafe(qc->sv.edicts[2].origin.y));
        return m;
      }
      if (clients[0].player_seen[1])
        m.angles = sh::labs::lag_aim(sh::labs::kLagShooter + sh::Vec3f{0, 0, kBolt},
                                     clients[0].players[1].origin);
      if (choosing) m.impulse = 8;
      if (shooting) m.buttons = sh::kButtonAttack;
      return m;
    };
    cn::client_start(clients[c], ends[c], gn::sim_address(0, cn::kPortServer), cc, 0);
    // Ana is in before Ben asks: slot 0.
    for (int i = 0; i < 1500 && clients[c].stage != cn::ClientStage::active; i++) tick(c + 1);
    if (clients[c].stage != cn::ClientStage::active) {
      out.error = "a player was not in the match after 20 s";
      return out;
    }
  }
  const auto field = [&](int e, const char* name) -> uint32_t& {
    const pg::Def* d = pg::find_field(progs, name);
    return pg::entity_field(qc->q.vm, e, d == nullptr ? 0 : static_cast<int>(d->offset))[0];
  };
  for (int c = 0; c < 2; c++) sh::set_origin(qc->sv, c + 1, sh::labs::kLagStarts[c]);
  const int ticks = kSettleTicks + static_cast<int>(seconds * 1e6 / static_cast<double>(kTickUs));
  for (int i = 0; i < ticks; i++) {
    choosing = i > 20 && i < 40;
    shooting = i >= kSettleTicks;
    shooters_edge::sim::enter_qc(qc->q, qc->sv);
    const float held = pg::as_float(field(1, "items"));
    if ((static_cast<int>(held) & static_cast<int>(kLightning)) == 0)
      field(1, "items") = pg::as_word(held + kLightning);
    field(1, "ammo_cells") = pg::as_word(kStock);
    field(1, "health") = pg::as_word(kStock);
    field(2, "health") = pg::as_word(kWhole);
    shooters_edge::sim::leave_qc(qc->q);
    sh::Edict& target = qc->sv.edicts[2];  // held on his line against the pushes
    target.velocity.x = 0;
    sh::set_origin(qc->sv, 2, {sh::labs::kLagFar, target.origin.y, target.origin.z});
    tick(2);
    if (pg::as_float(field(1, "ammo_cells")) < kStock) out.shots++;
    if (pg::as_float(field(2, "health")) < kWhole) out.hits++;
  }
  return out;
}

void run(gl::Lab& lab) {
  sh::labs::lag_report(
      lab, "QUAKE", "The lightning gun", play,
      "read lag_move in games/shooters_edge/games/q1/net/qw_server_read.cpp and run "
      "tests/shooters_edge_qw_server_play_test.cpp; skill: shooter.");
}

const gl::LabSpec kSpec = {
    "antilag-q1",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Lag compensation on Quake's server (games/shooters_edge/games/q1/net)",
    "shooter",
    "Do a player's shots hit whom he saw on a slow line, with sv_antilag off and on?",
    sh::labs::lag_flags(),
    "--seconds=10",
    run};
GE_LAB(kSpec);

}  // namespace
