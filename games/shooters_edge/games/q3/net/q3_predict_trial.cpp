// One predicting client on a host over the simulated network (q3_predict_trial.hpp).
//
// ge:summary The Quake III Arena prediction trial: the scripted run, the shove, the measures
// ge:keywords q3 prediction trial script shove truth behind digest
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_predict_test.cpp
#include "shooters_edge/games/q3/net/q3_predict_trial.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "core/math.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_predict.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;
namespace gc = ge::classic;

namespace {

constexpr uint16_t kPort = 27960;
constexpr int32_t kStepMs = 2, kFrameMs = 8, kServerFrameMs = 50, kLoadMs = 200;
constexpr float kRest = 24.125f;  // a standing player's origin over a floor at 0

// The script's wish at `now`: mostly forward, a side held by turns, a slow turn, a jump every
// 1.3 s held for 100 ms.
gc::Q3Command wish(int32_t now) {
  gc::Q3Command c = {};
  c.server_time = now;
  c.weapon = gc::kQ3Machinegun;
  c.forward_move = 127;
  const int32_t phase = (now / 900) % 4;
  c.right_move = int8_t(phase == 1 ? 127 : phase == 3 ? -127 : 0);
  c.angles[1] = (now * 6) & 0xFFFF;
  c.up_move = int8_t(now % 1300 < 100 ? 127 : 0);
  return c;
}

struct Fold {
  uint64_t h = 0xcbf29ce484222325ull;
  void number(int64_t v) {
    for (int i = 0; i < 8; i++) h = (h ^ uint8_t(uint64_t(v) >> (8 * i))) * 0x100000001b3ull;
  }
  void real(float v) { number(int64_t(std::lround(double(v) * 1024.0))); }
};

}  // namespace

