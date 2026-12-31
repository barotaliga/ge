// ge:summary The served Quake III Arena match's trial: the loop, the scripted clients, the report
// ge:keywords q3 serve trial script clients aim fire late-join leave restart digest
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"

#include <algorithm>
#include <memory>

#include "gen3/oob.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_level.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

namespace shooters_edge::net {
namespace {

namespace gn = ge::net;
namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using ge::shooter::Vec3f;

constexpr uint16_t kPort = 27960;
// The step divides the server's frame and a client's.
constexpr int32_t kStepMs = 5, kClientFrameMs = 10, kLoadMs = 300, kSampleMs = 200;
// The clients stand still at the end, so what is compared is not still on its way.
constexpr int32_t kRestMs = 2000;

struct Peer {
  gn::Address address;
  gn::Transport socket;
  Q3Join join;
  bool started = false, leaving = false;
  int32_t load_until_ms = 0, next_frame_ms = 0;
  int32_t snapshot_ms = 0;  // our clock when the newest snapshot came
  bool was_dead = false;
};

struct Fold {
  uint64_t h = 0xcbf29ce484222325ull;
  void number(int64_t v) {
    for (int i = 0; i < 8; i++) h = (h ^ uint8_t(uint64_t(v) >> (8 * i))) * 0x100000001b3ull;
  }
  void text(std::string_view s) {
    for (const char c : s) h = (h ^ uint8_t(c)) * 0x100000001b3ull;
    number(int64_t(s.size()));
  }
};

int count_lines(std::string_view log, std::string_view word) {
  int n = 0;
  for (size_t at = log.find(word); at != std::string_view::npos; at = log.find(word, at + 1)) n++;
  return n;
}

}  // namespace

Q3Command q3_scripted_move(const Q3ClientEnd& end, int c, int32_t now, int32_t snapshot_ms,
                           bool rest) {
  const Q3Snapshot& snap = end.stream.newest;
  const gc::Q3PlayerState& ps = snap.player;
  Q3Command move = {};
  move.server_time = snap.server_time + (now - snapshot_ms);
  move.weapon = uint8_t(ps.weapon);
  if (rest) return move;
  const Vec3f eye = {ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
  float best = 1e30f;
  Vec3f target;
  for (int i = 0; i < snap.entity_count; i++) {
    const Q3EntityState& e = end.stream.entity(snap, i);
    if (e.type != gc::kQ3KindPlayer || (e.flags & gc::kQ3EfDead)) continue;
    const Vec3f at = {e.pos.base[0], e.pos.base[1], e.pos.base[2]};
    const Vec3f d = at - eye;
    const float far = d.x * d.x + d.y * d.y + d.z * d.z;
    if (far < best) {
      best = far;
      target = at;
    }
  }
  if (ps.stats[gc::kQ3StatHealth] <= 0) {
    // Dead: a press of fire asks to come back.
    move.buttons = (now / 200) % 2 ? gc::kQ3ButtonAttack : 0;
    return move;
  }
  if (best < 1e29f) {
    const Vec3f angles = gc::q3_to_angles(target - eye);
    move.angles[0] = (gc::q3_angle_to_short(angles.x) - ps.delta_angles[0]) & 65535;
    move.angles[1] = (gc::q3_angle_to_short(angles.y) - ps.delta_angles[1]) & 65535;
    // A player just spawned fires only once the button has come up: let go now and then.
    move.buttons = (now / 100) % 10 == 0 ? 0 : gc::kQ3ButtonAttack;
    move.forward_move = best > 200.0f * 200.0f ? 127 : 0;
    move.right_move = int8_t((now / 700 + c) % 2 ? 90 : -90);
  } else {
    move.angles[1] = ((now * 6 + c * 16000) - ps.delta_angles[1]) & 65535;
    move.forward_move = 127;
  }
  return move;
}

Q3ServeTrialReport run_q3_serve_trial(const Q3ServeTrialOptions& options) {
  Q3ServeTrialReport report;
  gn::LinkConditions conditions;
  if (!gn::conditions_preset(options.preset, conditions)) {
    report.error = "no condition preset is named \"" + options.preset + "\"";
    return report;
  }
  const int count = std::clamp(options.clients, 2, 6);
  const int32_t end_ms = int32_t(options.seconds * 1000);
  const int32_t late_ms = options.late_s < 0 ? 0 : int32_t(options.late_s * 1000);
  // A leave or a restart past the end never happens.
  const auto when = [&](double s) {
    return s < 0 || s >= options.seconds ? -1 : int32_t(s * 1000);
  };
  const int32_t leave_ms = when(options.leave_s), restart_ms = when(options.restart_s);

  std::unique_ptr<sv::Q3ScenarioHall> hall;
  sv::Q3Collide hall_collide;
  if (!options.level) {
    hall = sv::q3_scenario_hall(&report.error);
    if (!hall) return report;
    hall_collide = sv::q3_brush_collide(*hall->tracer);
  }

  gn::SimNetwork net = gn::make_sim_network(options.seed * 0x9E3779B9u + 71, conditions);
  const gn::Address server_address = gn::sim_address(0, kPort);
  gn::Transport server_socket;
  gn::open_sim_transport(server_socket, net, server_address);

  auto serve = std::make_unique<Q3Serve>();
  Q3ServeConfig config;
  config.host.protocol = options.protocol;
  config.host.server.max_clients = count;
  config.host.server.seed = options.seed * 2654435761u + 5;
  config.host.node_seed = options.seed * 7919ull + 3;
  config.seed = options.seed;
  config.rules.frag_limit = 0;
  if (!q3_serve_open(*serve, server_socket, config, report.error)) return report;
  const bool begun = options.level ? q3_serve_start(*serve, *options.level)
                                   : q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                                                    hall_collide, &hall->map);
  if (!begun) {
    report.error = "the rules could not start on the level: " + serve->fault;
    return report;
  }
  report.ok = true;

  std::vector<std::unique_ptr<Peer>> peers;
  report.clients.resize(size_t(count));
  report.seen.resize(size_t(count));
  report.score.resize(size_t(count));
  for (int c = 0; c < count; c++) {
    peers.push_back(std::make_unique<Peer>());
    Peer& peer = *peers.back();
    peer.address = gn::sim_address(uint32_t(c + 1), kPort);
    gn::open_sim_transport(peer.socket, net, peer.address);
    report.clients[size_t(c)].name = "Player" + std::to_string(c + 1);
  }
  const auto start = [&](int c, int64_t now_us) {
    Peer& peer = *peers[size_t(c)];
    Q3ClientConfig cc;
    cc.qport = uint16_t(5000 + c);
    cc.info = "\\name\\" + report.clients[size_t(c)].name + "\\rate\\25000\\snaps\\20";
    cc.resend_ms = 600;
    q3_join_start(peer.join, peer.socket, cc, server_address, c % 2 == 0,
                  options.seed * 104729ull + uint64_t(c), now_us);
    peer.started = true;
  };

  bool restarted = false;
  for (int32_t now = 0; now <= end_ms; now += kStepMs) {
    const int64_t now_us = int64_t(now) * 1000;
    gn::sim_advance(net, now_us);

    if (restart_ms >= 0 && !restarted && now >= restart_ms) {
      restarted = true;
      q3_serve_console(*serve, "map_restart 0");
    }
    q3_serve_frame(*serve, now_us);

    for (int c = 0; c < count; c++) {
      Peer& peer = *peers[size_t(c)];
      Q3ServeTrialClient& told = report.clients[size_t(c)];
      if (!peer.started) {
        if (c == count - 1 && now < late_ms) continue;
        start(c, now_us);
      }
      if (told.left) continue;
      Q3ClientEnd& end = peer.join.end;
      q3_join_frame(peer.join, now_us);
      for (const Q3ClientEvent& e : end.events) {
        switch (e.kind) {
          case Q3ClientEvent::Kind::game_state:
            peer.load_until_ms = now + kLoadMs;
            break;
          case Q3ClientEvent::Kind::snapshot: {
            const Q3Snapshot& snap = end.stream.newest;
            peer.snapshot_ms = now;
            told.entities_seen += uint64_t(snap.entity_count);
            told.most_entities = std::max(told.most_entities, snap.entity_count);
            const bool dead = snap.player.stats[gc::kQ3StatHealth] <= 0;
            if (dead && !peer.was_dead) told.deaths++;
            peer.was_dead = dead;
            break;
          }
          case Q3ClientEvent::Kind::command:
            told.commands++;
            if (e.text.substr(0, 11) == "map_restart") told.restarts_told++;
            break;
          case Q3ClientEvent::Kind::refused:
          case Q3ClientEvent::Kind::fetched:
          case Q3ClientEvent::Kind::unfetched:
          case Q3ClientEvent::Kind::printed:
          case Q3ClientEvent::Kind::dropped:
            break;
        }
      }
      end.events.clear();
      if (c == 1 && leave_ms >= 0 && now >= leave_ms) {
        q3_client_disconnect(end, now);
        q3_join_flush(peer.join, now_us);
        told.left = true;
        continue;
      }
      if (end.stage >= Q3ClientStage::primed && now >= peer.load_until_ms &&
          now >= peer.next_frame_ms) {
        peer.next_frame_ms = now + kClientFrameMs;
        q3_client_move(end, q3_scripted_move(end, c, now, peer.snapshot_ms, now > end_ms - kRestMs),
                       now);
      }
      if (told.active_s < 0 && end.stage == Q3ClientStage::active) told.active_s = now / 1000.0;
      q3_join_flush(peer.join, now_us);
    }

    if (now % kSampleMs == 0) {
      report.sample_s.push_back(now / 1000.0);
      int linked = 0;
      for (int n = 0; n < serve->game->level.entity_count; n++)
        if (serve->game->ents[n].r.linked) linked++;
      report.linked.push_back(linked);
      for (int c = 0; c < count; c++) {
        const Q3ClientEnd& end = peers[size_t(c)]->join.end;
        const bool in = end.stage == Q3ClientStage::active && !report.clients[size_t(c)].left;
        report.seen[size_t(c)].push_back(in ? end.stream.newest.entity_count : 0);
        report.score[size_t(c)].push_back(in ? end.stream.newest.player.persistant[gc::kQ3PersScore]
                                             : 0);
      }
    }
  }

  // THE REPORT.
  const sv::Q3Game& g = *serve->game;
  Fold fold;
  report.frames = serve->frames;
  report.snapshots = serve->snapshots;
  report.entities_sent = serve->entities_sent;
  report.kept_back = serve->entities_kept_back;
  report.restarts = serve->restarts;
  report.level_time = serve->time;
  report.kills = count_lines(g.log, "Kill:");
  report.items = count_lines(g.log, "Item:");
  report.asked = serve->asked;
  report.fault = serve->fault;
  for (int n = 0; n < g.level.entity_count; n++)
    if (g.ents[n].r.linked) report.entities_linked++;
  if (!report.fault.empty()) report.faults++;
  if (restart_ms >= 0 && report.restarts != 1) report.faults++;
  for (int c = 0; c < count; c++) {
    const Peer& peer = *peers[size_t(c)];
    const Q3ClientEnd& end = peer.join.end;
    Q3ServeTrialClient& told = report.clients[size_t(c)];
    told.carried = q3_join_carried(peer.join);
    told.active = end.stage == Q3ClientStage::active && !told.left;
    told.snapshots = end.snapshots;
    told.deltas = end.snapshots_delta;
    told.thrown = end.snapshots_thrown;
    told.moves = end.moves_out;
    told.bytes_in = peer.socket.received_bytes;
    told.bytes_out = peer.socket.sent_bytes;
    told.score = end.stream.newest.player.persistant[gc::kQ3PersScore];
    if (told.left) {
      // The rules heard it leave: nobody of its name is in the match.
      for (int n = 0; n < g.set.max_clients; n++)
        if (g.clients[n].pers.connected != sv::Q3Connected::no &&
            g.clients[n].pers.name == told.name)
          report.faults++;
    }
    // The slot the server gave it (the order connects landed in), by its address.
    int slot = -1;
    for (size_t n = 0; n < serve->host.end.slots.size(); n++)
      if (serve->host.end.slots[n].state >= Q3SlotState::connected &&
          serve->host.end.slots[n].address == peer.address)
        slot = int(n);
    if (slot < 0 && !told.left) report.faults++;
    if (slot >= 0) told.server_score = g.clients[slot].ps.persistant[gc::kQ3PersScore];
    if (!told.left) {
      for (int i = 0; i < ge::gen3::kConfigStrings; i++)
        if (end.stream.game.strings[size_t(i)] != serve->host.end.game.strings[size_t(i)])
          told.texts_differ++;
      if (!told.active || told.texts_differ != 0) report.faults++;
      // A snapshot may still be on its way: the score a client knows trails by one at most.
      if (told.score > told.server_score || told.score < told.server_score - 1) report.faults++;
      if (restart_ms >= 0 && told.restarts_told != 1) report.faults++;
    }
    for (const int64_t v : {int64_t(told.carried), int64_t(told.active), int64_t(told.snapshots),
                            int64_t(told.deltas), int64_t(told.entities_seen), int64_t(told.score),
                            int64_t(told.deaths), int64_t(told.commands), int64_t(told.bytes_in),
                            int64_t(told.bytes_out), int64_t(told.texts_differ)})
      fold.number(v);
  }
  for (const int64_t v :
       {int64_t(report.frames), int64_t(report.snapshots), int64_t(report.entities_sent),
        int64_t(report.kills), int64_t(report.items), int64_t(report.level_time)})
    fold.number(v);
  fold.text(g.log);
  report.digest = fold.h;
  return report;
}

}  // namespace shooters_edge::net
