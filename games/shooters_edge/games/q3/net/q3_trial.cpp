// The trial's script and its checks: the world both ends are fed, the session's clock, and what
// each end must hold at every step.
//
// ge:summary One Quake III Arena session over the simulated network: the script and its checks
// ge:keywords q3 trial session simulated-network scripted-world snapshot-equal digest
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#include "shooters_edge/games/q3/net/q3_trial.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

#include "core/libm/libm.hpp"
#include "gen3/oob.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"
#include "shooters_edge/games/q3/net/q3_net_server.hpp"

namespace shooters_edge::net {

namespace {

namespace gn = ge::net;

constexpr int32_t kStepMs = 10;         // a client's frame, and the clock's step
constexpr int32_t kServerFrameMs = 50;  // the server's frame
constexpr uint16_t kPort = 27960;
constexpr int kFirstEntity = 64;     // the world's entities; the numbers below are players'
constexpr int kPlayerStrings = 544;  // where the script keeps a line for each player in
constexpr int kLongString = 700;     // the config string long enough to go in pieces
constexpr int32_t kLoadMs = 200;     // a client's wait between a game state and its first move
constexpr std::string_view kTick = "print \"tick ";
constexpr std::string_view kSay = "say ";

float cos_of(double x) { return float(ge::core::libm::cos(x)) + 0.0f; }
float sin_of(double x) { return float(ge::core::libm::sin(x)) + 0.0f; }

// The scripted world: a pure function of the level and the clock, and each player's state as
// its moves left it.
struct World {
  int entities = 0;
  int level = 1;
  std::vector<Q3PlayerState> players;
  std::vector<bool> in_game;

  Q3EntityState baseline(int i) const {
    Q3EntityState e = {};
    e.number = kFirstEntity + i;
    e.type = 2;
    e.model = i % 200 + level;
    return e;
  }
  // One in four moves; the rest stand where they are, so a delta has less to say than a whole.
  Q3EntityState entity(int i, int32_t at_ms) const {
    Q3EntityState e = baseline(i);
    const int32_t ms = i % 4 == 0 ? at_ms : 0;
    const double turn = double(ms) * (0.0004 + 0.00002 * i) + i;
    const float reach = 200.0f + 10.0f * float(i);
    e.pos.kind = ge::classic::kQ3TrInterpolate;
    e.pos.base[0] = std::floor(reach * cos_of(turn)) + 0.0f;  // a whole number: the short form
    e.pos.base[1] = reach * sin_of(turn);
    e.pos.base[2] = 16.0f * float(level);
    e.apos.base[1] = float((ms / 50 + i * 7) % 360);
    e.frame = (ms / 100 + i) & 15;
    return e;
  }
  // Each entity is out of each client's view a quarter of the time, by turns.
  bool seen(int i, int client, int32_t ms) const { return ((i + client + ms / 700) & 3) != 0; }

