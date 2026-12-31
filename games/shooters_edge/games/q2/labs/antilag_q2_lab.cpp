// LAB `antilag-q2`: does Quake II's server hit whom the shooter saw? A player with the railgun
// fires at one who strafes, aiming where the newest frame he has shows him, over the simulated
// network at each ping, with `sv_antilag` 0 and 1 (shooter/labs/lag_report.hpp).
//
// ge:summary Lab: lag compensation on Quake II's server: shots that hit, by ping, off and on
// ge:keywords lab antilag lag-compensation q2 sv_antilag ping hit-share railgun
// ge:skill shooter net labs
// ge:test tests/shooters_edge_q2_net_ours_test.cpp
#include <cstdint>
#include <memory>
#include <string>

#include "lab/lab.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooter/labs/lag_report.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace {

namespace cn = shooters_edge::net;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr int64_t kTickUs = 13000;
constexpr int kSettleTicks = 300;  // the railgun up
constexpr int kStock = 100;
constexpr float kWhole = 5000, kEye = 22;

sh::Vec3f place(const sv::Q2Player& p) {
  const int32_t* o = p.move.origin;
  return {static_cast<float>(o[0]) / 8, static_cast<float>(o[1]) / 8, static_cast<float>(o[2]) / 8};
}

void put(sv::Q2Player& p, sh::Vec3f at) {
  for (int k = 0; k < 3; k++) {
    p.move.origin[k] = static_cast<int32_t>(at[k] * 8);
    p.move.velocity[k] = 0;
  }
}

sh::labs::LagRun play(int ping_ms, bool on, double seconds) {
  sh::labs::LagRun out;
  auto map = sh::box_map(sh::labs::kLagBoxes, sh::labs::kLagStarts, &out.error);
  if (map == nullptr) return out;
  sv::RulesRunner rules = sv::q2_runner(sv::make_q2_server({}));
  rules.console("deathmatch 1");
  sv::MapSpec spec;
  spec.name = "course";
  spec.brushes = map;
  if (!rules.start(spec, out.error)) return out;
  gn::LinkConditions line;
  line.latency_ms = ping_ms / 2.0;
  gn::SimNetwork net = gn::make_sim_network(1, line);
  gn::Transport socket, ends[2];
  gn::open_sim_transport(socket, net, gn::sim_address(0, cn::kPortQ2));
  auto server = std::make_unique<cn::Q2NetServer>();
  cn::Q2NetConfig cfg;
  cfg.antilag = on ? 1 : 0;
  cfg.antilag_exact = true;  // he aims at the very frame
  if (!cn::q2_net_start(*server, rules, socket, cfg, out.error)) return out;
  sv::Q2Server& s = *sv::q2_of(rules);
  auto clients = std::make_unique<cn::Q2ClientEnd[]>(2);
  int64_t now = 0;
  sh::labs::LagStrafe strafe;
  bool shooting = false;
  for (int c = 0; c < 2; c++) {
    gn::open_sim_transport(ends[c], net, gn::sim_address(static_cast<uint32_t>(c + 1), 27901));
    cn::Q2ClientConfig cc;
    cc.name = c == 0 ? "Ana" : "Ben";
    cc.qport = static_cast<uint16_t>(100 + c);
    cc.hand = 2;  // held in the middle, so the line leaves from under the eye
    cc.brain = [&, c](int) {
      sh::MoveCmd m;
      if (c == 1) {
        m.side = static_cast<int16_t>(300 * strafe(place(s.players[1]).y));
        return m;
      }
      const auto& seen = cn::q2_demo(clients[0]).state.entities;
      if (seen.size() > 2 && seen[2].present)  // Ben: slot 1's entity
        m.angles =
            sh::labs::lag_aim(place(s.players[0]) + sh::Vec3f{0, 0, kEye - 8}, seen[2].origin);
      if (shooting) m.buttons = sh::kButtonAttack;
      return m;
    };
    cn::q2_client_start(clients[c], ends[c], gn::sim_address(0, cn::kPortQ2), cc, 0);
    // Ana is in before Ben asks: slot 0.
    for (int i = 0; i < 1500 && clients[c].stage != cn::ClientStage::active; i++) {
      now += kTickUs;
      gn::sim_advance(net, now);
      for (int e = 0; e <= c; e++) cn::q2_client_tick(clients[e], now);
      cn::q2_net_frame(*server, now);
    }
    if (clients[c].stage != cn::ClientStage::active) {
      out.error = "a player was not in the match after 20 s";
      return out;
    }
    put(s.players[c], sh::labs::kLagStarts[c] + sh::Vec3f{0, 200, 0});  // off the starts
  }
  for (int c = 0; c < 2; c++) put(s.players[c], sh::labs::kLagStarts[c]);
  const int gun = static_cast<int>(sv::SqWeapon::railgun);
  const sv::SqWeaponRow& row = sv::kSqWeapons[gun];
  const int kind = static_cast<int>(row.ammo);
  s.players[0].body.counts[sv::sq_item(row.item)] = 1;
  s.players[0].body.ammo[kind] = kStock;
  rules.client_command(0, std::string("use ") + row.name);
  const int ticks = kSettleTicks + static_cast<int>(seconds * 1e6 / static_cast<double>(kTickUs));
  for (int i = 0; i < ticks; i++) {
    shooting = i >= kSettleTicks;
    s.players[0].body.ammo[kind] = kStock;
    s.players[1].health = kWhole;
    s.players[1].move.origin[0] = static_cast<int32_t>(sh::labs::kLagFar * 8);  // held on his line
    s.players[1].move.velocity[0] = 0;
    now += kTickUs;
    gn::sim_advance(net, now);
    for (int c = 0; c < 2; c++) cn::q2_client_tick(clients[c], now);
    cn::q2_net_frame(*server, now);
    if (s.players[0].body.ammo[kind] < kStock) out.shots++;
    if (s.players[1].health < kWhole) out.hits++;
  }
  return out;
}

void run(gl::Lab& lab) {
  sh::labs::lag_report(
      lab, "QUAKE II", "The railgun", play,
      "read lag_place in games/shooters_edge/games/q2/net/q2_net_server_frames.cpp and "
      "run tests/shooters_edge_q2_net_ours_test.cpp; skill: shooter.");
}

const gl::LabSpec kSpec = {
    "antilag-q2",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Lag compensation on Quake II's server (games/shooters_edge/games/q2/net)",
    "shooter",
    "Do a player's shots hit whom he saw on a slow line, with sv_antilag off and on?",
    sh::labs::lag_flags(),
    "--seconds=20",
    run};
GE_LAB(kSpec);

}  // namespace