Q3PredictTrialReport run_q3_predict_trial(const Q3PredictTrialOptions& options) {
  Q3PredictTrialReport report;
  gn::LinkConditions conditions;
  if (!gn::conditions_preset(options.preset, conditions)) {
    report.error = "no condition preset is named \"" + options.preset + "\"";
    return report;
  }
  const int32_t end_ms = int32_t(options.seconds * 1000);
  const int32_t shove_ms = options.shove_s < 0 ? -1 : int32_t(options.shove_s * 1000);
  const int32_t put_ms = options.put_s < 0 ? -1 : int32_t(options.put_s * 1000);

  gn::SimNetwork net = gn::make_sim_network(options.seed * 0x9E3779B9u + 53, conditions);
  const gn::Address server_address = gn::sim_address(0, kPort);
  const gn::Address client_address = gn::sim_address(1, kPort);
  gn::Transport server_socket, client_socket;
  gn::open_sim_transport(server_socket, net, server_address);
  gn::open_sim_transport(client_socket, net, client_address);

  const gc::Q3World world = gc::q3_flat_world();
  Q3Host host;
  Q3HostConfig config;
  config.protocol = "classic";
  config.server.max_clients = 1;
  config.server.seed = options.seed * 2654435761u + 9;
  if (!q3_host_open(host, server_socket, config, report.error)) return report;
  host.end.game.strings[kQ3CsServerInfo] = "\\sv_hostname\\predict\\mapname\\flat\\protocol\\68";
  host.end.game.strings[kQ3CsSystemInfo] = "\\sv_serverid\\77\\sv_pure\\0";
  q3_server_level(host.end, 77);
  report.ok = true;

  gc::Q3PlayerState player = gc::q3_spawn_state({0, 0, kRest});
  bool in_game = false, shoved = false, put = false;
  ge::shooter::Vec3f drawn_last;
  bool drew = false;
  // Where the server put the player after the move made at each time.
  std::map<int32_t, std::pair<float, float>> truth;

  Q3Join join;
  Q3ClientConfig cc;
  cc.qport = 4242;
  cc.info = "\\name\\Ahead\\rate\\25000\\snaps\\20";
  cc.resend_ms = 600;
  q3_join_start(join, client_socket, cc, server_address, false, 1, 0);
  Q3Predict predict;
  predict.world = world;
  predict.off = !options.predict;
  predict.smooth.off = !options.smooth;
  int32_t load_until_ms = 0, last_frame_ms = 0, newest_move_ms = 0;
  int64_t frames = 0, replayed = 0, measured = 0;
  double behind_sum = 0;

  int32_t next_server_frame_ms = 0;
  for (int32_t now = 0; now <= end_ms; now += kStepMs) {
    const int64_t now_us = int64_t(now) * 1000;
    gn::sim_advance(net, now_us);

    // THE SERVER: every move sent is run on the game's move.
    q3_host_frame(host, now_us);
    for (const Q3ServerEvent& e : host.end.events) {
      switch (e.kind) {
        case Q3ServerEvent::Kind::connected:
          player = gc::q3_spawn_state({0, 0, kRest});
          in_game = false;
          break;
        case Q3ServerEvent::Kind::tail:
          break;
        case Q3ServerEvent::Kind::began:
          in_game = true;
          [[fallthrough]];
        case Q3ServerEvent::Kind::move: {
          if (shove_ms >= 0 && !shoved && e.move.server_time >= shove_ms) {
            shoved = true;
            player.velocity[0] += options.shove_speed;
            player.velocity[2] += options.shove_speed * 0.5f;
          }
          if (put_ms >= 0 && !put && e.move.server_time >= put_ms) {
            put = true;
            player.origin[0] += options.put_units;
            player.entity_flags ^= gc::kQ3EfTeleportBit;
          }
          const int32_t events_before = player.event_sequence;
          gc::Q3Move move;
          move.cmd = e.move;
          gc::q3_move(player, move, world);
          for (int32_t n = events_before; n < player.event_sequence; n++) {
            report.events_server++;
            if (player.events[size_t(n & (gc::kQ3MaxPlayerEvents - 1))] == gc::kQ3EvJump)
              report.jumps_server++;
          }
          truth[e.move.server_time] = {player.origin[0], player.origin[1]};
          break;
        }
        case Q3ServerEvent::Kind::dropped:
          in_game = false;
          break;
        case Q3ServerEvent::Kind::command:
        case Q3ServerEvent::Kind::info_changed:
          break;
      }
    }
    host.end.events.clear();
    // The server's frame: the first step at or past each 50 ms.
    const bool server_frame_due = now >= next_server_frame_ms;
    if (server_frame_due) next_server_frame_ms += kServerFrameMs;
    if (server_frame_due && in_game && q3_server_snapshot_due(host.end, 0, now)) {
      const uint8_t areas[1] = {0xFE};
      Q3SnapshotOut snap;
      snap.server_time = now;
      snap.areas = areas;
      snap.player = &player;
      q3_server_snapshot(host.end, 0, snap, now);
    }
    q3_host_flush(host, now_us);

    // THE CLIENT: a move and a drawn frame every 8 ms.
    Q3ClientEnd& end = join.end;
    q3_join_frame(join, now_us);
    for (const Q3ClientEvent& e : end.events)
      if (e.kind == Q3ClientEvent::Kind::game_state) load_until_ms = now + kLoadMs;
    end.events.clear();
    if (now % kFrameMs != 0) continue;
    if (end.stage >= Q3ClientStage::primed && now >= load_until_ms) {
      q3_client_move(end, wish(now), now);
      newest_move_ms = now;
    }
    q3_join_flush(join, now_us);
    ge::shooter::Vec3f drawn;
    const double dt = (now - last_frame_ms) / 1000.0;
    last_frame_ms = now;
    if (end.stage != Q3ClientStage::active || !q3_predict_step(predict, end, dt, drawn)) continue;
    frames++;
    replayed += predict.replayed;
    for (const Q3PredictedEvent& e : predict.events) {
      report.events_heard++;
      if (e.event == gc::kQ3EvJump) report.jumps_heard++;
    }
    if (shove_ms >= 0 && now < shove_ms) report.misses_before_shove = predict.misses;
    // The newest move's own truth is what the server would answer once it has run it: run the
    // server's state on through the moves in flight, which only this trial can do.
    gc::Q3PlayerState ahead = player;
    for (int32_t n = std::max(1, end.move_number - kQ3MovesHeld + 1); n <= end.move_number; n++) {
      const gc::Q3Command& held = end.moves[size_t(n & (kQ3MovesHeld - 1))];
      if (held.server_time <= ahead.command_time || held.server_time > newest_move_ms) continue;
      gc::Q3Move move;
      move.cmd = held;
      gc::q3_move(ahead, move, world);
    }
    const double behind =
        ge::core::hypot(double(drawn.x - ahead.origin[0]), double(drawn.y - ahead.origin[1]));
    const float cx = predict.smooth.correction.x, cy = predict.smooth.correction.y,
                cz = predict.smooth.correction.z;
    report.s.push_back(now / 1000.0);
    report.drawn_x.push_back(drawn.x);
    report.drawn_y.push_back(drawn.y);
    report.server_x.push_back(end.stream.newest.player.origin[0]);
    report.truth_x.push_back(ahead.origin[0]);
    report.truth_y.push_back(ahead.origin[1]);
    report.behind.push_back(behind);
    report.correction.push_back(std::sqrt(double(cx * cx + cy * cy + cz * cz)));
    const bool near_shove = shove_ms >= 0 && now >= shove_ms && now < shove_ms + 500;
    const bool near_put = put_ms >= 0 && now >= put_ms && now < put_ms + 500;
    if (near_put) {
      report.put_glide = std::max(report.put_glide, report.correction.back());
      if (drew)
        report.put_stride = std::max(
            report.put_stride,
            ge::core::hypot(double(drawn.x - drawn_last.x), double(drawn.y - drawn_last.y)));
    }
    drawn_last = drawn;
    drew = true;
    if (now >= 1000 && !near_shove && !near_put) {
      measured++;
      behind_sum += behind;
      report.behind_most = std::max(report.behind_most, behind);
    }
  }

  report.answers = predict.answers;
  report.misses = predict.misses;
  report.puts = predict.puts;
  report.worst_miss = predict.worst_miss;
  report.replayed_mean_x100 = frames > 0 ? int(replayed * 100 / frames) : 0;
  report.behind_mean = measured > 0 ? behind_sum / double(measured) : 0;
  Fold fold;
  for (const int64_t v : {report.answers, report.misses, int64_t(report.events_server),
                          int64_t(report.events_heard), int64_t(frames), replayed})
    fold.number(v);
  fold.real(player.origin[0]);
  fold.real(player.origin[1]);
  fold.real(predict.state.origin[0]);
  fold.real(predict.state.origin[1]);
  report.digest = fold.h;
  return report;
}

}  // namespace shooters_edge::net
