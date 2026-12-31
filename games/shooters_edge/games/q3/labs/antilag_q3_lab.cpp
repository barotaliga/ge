// LAB `antilag-q3`: does Quake III Arena's server hit whom the shooter saw? A player with the
// lightning gun fires at one who strafes, aiming where his own screen shows him (between the last
// two snapshots, on the clock his commands name), over the simulated network at each ping, with
// `sv_antilag` 0 and 1 (shooter/labs/lag_report.hpp).
//
// ge:summary Lab: lag compensation on Quake III Arena's server: shots that hit, by ping, off and on
// ge:keywords lab antilag lag-compensation q3 sv_antilag ping hit-share lightning
// ge:skill shooter net labs
// ge:test tests/shooters_edge_q3_antilag_test.cpp
#include <cstdint>
#include <memory>
#include <string>

#include "bsp/trace.hpp"
#include "lab/lab.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooter/labs/lag_report.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"

namespace {

namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace gn = ge::net;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr int32_t kStepMs = 5, kClientMs = 10, kSettleMs = 2000;
constexpr int32_t kStock = 200, kWhole = 5000;

// A client and what its screen is drawn from: its last two snapshots.
struct Player {
  gn::Transport socket;
  cn::Q3Join join;
  int32_t came_ms = 0;  // our clock when the newest snapshot came
  int32_t time[2] = {};
  sh::Vec3f other[2];  // the other player's place in each
};

void take_snapshot(Player& p, int32_t now, int other) {
  const auto& stream = p.join.end.stream;
  p.came_ms = now;
  p.time[0] = p.time[1];
  p.other[0] = p.other[1];
  p.time[1] = stream.newest.server_time;
  for (int i = 0; i < stream.newest.entity_count; i++)
    if (const auto& e = stream.entity(stream.newest, i); e.number == other)
      p.other[1] = gc::q3_vec(e.pos.base);
}

// The shooter's command: his screen is a snapshot behind the newest, moving on with his clock, and
// he aims at the other where it draws him.
gc::Q3Command shoot(const Player& p, int32_t now) {
  const gc::Q3PlayerState& ps = p.join.end.stream.newest.player;
  gc::Q3Command move{};
  move.server_time = std::min(p.time[0] + (now - p.came_ms), p.time[1]);
  move.weapon = gc::kQ3LightningGun;
  move.buttons = gc::kQ3ButtonAttack;
  const int32_t gap = p.time[1] - p.time[0];
  const float along =
      gap > 0 ? static_cast<float>(move.server_time - p.time[0]) / static_cast<float>(gap) : 1;
  const sh::Vec3f at = p.other[0] + (p.other[1] - p.other[0]) * along;
  const sh::Vec3f eye = gc::q3_vec(ps.origin) + sh::Vec3f{0, 0, static_cast<float>(ps.view_height)};
  const sh::Vec3f aim = sh::labs::lag_aim(eye, at);
  move.angles[0] = (gc::q3_angle_to_short(aim.x) - ps.delta_angles[0]) & 65535;
  move.angles[1] = (gc::q3_angle_to_short(aim.y) - ps.delta_angles[1]) & 65535;
  return move;
}

gc::Q3Command strafe(const Player& p, int32_t now, int side) {
  gc::Q3Command move{};
  move.server_time = std::min(p.time[0] + (now - p.came_ms), p.time[1]);
  move.weapon = gc::kQ3Machinegun;
  move.angles[1] = -p.join.end.stream.newest.player.delta_angles[1] & 65535;
  move.right_move = static_cast<int8_t>(127 * side);
  return move;
}

sh::labs::LagRun play(int ping_ms, bool on, double seconds) {
  sh::labs::LagRun out;
  const auto map = sh::box_map(sh::labs::kLagBoxes, sh::labs::kLagStarts, &out.error);
  if (map == nullptr) return out;
  ge::bsp::BrushTracer tracer(*map);
  const sv::Q3Collide collide = sv::q3_brush_collide(tracer);
  gn::LinkConditions line;
  line.latency_ms = ping_ms / 2.0;
  gn::SimNetwork net = gn::make_sim_network(1, line);
  const gn::Address at = gn::sim_address(0, 27960);
  gn::Transport socket;
  gn::open_sim_transport(socket, net, at);
  auto serve = std::make_unique<cn::Q3Serve>();
  cn::Q3ServeConfig config;
  config.host.server.max_clients = 2;
  config.rules.max_clients = 2;
  config.rules.frag_limit = 0;
  config.rules.antilag = on ? 1 : 0;
  constexpr const char* kEntities = R"({ "classname" "worldspawn" }
{ "classname" "info_player_deathmatch" "origin" "0 0 32" "angle" "0" }
{ "classname" "info_player_deathmatch" "origin" "400 0 32" "angle" "180" })";
  if (!cn::q3_serve_open(*serve, socket, config, out.error)) return out;
  if (!cn::q3_serve_level(*serve, "course", kEntities, collide, map.get())) {
    out.error = serve->fault;
    return out;
  }
  Player players[2];
  sh::labs::LagStrafe side;
  for (int c = 0; c < 2; c++) {
    gn::open_sim_transport(players[c].socket, net,
                           gn::sim_address(static_cast<uint32_t>(c + 1), 27960));
    cn::Q3ClientConfig cc;
    cc.qport = static_cast<uint16_t>(5000 + c);
    cc.info = std::string("\\name\\") + (c == 0 ? "Ana" : "Ben") + "\\rate\\25000\\snaps\\20";
    cn::q3_join_start(players[c].join, players[c].socket, cc, at, false,
                      static_cast<uint64_t>(c) + 1, int64_t{c} * 100000);  // Ana first: slot 0
  }
  int32_t ready_ms = -1;
  sv::Q3Game& g = *serve->game;
  for (int32_t now = 0; ready_ms < 0 || now < ready_ms + kSettleMs + seconds * 1000;
       now += kStepMs) {
    if (ready_ms < 0 && now > 20000) {
      out.error = "the two players were not in the match after 20 s";
      return out;
    }
    const int64_t us = static_cast<int64_t>(now) * 1000;
    gn::sim_advance(net, us);
    const bool shooting = ready_ms >= 0 && now >= ready_ms + kSettleMs;
    if (ready_ms >= 0) {
      g.clients[0].ps.stats[gc::kQ3StatWeapons] |= 1 << gc::kQ3LightningGun;
      g.clients[0].ps.ammo[gc::kQ3LightningGun] = kStock;
      g.ents[1].health = g.clients[1].ps.stats[gc::kQ3StatHealth] =
          g.clients[1].ps.stats[gc::kQ3StatMaxHealth] = kWhole;
      g.clients[1].ps.origin[0] = sh::labs::kLagFar;  // held on his line against the pushes
      g.clients[1].ps.velocity[0] = 0;
    }
    cn::q3_serve_frame(*serve, us);
    if (shooting) {
      out.shots += kStock - g.clients[0].ps.ammo[gc::kQ3LightningGun];
      out.hits += (kWhole - g.ents[1].health) / gc::q3_arm(gc::kQ3LightningGun).damage;
    }
    for (int c = 0; c < 2; c++) {
      Player& p = players[c];
      cn::q3_join_frame(p.join, us);
      for (const cn::Q3ClientEvent& e : p.join.end.events)
        if (e.kind == cn::Q3ClientEvent::Kind::snapshot) take_snapshot(p, now, 1 - c);
      p.join.end.events.clear();
      if (p.join.end.stage >= cn::Q3ClientStage::primed && now % kClientMs == 0) {
        gc::Q3Command move =
            c == 0 ? shoot(p, now) : strafe(p, now, side(g.clients[1].ps.origin[1]));
        if (!shooting) move.buttons = 0;
        cn::q3_client_move(p.join.end, move, now);
      }
      cn::q3_join_flush(p.join, us);
    }
    if (ready_ms < 0 && players[0].join.end.stage == cn::Q3ClientStage::active &&
        players[1].join.end.stage == cn::Q3ClientStage::active) {
      ready_ms = now;
      for (int c = 0; c < 2; c++)
        for (int k = 0; k < 3; k++) g.clients[c].ps.origin[k] = sh::labs::kLagStarts[c][k];
    }
  }
  return out;
}

void run(gl::Lab& lab) {
  sh::labs::lag_report(lab, "QUAKE III ARENA", "The lightning gun", play,
                       "read games/shooters_edge/games/q3/server/q3_antilag.hpp and run "
                       "tests/shooters_edge_q3_antilag_test.cpp; skill: shooter.");
}

const gl::LabSpec kSpec = {
    "antilag-q3",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Lag compensation on Quake III Arena's server (games/shooters_edge/games/q3/server/q3_antilag)",
    "shooter",
    "Do a player's shots hit whom he saw on a slow line, with sv_antilag off and on?",
    sh::labs::lag_flags(),
    "--seconds=10",
    run};
GE_LAB(kSpec);

}  // namespace