  void spawn(int slot) {
    Q3PlayerState& p = players[size_t(slot)];
    p = {};
    p.client = slot;
    p.origin[0] = 64.0f * float(slot);
    p.origin[2] = 24.0f;
    p.stats[0] = 100;
    p.view_height = 26;
    in_game[size_t(slot)] = true;
  }
  void run(int slot, const Q3Command& move) {
    Q3PlayerState& p = players[size_t(slot)];
    p.command_time = move.server_time;
    for (int i = 0; i < 3; i++)
      p.view_angles[i] = float(move.angles[i] & 0xFFFF) * (360.0f / 65536.0f);
    const double yaw = double(p.view_angles[1]) * (3.14159265358979323846 / 180.0);
    const float step = float(move.forward_move) * (3.2f / 127.0f);
    // Plus zero: the wire has one zero, and a standing player's product may be the negative one.
    p.velocity[0] = step * cos_of(yaw) * 100.0f + 0.0f;
    p.velocity[1] = step * sin_of(yaw) * 100.0f + 0.0f;
    p.origin[0] += step * cos_of(yaw);
    p.origin[1] += step * sin_of(yaw);
    p.weapon = move.weapon & 15;
  }
  Q3EntityState player_entity(int slot) const {
    const Q3PlayerState& p = players[size_t(slot)];
    Q3EntityState e = {};
    e.number = slot;
    e.type = 1;
    e.client = slot;
    e.pos.kind = ge::classic::kQ3TrInterpolate;
    for (int i = 0; i < 3; i++) e.pos.base[i] = p.origin[i];
    e.apos.base[1] = p.view_angles[1];
    e.weapon = p.weapon;
    return e;
  }
};

void write_level(Q3ServerEnd& server, const World& world, int32_t server_id) {
  Q3GameState& g = server.game;
  const std::string map = "q3trial" + std::to_string(world.level);
  g.strings[kQ3CsServerInfo] = "\\sv_hostname\\the trial\\mapname\\" + map +
                               "\\protocol\\68\\sv_maxclients\\" +
                               std::to_string(server.config.max_clients);
  g.strings[kQ3CsSystemInfo] = "\\sv_serverid\\" + std::to_string(server_id) + "\\sv_pure\\0";
  g.strings[2] = "music/" + map;
  for (int i = 0; i < 12; i++)
    g.strings[size_t(32) + size_t(i)] = "models/" + map + "/thing" + std::to_string(i) + ".md3";
  for (Q3EntityState& b : g.baselines) b = {};
  for (int i = 0; i < world.entities; i++)
    g.baselines[size_t(kFirstEntity) + size_t(i)] = world.baseline(i);
  g.checksum_feed = int32_t(0x51C0FFEE) + world.level;
}

// A numbered command's number, or -1 when `text` is not one of `prefix`'s.
int32_t numbered(std::string_view text, std::string_view prefix) {
  if (text.substr(0, prefix.size()) != prefix) return -1;
  return ge::gen3::packet_number(text.substr(prefix.size()));
}

struct Peer {
  Q3ClientEnd end;
  gn::Address address;
  Q3TrialClient told;
  bool wants_in = true;
  int32_t connect_at_ms = 0;  // when the script next has it connect; -1: not waiting to
  int32_t load_until_ms = 0;
  int32_t next_say_ms = 0;
  int32_t say = 0;         // its numbered commands sent on this connection
  int32_t next_print = 1;  // the server's it expects next
  int stage = 0;
  size_t gathered = 0;  // bytes of the datagrams since its last whole message
};

// A connection's counts added to what is told of the client, before its end starts over.
void bank(Peer& peer) {
  const Q3ClientEnd& end = peer.end;
  Q3TrialClient& t = peer.told;
  t.game_states += int64_t(end.game_states);
  t.snapshots += int64_t(end.snapshots);
  t.deltas += int64_t(end.snapshots_delta);
  t.thrown += int64_t(end.snapshots_thrown);
  t.messages_out += int64_t(end.messages_out);
  t.moves_made += end.move_number;
  t.moves_out += int64_t(end.moves_out);
  t.bytes_in += int64_t(end.bytes_in);
  t.bytes_out += int64_t(end.bytes_out);
  t.say_sends += int64_t(end.command_sends);
}

struct SlotScript {
  int32_t prints = 0;    // numbered commands sent to this connection
  int32_t next_say = 1;  // the client's it expects next
};

struct Fold {
  uint64_t h = 0xcbf29ce484222325ull;
  void bytes(const void* data, size_t n) {
    const uint8_t* at = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < n; i++) h = (h ^ at[i]) * 0x100000001b3ull;
  }
  void number(int64_t v) { bytes(&v, sizeof v); }
  void text(std::string_view s) {
    number(int64_t(s.size()));
    bytes(s.data(), s.size());
  }
};

}  // namespace

