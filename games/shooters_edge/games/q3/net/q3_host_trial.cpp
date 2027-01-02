// One host with both kinds of client on the simulated network (q3_host_trial.hpp).
//
// ge:summary The Quake III Arena host trial: native and classic clients on one port, scripted
// ge:keywords q3 host trial script native classic refused carried digest
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_host_test.cpp
#include "shooters_edge/games/q3/net/q3_host_trial.hpp"

#include <algorithm>
#include <memory>
#include <string_view>

#include "gen3/oob.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"

namespace shooters_edge::net {

namespace gn = ge::net;

namespace {

constexpr uint16_t kPort = 27960;
constexpr int32_t kStepMs = 5, kServerFrameMs = 50, kLoadMs = 300, kSampleMs = 100;
constexpr std::string_view kTick = "print \"tick ", kSay = "say line ";

struct Peer {
  gn::Address address;
  gn::Transport socket;
  Q3Join join;
  int32_t load_until_ms = 0, next_say_ms = 0, say = 0, next_print = 1;
  uint64_t sampled_in = 0;
};

struct Fold {
  uint64_t h = 0xcbf29ce484222325ull;
  void number(int64_t v) {
    for (int i = 0; i < 8; i++) h = (h ^ uint8_t(uint64_t(v) >> (8 * i))) * 0x100000001b3ull;
  }
};

// The number after `prefix` in `text`, or -1 when `text` does not begin with it.
int32_t numbered(std::string_view text, std::string_view prefix) {
  if (text.substr(0, prefix.size()) != prefix) return -1;
  return ge::gen3::packet_number(text.substr(prefix.size()));
}

}  // namespace

Q3HostTrialReport run_q3_host_trial(const Q3HostTrialOptions& options) {
  Q3HostTrialReport report;
  gn::LinkConditions conditions;
  if (!gn::conditions_preset(options.preset, conditions)) {
    report.error = "no condition preset is named \"" + options.preset + "\"";
    return report;
  }
  const int natives = std::clamp(options.native_clients, 0, 4);
  const int classics = std::clamp(options.classic_clients, 0, 4);
  const int count = natives + classics;
  const int32_t end_ms = int32_t(options.seconds * 1000);

  gn::SimNetwork net = gn::make_sim_network(options.seed * 0x9E3779B9u + 31, conditions);
  const gn::Address server_address = gn::sim_address(0, kPort);
  gn::Transport server_socket;
  gn::open_sim_transport(server_socket, net, server_address);

  Q3Host host;
  Q3HostConfig config;
  config.protocol = options.protocol;
  config.node_seed = options.seed * 7919ull + 5;
  config.server.max_clients = std::max(count, 1);
  config.server.seed = options.seed * 2654435761u + 3;
  config.server.flood_protect = false;  // the script talks faster than a person
  if (!q3_host_open(host, server_socket, config, report.error)) return report;
  report.ok = true;
  Q3GameState& game = host.end.game;
  game.strings[kQ3CsServerInfo] = "\\sv_hostname\\one port\\mapname\\q3host\\protocol\\68";
  game.strings[kQ3CsSystemInfo] = "\\sv_serverid\\4242\\sv_pure\\0";
  q3_server_level(host.end, 4242);

  std::vector<Q3PlayerState> players(size_t(config.server.max_clients));
  std::vector<bool> in_game(size_t(config.server.max_clients), false);
  std::vector<int32_t> said(size_t(config.server.max_clients), 0);

  std::vector<std::unique_ptr<Peer>> peers;
  report.clients.resize(size_t(count));
  for (int c = 0; c < count; c++) {
    Peer& peer = *peers.emplace_back(std::make_unique<Peer>());
    peer.address = gn::sim_address(uint32_t(1 + c), kPort);
    gn::open_sim_transport(peer.socket, net, peer.address);
    Q3HostTrialClient& told = report.clients[size_t(c)];
    told.asked_native = c < natives;
    told.other_version = c < std::min(options.other_version, natives);
    Q3ClientConfig cc;
    cc.qport = uint16_t(41000 + c * 11);
    cc.info = "\\name\\Port" + std::to_string(c) + "\\rate\\25000\\snaps\\20";
    cc.resend_ms = 600;
    q3_join_start(peer.join, peer.socket, cc, server_address, told.asked_native,
                  options.seed * 104729ull + uint64_t(c), 0);
    // A client of another version asks with that version's number.
    if (told.other_version)
      peer.join.end.config.ask = "native" + std::to_string(kNativeVersion + 1);
  }
  const auto peer_at = [&](const gn::Address& address) -> int {
    for (int c = 0; c < count; c++)
      if (peers[size_t(c)]->address == address) return c;
    return -1;
  };

  int32_t next_tick_ms = 500, tick = 0;
  std::vector<Q3EntityState> seen;
  int32_t next_server_frame_ms = 0;
  for (int32_t now = 0; now <= end_ms; now += kStepMs) {
    const int64_t now_us = int64_t(now) * 1000;
    gn::sim_advance(net, now_us);

    // THE SERVER.
    if (options.forget_numbers)
      for (auto& challenge : host.end.challenges) challenge = {};
    q3_host_frame(host, now_us);
    for (const Q3ServerEvent& e : host.end.events) {
      const size_t s = size_t(e.slot);
      switch (e.kind) {
        case Q3ServerEvent::Kind::connected:
          players[s] = {};
          in_game[s] = false;
          said[s] = 0;
          break;
        case Q3ServerEvent::Kind::tail:
          break;
        case Q3ServerEvent::Kind::began:
          in_game[s] = true;
          [[fallthrough]];
        case Q3ServerEvent::Kind::move:
          players[s].command_time = e.move.server_time;
          players[s].origin[0] += float(e.move.forward_move) / 8.0f;
          players[s].origin[1] = float(e.slot * 64);
          break;
        case Q3ServerEvent::Kind::command: {
          const int32_t n = numbered(e.text, kSay);
          if (n < 0) break;
          if (n != said[s] + 1) report.commands_out_of_order++;
          said[s] = n;
          const int c = peer_at(host.end.slots[s].address);
          if (c >= 0) report.clients[size_t(c)].says_heard++;
          break;
        }
        case Q3ServerEvent::Kind::info_changed:
          break;
        case Q3ServerEvent::Kind::dropped:
          in_game[s] = false;
          break;
      }
    }
    host.end.events.clear();
    if (now >= next_tick_ms) {
      next_tick_ms += 500;
      tick++;
      for (size_t s = 0; s < host.end.slots.size(); s++)
        if (host.end.slots[s].state >= Q3SlotState::connected)
          q3_server_command(host.end, int(s), std::string(kTick) + std::to_string(tick) + "\"");
    }
    // The server's frame: the first step at or past each 50 ms.
    const bool server_frame_due = now >= next_server_frame_ms;
    if (server_frame_due) next_server_frame_ms += kServerFrameMs;
    if (server_frame_due) {
      for (size_t s = 0; s < host.end.slots.size(); s++) {
        if (!in_game[s] || !q3_server_snapshot_due(host.end, int(s), now)) continue;
        seen.clear();
        for (size_t other = 0; other < host.end.slots.size(); other++) {
          if (other == s || !in_game[other]) continue;
          Q3EntityState e = {};
          e.number = int32_t(other);
          for (int i = 0; i < 3; i++) e.pos.base[i] = players[other].origin[i];
          seen.push_back(e);
        }
        const uint8_t areas[1] = {0xFE};
        Q3SnapshotOut snap;
        snap.server_time = now;
        snap.areas = areas;
        snap.player = &players[s];
        snap.entities = seen;
        q3_server_snapshot(host.end, int(s), snap, now);
      }
    }
    q3_host_flush(host, now_us);

    // THE CLIENTS.
    for (int c = 0; c < count; c++) {
      Peer& peer = *peers[size_t(c)];
      Q3ClientEnd& end = peer.join.end;
      Q3HostTrialClient& told = report.clients[size_t(c)];
      q3_join_frame(peer.join, now_us);
      for (const Q3ClientEvent& e : end.events) {
        switch (e.kind) {
          case Q3ClientEvent::Kind::refused:
            told.refusal = e.text;
            while (!told.refusal.empty() &&
                   (told.refusal.back() == '\n' || told.refusal.back() == ' '))
              told.refusal.pop_back();
            break;
          case Q3ClientEvent::Kind::game_state:
            peer.load_until_ms = now + kLoadMs;
            break;
          case Q3ClientEvent::Kind::command: {
            const int32_t n = numbered(e.text, kTick);
            if (n < 0) break;
            // The first print a client takes is whichever was current when it joined.
            if (told.prints > 0 && n != peer.next_print) report.commands_out_of_order++;
            peer.next_print = n + 1;
            told.prints++;
            break;
          }
          case Q3ClientEvent::Kind::snapshot:
          case Q3ClientEvent::Kind::fetched:
          case Q3ClientEvent::Kind::unfetched:
          case Q3ClientEvent::Kind::printed:
          case Q3ClientEvent::Kind::dropped:
            break;
        }
      }
      end.events.clear();
      if (end.stage >= Q3ClientStage::primed && now >= peer.load_until_ms) {
        Q3Command move = {};
        move.server_time = now;
        move.angles[1] = (now * 9 + c * 9000) & 0xFFFF;
        move.forward_move = int8_t((now / 1500 + c) % 3 == 0 ? 0 : 127);
        q3_client_move(end, move, now);
        if (end.stage == Q3ClientStage::active && now >= peer.next_say_ms) {
          peer.next_say_ms = now + 1200;
          q3_client_command(end, std::string(kSay) + std::to_string(++peer.say));
        }
      }
      if (told.active_s < 0 && end.stage == Q3ClientStage::active) told.active_s = now / 1000.0;
      q3_join_flush(peer.join, now_us);
    }

    // The sampled rates: the first client of each kind, on its socket.
    if (now > 0 && now % kSampleMs == 0) {
      report.sample_s.push_back(now / 1000.0);
      const auto rate = [&](int c) {
        if (c >= count) return 0.0;
        Peer& peer = *peers[size_t(c)];
        const uint64_t in = peer.socket.received_bytes;
        const double per_second = double(in - peer.sampled_in) * 1000.0 / kSampleMs;
        peer.sampled_in = in;
        return per_second;
      };
      report.native_in_rate.push_back(natives > 0 ? rate(0) : 0.0);
      report.classic_in_rate.push_back(classics > 0 ? rate(natives) : 0.0);
    }
  }

  // What each client ended as, and whether that is what the mode says.
  bool native = false, native_only = false;
  std::string unused;
  protocol_mode(options.protocol, native, native_only, unused);
  Fold fold;
  for (int c = 0; c < count; c++) {
    Peer& peer = *peers[size_t(c)];
    const Q3ClientEnd& end = peer.join.end;
    Q3HostTrialClient& told = report.clients[size_t(c)];
    told.carried = q3_join_carried(peer.join);
    told.active = end.stage == Q3ClientStage::active;
    told.snapshots = end.snapshots;
    told.deltas = end.snapshots_delta;
    told.thrown = end.snapshots_thrown;
    told.moves = end.moves_out;
    told.bytes_out = peer.socket.sent_bytes;
    told.bytes_in = peer.socket.received_bytes;
    const bool offered = native && told.asked_native && !told.other_version;
    const bool let_in = offered || !native_only;
    if (told.active != let_in) report.faults++;
    if (told.carried != (offered && told.active)) report.faults++;
    if (!let_in && told.refusal.empty()) report.faults++;
    if (let_in && (told.prints == 0 || told.says_heard == 0)) report.faults++;
    for (const int64_t v :
         {int64_t(told.carried), int64_t(told.active), int64_t(told.snapshots),
          int64_t(told.deltas), int64_t(told.prints), int64_t(told.says_heard),
          int64_t(told.bytes_out), int64_t(told.bytes_in), int64_t(told.refusal.size())})
      fold.number(v);
  }
  report.offers = host.offers;
  report.refused_classic = host.refused_classic;
  report.faults += report.commands_out_of_order;
  fold.number(int64_t(report.offers));
  fold.number(int64_t(report.refused_classic));
  report.digest = fold.h;
  return report;
}

}  // namespace shooters_edge::net