Q3TrialReport run_q3_trial(const Q3TrialOptions& options) {
  Q3TrialReport report;
  report.preset = options.preset;
  gn::LinkConditions conditions;
  if (!gn::conditions_preset(options.preset, conditions)) {
    report.error = "the trial knows no network preset `" + options.preset + "`";
    return report;
  }
  const int client_count = std::clamp(options.clients, 1, 8);
  const int32_t end_ms = int32_t(std::max(1.0, options.seconds) * 1000.0);
  gn::SimNetwork net = gn::make_sim_network(options.seed * 0x9E3779B9u + 77, conditions);
  const auto fault = [&report](int64_t& count, const std::string& what) {
    count++;
    report.faults++;
    if (report.error.empty()) report.error = what;
  };

  // The server and its level.
  const gn::Address server_address = gn::sim_address(0, kPort);
  gn::sim_bind(net, server_address);
  Q3ServerEnd server;
  Q3ServerConfig config;
  config.max_clients = client_count;
  config.seed = options.seed * 2654435761u + 1;
  config.flood_protect = false;  // the script's commands come faster than a person's
  q3_server_start(server, config,
                  [&net, server_address](const gn::Address& to, std::span<const uint8_t> d) {
                    gn::sim_send(net, server_address, to, d.data(), d.size());
                  });
  World world;
  world.entities = std::clamp(options.entities, 0, kQ3SnapshotEntities - 8);
  world.players.resize(size_t(client_count));
  world.in_game.resize(size_t(client_count));
  int32_t server_id = 1001;
  write_level(server, world, server_id);
  q3_server_level(server, server_id);
  std::vector<SlotScript> slots(static_cast<size_t>(client_count));

  std::vector<std::unique_ptr<Peer>> peers;
  for (int c = 0; c < client_count; c++) {
    Peer& peer = *peers.emplace_back(std::make_unique<Peer>());
    peer.address = gn::sim_address(uint32_t(1 + c), kPort);
    gn::sim_bind(net, peer.address);
    Q3ClientConfig cc;
    cc.qport = uint16_t(40000 + c * 7);
    cc.info = "\\name\\Trial" + std::to_string(c) + "\\rate\\25000\\snaps\\20";
    cc.packet_repeats = options.packet_repeats;
    const gn::Address from = peer.address;
    q3_client_start(peer.end, cc, [&net, from](const gn::Address& to, std::span<const uint8_t> d) {
      gn::sim_send(net, from, to, d.data(), d.size());
    });
    peer.connect_at_ms = c * 150;
  }
  const auto peer_of = [&](int slot) -> Peer* {
    const Q3ServerSlot& s = server.slots[size_t(slot)];
    for (auto& p : peers)
      if (p->address == s.address) return p.get();
    return nullptr;
  };

  // The script's own moments.
  const int32_t long_string_ms = end_ms * 20 / 100, level_ms = end_ms * 35 / 100;
  const int32_t leave_ms = end_ms * 50 / 100, return_ms = end_ms * 55 / 100;
  const int32_t kick_ms = end_ms * 58 / 100;
  const int leaver = client_count >= 2 ? 1 : -1, kicked = client_count >= 3 ? client_count - 1 : -1;
  std::vector<Q3EntityState> seen;

  for (int32_t now = 0; now <= end_ms; now += kStepMs) {
    gn::sim_advance(net, int64_t(now) * 1000);
    const double now_s = now / 1000.0;

    // THE SERVER: what arrived, then its frame.
    gn::Datagram datagram;
    while (gn::sim_receive(net, server_address, datagram))
      q3_server_receive(server, datagram.from, {datagram.data, datagram.size}, now);
    if (now % kServerFrameMs == 0) {
      q3_server_frame(server, now);
      if (options.events) {
        if (now == long_string_ms / kServerFrameMs * kServerFrameMs) {
          std::string value;
          for (int i = 0; value.size() < 2500; i++) value += "piece" + std::to_string(i) + " ";
          value.pop_back();
          q3_server_set_string(server, kLongString, value);
          report.moments.push_back({now_s, "a long string"});
        }
        if (now == level_ms / kServerFrameMs * kServerFrameMs) {
          world.level = 2;
          std::fill(world.in_game.begin(), world.in_game.end(), false);
          write_level(server, world, ++server_id);
          q3_server_level(server, server_id);
          report.moments.push_back({now_s, "a new level"});
        }
        if (kicked >= 0 && now == kick_ms / kServerFrameMs * kServerFrameMs) {
          for (int s = 0; s < client_count; s++)
            if (peer_of(s) == peers[size_t(kicked)].get()) q3_server_drop(server, s, "was kicked");
          peers[size_t(kicked)]->told.should_be_in = false;
          report.moments.push_back({now_s, "one dropped"});
        }
      }
      if (now % 500 == 0)
        for (int s = 0; s < client_count; s++)
          if (server.slots[size_t(s)].state >= Q3SlotState::primed)
            q3_server_command(
                server, s, std::string(kTick) + std::to_string(++slots[size_t(s)].prints) + "\"");
    }
    for (size_t i = 0; i < server.events.size(); i++) {
      const Q3ServerEvent e = server.events[i];
      Peer* peer = peer_of(e.slot);
      switch (e.kind) {
        case Q3ServerEvent::Kind::connected:
          slots[size_t(e.slot)] = {};
          q3_server_set_string(server, kPlayerStrings + e.slot,
                               "n\\" + ge::gen3::packet_info_value(e.text, "name") + "\\t\\0");
          break;
        case Q3ServerEvent::Kind::tail:
          break;
        case Q3ServerEvent::Kind::began:
          world.spawn(e.slot);
          break;
        case Q3ServerEvent::Kind::move:
          if (world.in_game[size_t(e.slot)]) world.run(e.slot, e.move);
          if (peer) peer->told.moves_run++;
          break;
        case Q3ServerEvent::Kind::command: {
          const int32_t n = numbered(e.text, kSay);
          if (n < 0) break;
          if (n != slots[size_t(e.slot)].next_say)
            fault(report.commands_out_of_order,
                  "the server took a client's command " + std::to_string(n) + " where " +
                      std::to_string(slots[size_t(e.slot)].next_say) + " was due");
          slots[size_t(e.slot)].next_say = n + 1;
          if (peer) peer->told.says++;
          break;
        }
        case Q3ServerEvent::Kind::dropped:
          if (peer) peer->told.print_sends += int64_t(server.slots[size_t(e.slot)].command_sends);
          world.in_game[size_t(e.slot)] = false;
          q3_server_set_string(server, kPlayerStrings + e.slot, "");
          break;
        case Q3ServerEvent::Kind::info_changed:
          break;
      }
    }
    server.events.clear();
    if (now % kServerFrameMs == 0) {
      for (int s = 0; s < client_count; s++) {
        if (!q3_server_snapshot_due(server, s, now) || !world.in_game[size_t(s)]) continue;
        seen.clear();
        for (int other = 0; other < client_count; other++)
          if (other != s && world.in_game[size_t(other)] &&
              server.slots[size_t(other)].state == Q3SlotState::active)
            seen.push_back(world.player_entity(other));
        for (int i = 0; i < world.entities; i++)
          if (world.seen(i, s, now)) seen.push_back(world.entity(i, now));
        const uint8_t areas[3] = {uint8_t(world.level == 1 ? 0xFE : 0xFC), 0xFF, 0x0F};
        Q3SnapshotOut snap;
        snap.server_time = now;
        snap.areas = {areas, size_t(world.level + 1)};
        snap.player = &world.players[size_t(s)];
        snap.entities = seen;
        q3_server_snapshot(server, s, snap, now);
      }
    }

    // THE CLIENTS.
    for (int c = 0; c < client_count; c++) {
      Peer& peer = *peers[size_t(c)];
      Q3ClientEnd& end = peer.end;
      if (options.events && c == leaver && peer.wants_in && now >= leave_ms && now < return_ms) {
        q3_client_disconnect(end, now);
        peer.wants_in = false;
        peer.connect_at_ms = return_ms;
        report.moments.push_back({now_s, "one leaves"});
        report.moments.push_back({return_ms / 1000.0, "and returns"});
      }
      if (peer.connect_at_ms >= 0 && now >= peer.connect_at_ms) {
        peer.connect_at_ms = -1;
        peer.wants_in = true;
        peer.say = 0;
        peer.next_print = 1;
        bank(peer);
        q3_client_connect(end, server_address, now);
      }
      while (gn::sim_receive(net, peer.address, datagram)) {
        // A message's bytes: every datagram that brought a piece of it.
        const uint64_t messages = end.messages_in;
        peer.gathered += datagram.size;
        const size_t message_bytes = peer.gathered;
        q3_client_receive(end, datagram.from, {datagram.data, datagram.size}, now);
        if (end.messages_in != messages) peer.gathered = 0;
        for (const Q3ClientEvent& e : end.events) {
          switch (e.kind) {
            case Q3ClientEvent::Kind::refused:
              peer.told.refusals++;
              break;
            case Q3ClientEvent::Kind::game_state:
              peer.load_until_ms = now + kLoadMs;
              if (peer.told.primed_s < 0) peer.told.primed_s = now_s;
              break;
            case Q3ClientEvent::Kind::command: {
              const int32_t n = numbered(e.text, kTick);
              if (n < 0) break;
              if (n != peer.next_print)
                fault(report.commands_out_of_order,
                      "client " + std::to_string(c) + " took the server's command " +
                          std::to_string(n) + " where " + std::to_string(peer.next_print) +
                          " was due");
              peer.next_print = n + 1;
              peer.told.prints++;
              break;
            }
            case Q3ClientEvent::Kind::snapshot: {
              const Q3Snapshot& snap = end.stream.newest;
              if (c == 0) {
                const bool delta = snap.delta_message >= 0;
                (delta ? report.delta_s : report.whole_s).push_back(now_s);
                (delta ? report.delta_bytes : report.whole_bytes).push_back(double(message_bytes));
              }
              // What the server built for this very message, while it still holds it.
              const int slot = end.stream.game.client;
              if (slot < 0 || slot >= client_count || peer_of(slot) != &peer) break;
              const Q3SentFrame& sent =
                  server.slots[size_t(slot)]
                      .frames[size_t(snap.message & (ge::gen3::kSnapshotBackup - 1))];
              if (sent.message != snap.message || (snap.flags & ge::gen3::kSnapNotActive)) break;
              report.snapshots_checked++;
              bool equal = ge::gen3::same_bits(snap.player, sent.player) &&
                           snap.entity_count == int32_t(sent.entities.size()) &&
                           snap.area_bytes == sent.area_bytes &&
                           std::memcmp(snap.areas, sent.areas, sent.area_bytes) == 0;
              for (int i = 0; equal && i < snap.entity_count; i++)
                equal = ge::gen3::same_bits(end.stream.entity(snap, i), sent.entities[size_t(i)]);
              if (!equal)
                fault(report.snapshots_unequal,
                      "client " + std::to_string(c) + "'s snapshot of message " +
                          std::to_string(snap.message) + " is not what the server built");
              break;
            }
            case Q3ClientEvent::Kind::fetched:
            case Q3ClientEvent::Kind::unfetched:
            case Q3ClientEvent::Kind::printed:
            case Q3ClientEvent::Kind::dropped:
              break;
          }
        }
        end.events.clear();
      }
      q3_client_frame(end, now);
      end.events.clear();
      if (end.stage >= Q3ClientStage::primed && now >= peer.load_until_ms) {
        Q3Command move = {};
        move.server_time = now;
        move.angles[1] = (now * 9 + c * 9000) & 0xFFFF;
        move.angles[0] = (now / 7) & 0x3FF;
        move.forward_move = int8_t((now / 1500 + c) % 3 == 0 ? 0 : 127);
        move.weapon = uint8_t(1 + (now / 4000 + c) % 9);
        move.buttons = (now / 900) & 1;
        q3_client_move(end, move, now);
        if (end.stage == Q3ClientStage::active && now >= peer.next_say_ms) {
          peer.next_say_ms = now + 700;
          q3_client_command(end, std::string(kSay) + std::to_string(++peer.say));
        }
      }
      if (peer.told.connected_s < 0 && end.stage >= Q3ClientStage::connected)
        peer.told.connected_s = now_s;
      if (peer.told.active_s < 0 && end.stage == Q3ClientStage::active) peer.told.active_s = now_s;
      if (int(end.stage) != peer.stage) {
        peer.stage = int(end.stage);
        report.stages.push_back({now_s, c, peer.stage});
      }
    }
  }

  // THE END: what every client still in must hold, and the counts.
  Fold fold;
  for (int c = 0; c < client_count; c++) {
    Peer& peer = *peers[size_t(c)];
    const Q3ClientEnd& end = peer.end;
    Q3TrialClient& t = peer.told;
    t.stage = q3_client_stage_name(end.stage);
    bank(peer);
    if (t.should_be_in) {
      if (end.stage != Q3ClientStage::active)
        fault(report.not_active,
              "client " + std::to_string(c) + " ended " + t.stage + ", not active");
      for (int i = 0; i < ge::gen3::kConfigStrings && end.stage == Q3ClientStage::active; i++)
        if (end.stream.game.strings[size_t(i)] != server.game.strings[size_t(i)]) {
          fault(report.strings_unequal, "client " + std::to_string(c) + "'s config string " +
                                            std::to_string(i) + " is not the server's");
          break;
        }
    }
    for (const int64_t v :
         {t.game_states, t.snapshots, t.deltas, t.thrown, t.messages_out, t.moves_made, t.moves_out,
          t.moves_run, t.prints, t.says, t.bytes_in, t.bytes_out, t.refusals, int64_t(end.stage)})
      fold.number(v);
    for (const std::string& s : end.stream.game.strings) fold.text(s);
    const Q3Snapshot& snap = end.stream.newest;
    fold.bytes(&snap.player, sizeof snap.player);
    for (int i = 0; i < snap.entity_count; i++)
      fold.bytes(&end.stream.entity(snap, i), sizeof(Q3EntityState));
    report.clients.push_back(t);
  }
  for (int s = 0; s < client_count; s++) {
    const Q3ServerSlot& slot = server.slots[size_t(s)];
    report.game_states_sent += int64_t(slot.game_states);
    if (Peer* peer = peer_of(s); peer && slot.state >= Q3SlotState::connected)
      for (size_t c = 0; c < peers.size(); c++)
        if (peers[c].get() == peer) report.clients[c].print_sends += int64_t(slot.command_sends);
  }
  report.challenges = int64_t(server.challenges_sent);
  report.connects = int64_t(server.connects);
  report.strangers = int64_t(server.strangers);
  report.net_sent = int64_t(net.stats.sent);
  report.net_lost = int64_t(net.stats.lost + net.stats.queue_dropped);
  report.net_duplicated = int64_t(net.stats.duplicated);
  fold.number(report.net_sent);
  fold.number(report.net_lost);
  fold.number(report.snapshots_checked);
  fold.number(report.faults);
  report.digest = fold.h;
  report.seconds = end_ms / 1000.0;
  report.ok = report.faults == 0;
  return report;
}

}  // namespace shooters_edge::net
