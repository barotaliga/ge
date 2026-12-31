// Quake III Arena's sessions over time: a client leaving and a silent one dropped; a reconnect too
// soon and in time; a new level and a restart; long strings and a game state in pieces; the rate
// pacing snapshots; moves riding again beside the next message; a stranger's words not taken;
// packets out of turn; a watched connection; whole sessions over the simulated network under loss.
//
// ge:summary Tests: Quake III Arena's sessions: drops, reconnects, new levels, pieces, rate, loss
// ge:keywords test q3 session zombie reconnect new-level gamestate-pieces rate loss
// ge:keywords simulated-network
// ge:skill net shooter testing

#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "check.hpp"
#include "gen3/adaptive.hpp"
#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/net/q3_net_client.hpp"
#include "shooters_edge/games/q3/net/q3_net_server.hpp"
#include "shooters_edge/games/q3/net/q3_trial.hpp"
#include "shooters_edge/games/q3/server/q3_client_message.hpp"

namespace {

namespace cn = shooters_edge::net;

namespace gn = ge::net;

struct Mail {
  gn::Address from;
  std::vector<uint8_t> bytes;
};

struct Seat {
  cn::Q3ClientEnd end;
  gn::Address address;
  std::deque<Mail> inbox;
  std::vector<cn::Q3ClientEvent> heard;
  bool plays = true;  // a move every step once the level is in
  int snapshots_unequal = 0, snapshots_checked = 0;
  uint8_t flags_seen = 0;  // every usable snapshot's flags, or-ed
};

// A server end, its clients and the datagrams between them, stepped 10 ms at a time. The game
// is the least that puts the ends to work: a player moved by its moves, a few entities that move.
struct Table {
  cn::Q3ServerEnd server;
  gn::Address server_address = gn::sim_address(0, 27960);
  std::deque<Mail> to_server;
  std::vector<Mail> strays;  // what the server sent to nobody at the table
  std::vector<std::unique_ptr<Seat>> seats;
  std::vector<cn::Q3ServerEvent> heard;
  std::vector<cn::Q3PlayerState> players;
  std::vector<bool> in_game;
  int32_t now = 0;
  int entities = 6;
  int32_t game_ahead = 0;  // the game's clock ahead of the end's
  // True for a datagram to lose: `up` is a client's to the server.
  std::function<bool(bool up, const Mail&)> lose;

  explicit Table(const cn::Q3ServerConfig& config = {}) {
    cn::q3_server_start(server, config, [this](const gn::Address& to, std::span<const uint8_t> d) {
      Mail mail{server_address, {d.begin(), d.end()}};
      if (lose && lose(false, mail)) return;
      for (auto& seat : seats)
        if (seat->address == to) {
          seat->inbox.push_back(std::move(mail));
          return;
        }
      mail.from = to;  // kept by whom it was for
      strays.push_back(std::move(mail));
    });
    players.resize(server.slots.size());
    in_game.resize(server.slots.size());
    level(5, "q3table");
  }

  void level(int32_t id, const std::string& map) {
    server.game.strings[cn::kQ3CsServerInfo] = "\\mapname\\" + map + "\\sv_hostname\\the table";
    server.game.strings[cn::kQ3CsSystemInfo] = "\\sv_serverid\\" + std::to_string(id);
    server.game.strings[20] = "models/" + map + ".md3";
    for (int i = 0; i < entities; i++)
      server.game.baselines[size_t(100) + size_t(i)].number = 100 + i;
    server.game.checksum_feed = 0x1234ABCD + id;
    std::fill(in_game.begin(), in_game.end(), false);
    cn::q3_server_level(server, id);
  }

  Seat& sit(const std::string& info = "\\name\\Ann\\rate\\25000\\snaps\\20", int repeats = 1) {
    Seat& seat = *seats.emplace_back(std::make_unique<Seat>());
    seat.address = gn::sim_address(uint32_t(seats.size()), 27960);
    cn::Q3ClientConfig config;
    config.qport = uint16_t(1000 + seats.size());
    config.info = info;
    config.packet_repeats = repeats;
    Seat* at = &seat;
    cn::q3_client_start(seat.end, config,
                        [this, at](const gn::Address&, std::span<const uint8_t> d) {
                          Mail mail{at->address, {d.begin(), d.end()}};
                          if (lose && lose(true, mail)) return;
                          to_server.push_back(std::move(mail));
                        });
    cn::q3_client_connect(seat.end, server_address, now);
    return seat;
  }

  int slot_of(const Seat& seat) const {
    for (size_t i = 0; i < server.slots.size(); i++)
      if (server.slots[i].state != cn::Q3SlotState::free && server.slots[i].address == seat.address)
        return int(i);
    return -1;
  }

  void hear() {
    for (size_t i = 0; i < server.events.size(); i++) {
      const cn::Q3ServerEvent e = server.events[i];
      cn::Q3PlayerState& p = players[size_t(e.slot)];
      if (e.kind == cn::Q3ServerEvent::Kind::began) {
        p = {};
        p.client = e.slot;
        p.stats[0] = 100;
        in_game[size_t(e.slot)] = true;
      } else if (e.kind == cn::Q3ServerEvent::Kind::move) {
        p.command_time = e.move.server_time;
        p.origin[0] += float(e.move.forward_move) / 127.0f;
        p.weapon = e.move.weapon;
      } else if (e.kind == cn::Q3ServerEvent::Kind::dropped) {
        in_game[size_t(e.slot)] = false;
      }
      heard.push_back(e);
    }
    server.events.clear();
  }

  void step() {
    now += 10;
    while (!to_server.empty()) {
      const Mail mail = std::move(to_server.front());
      to_server.pop_front();
      cn::q3_server_receive(server, mail.from, mail.bytes, now);
    }
    if (now % 50 == 0) cn::q3_server_frame(server, now);
    hear();
    if (now % 50 == 0) {
      for (size_t s = 0; s < server.slots.size(); s++) {
        if (!in_game[s] || !cn::q3_server_snapshot_due(server, int(s), now)) continue;
        std::vector<cn::Q3EntityState> seen(static_cast<size_t>(entities));
        const int32_t frame = now / 50;
        for (int i = 0; i < entities; i++) {
          seen[size_t(i)].number = 100 + i;
          seen[size_t(i)].pos.base[0] = float(frame * (i % 3) + i);
          seen[size_t(i)].frame = (now / 100 + i) & 7;
        }
        const uint8_t areas[2] = {0xF0, 0x0F};
        cn::Q3SnapshotOut snap;
        snap.server_time = now + game_ahead;
        snap.areas = areas;
        snap.player = &players[s];
        snap.entities = seen;
        cn::q3_server_snapshot(server, int(s), snap, now);
      }
      hear();
    }
    for (auto& held : seats) {
      Seat& seat = *held;
      while (!seat.inbox.empty()) {
        const Mail mail = std::move(seat.inbox.front());
        seat.inbox.pop_front();
        cn::q3_client_receive(seat.end, mail.from, mail.bytes, now);
        for (const cn::Q3ClientEvent& e : seat.end.events)
          if (e.kind == cn::Q3ClientEvent::Kind::snapshot) check_snapshot(seat);
        take(seat);
      }
      cn::q3_client_frame(seat.end, now);
      take(seat);
      if (seat.plays && seat.end.stage >= cn::Q3ClientStage::primed) {
        cn::Q3Command move = {};
        move.server_time = now;
        move.angles[1] = now & 0xFFFF;
        move.forward_move = 127;
        move.weapon = uint8_t(1 + now / 1000 % 8);
        cn::q3_client_move(seat.end, move, now);
        take(seat);
      }
    }
  }
  void run(int32_t ms) {
    for (const int32_t until = now + ms; now < until;) step();
  }

  void take(Seat& seat) {
    for (cn::Q3ClientEvent& e : seat.end.events) seat.heard.push_back(std::move(e));
    seat.end.events.clear();
  }

  // The client's newest snapshot against what the server built for that message.
  void check_snapshot(Seat& seat) {
    const cn::Q3Snapshot& snap = seat.end.stream.newest;
    seat.flags_seen |= snap.flags;
    const int slot = slot_of(seat);
    if (slot < 0 || (snap.flags & ge::gen3::kSnapNotActive)) return;
    const cn::Q3SentFrame& sent =
        server.slots[size_t(slot)].frames[size_t(snap.message & (ge::gen3::kSnapshotBackup - 1))];
    if (sent.message != snap.message) return;
    seat.snapshots_checked++;
    bool equal = ge::gen3::same_bits(snap.player, sent.player) &&
                 snap.entity_count == int32_t(sent.entities.size()) &&
                 snap.area_bytes == sent.area_bytes;
    for (int i = 0; equal && i < snap.entity_count; i++)
      equal = ge::gen3::same_bits(seat.end.stream.entity(snap, i), sent.entities[size_t(i)]);
    if (!equal) seat.snapshots_unequal++;
  }

  // The words of the server's last connectionless answer to nobody at the table.
  std::string last_stray() const {
    ge::gen3::OobPacket packet;
    if (strays.empty() || !ge::gen3::read_oob(strays.back().bytes, packet, false)) return "(none)";
    return packet.line + "|" + packet.rest;
  }
};

int count(const std::vector<cn::Q3ServerEvent>& heard, cn::Q3ServerEvent::Kind kind) {
  int n = 0;
  for (const cn::Q3ServerEvent& e : heard) n += e.kind == kind;
  return n;
}

// The last thing the game heard that is not a move.
cn::Q3ServerEvent last_news(const Table& t) {
  for (size_t i = t.heard.size(); i-- > 0;)
    if (t.heard[i].kind != cn::Q3ServerEvent::Kind::move) return t.heard[i];
  return {};
}

const cn::Q3ClientEvent* first(const Seat& seat, cn::Q3ClientEvent::Kind kind) {
  for (const cn::Q3ClientEvent& e : seat.heard)
    if (e.kind == kind) return &e;
  return nullptr;
}

std::vector<std::string> commands_heard(const Seat& seat, std::string_view prefix) {
  std::vector<std::string> out;
  for (const cn::Q3ClientEvent& e : seat.heard)
    if (e.kind == cn::Q3ClientEvent::Kind::command && e.text.substr(0, prefix.size()) == prefix)
      out.push_back(e.text);
  return out;
}

bool in_band(const Mail& mail) { return !ge::gen3::is_out_of_band(mail.bytes); }

using SK = cn::Q3ServerEvent::Kind;

using CK = cn::Q3ClientEvent::Kind;

}  // namespace

TEST(a_client_that_leaves_is_dropped_and_its_place_freed) {
  Table t;
  Seat& ann = t.sit();
  Seat& bob = t.sit("\\name\\Bob");
  t.run(500);
  cn::q3_client_disconnect(ann.end, t.now);
  CHECK(ann.end.stage == cn::Q3ClientStage::idle);
  t.run(300);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::zombie);
  CHECK(last_news(t).kind == SK::dropped && last_news(t).text == "disconnected");
  CHECK(!commands_heard(bob, "print \"Ann^7 disconnected").empty());
  t.run(2500);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::free);
  CHECK(bob.end.stage == cn::Q3ClientStage::active);
}

TEST(silence_drops_either_end) {
  cn::Q3ServerConfig config;
  config.timeout_ms = 1500;
  Table t(config);
  Seat& ann = t.sit();
  t.run(500);
  ann.end.config.timeout_ms = 1500;
  t.lose = [](bool, const Mail&) { return true; };
  t.run(2500);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::free);
  CHECK(t.heard.back().kind == SK::dropped && t.heard.back().text == "timed out");
  const cn::Q3ClientEvent* dropped = first(ann, CK::dropped);
  CHECK(dropped && dropped->text == "Server connection timed out" && !dropped->broken);
  CHECK(ann.end.stage == cn::Q3ClientStage::idle);
}

// Commands the server never acknowledges overflow the ring: the end breaks the link off itself,
// a drop the window tells between rows of stars.
TEST(commands_never_acknowledged_overflow_and_break_the_link) {
  Table t;
  Seat& ann = t.sit();
  t.run(500);
  t.lose = [](bool, const Mail&) { return true; };
  for (int i = 0; i <= ge::gen3::kReliableCommands && ann.end.stage != cn::Q3ClientStage::idle; i++)
    cn::q3_client_command(ann.end, "say hi");
  t.run(20);
  const cn::Q3ClientEvent* dropped = first(ann, CK::dropped);
  CHECK(dropped && dropped->text == "Client command overflow" && dropped->broken);
}

TEST(a_client_connects_again_too_soon_and_in_time) {
  Table t;
  Seat& ann = t.sit();
  t.run(1000);
  CHECK(t.server.connects == 1);
  // Its program started over: the connect inside three seconds of the first is left unanswered.
  cn::q3_client_connect(ann.end, t.server_address, t.now);
  t.run(500);
  CHECK(t.server.connects == 1 && t.server.refused == 0);
  CHECK(ann.end.stage == cn::Q3ClientStage::connecting);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::active);
  // Its next try, three seconds on, takes the same place; the game hears the old one leave.
  t.run(4000);
  CHECK(t.server.connects == 2 && ann.end.stage == cn::Q3ClientStage::active);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::active);
  CHECK(t.server.slots[1].state == cn::Q3SlotState::free);
  int left = -1, back = -1;
  for (size_t i = 0; i < t.heard.size(); i++) {
    if (t.heard[i].kind == SK::dropped && t.heard[i].text == "connected again") left = int(i);
    if (t.heard[i].kind == SK::connected && i > 0) back = int(i);
  }
  CHECK(left > 0 && back == left + 1 && count(t.heard, SK::began) == 2);
  CHECK(ann.snapshots_unequal == 0);
}

TEST(a_new_level_sends_every_client_its_game_state) {
  Table t;
  Seat& ann = t.sit();
  Seat& bob = t.sit("\\name\\Bob\\rate\\25000");
  t.run(1000);
  CHECK((ann.flags_seen & ge::gen3::kSnapServerCount) != 0);
  ann.flags_seen = 0;
  t.level(6, "q3other");
  CHECK(t.server.slots[0].state == cn::Q3SlotState::connected);
  t.run(1000);
  for (Seat* seat : {&ann, &bob}) {
    CHECK(seat->end.game_states == 2 && seat->end.server_id == 6);
    CHECK(seat->end.stage == cn::Q3ClientStage::active);
    CHECK(seat->end.stream.game.strings[20] == "models/q3other.md3");
    CHECK(seat->end.stream.game.checksum_feed == t.server.game.checksum_feed);
    CHECK(seat->snapshots_unequal == 0);
  }
  CHECK(count(t.heard, SK::began) == 4 && t.server.connects == 2);
  // The flag that flips at each level tells old snapshots from new ones.
  CHECK((ann.flags_seen & ge::gen3::kSnapServerCount) == 0);
}

TEST(a_restart_keeps_clients_in) {
  Table t;
  Seat& ann = t.sit();
  t.run(1000);
  cn::q3_server_restart(t.server, 9);
  cn::q3_server_set_string(t.server, cn::kQ3CsSystemInfo, "\\sv_serverid\\9");
  t.run(1000);
  // No new game state: the id came as a config string, and the client's messages count again.
  CHECK(ann.end.game_states == 1 && t.server.slots[0].game_states == 1);
  CHECK(ann.end.server_id == 9 && ann.end.stage == cn::Q3ClientStage::active);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::active);
  CHECK(count(t.heard, SK::began) == 1);
  CHECK(t.server.slots[0].last_move.server_time > t.now - 200);
}

TEST(long_strings_and_a_long_game_state_go_in_pieces) {
  Table t;
  // A level whose game state is several datagrams.
  for (int i = 0; i < 40; i++)
    t.server.game.strings[size_t(300) + size_t(i)] =
        "sound/long/name/number" + std::to_string(i) + std::string(100, char('a' + i % 26));
  Seat& ann = t.sit();
  t.run(1500);
  CHECK(ann.end.stage == cn::Q3ClientStage::active && ann.end.game_states == 1);
  CHECK(ann.end.stream.game.strings[339] == t.server.game.strings[339]);
  // Its pieces went at the rate's pace, not a second apart: the level was in well inside one.
  CHECK(t.heard.size() > 1 && t.heard[1].kind == SK::began);

  std::string value;
  for (int i = 0; value.size() < 2600; i++) value += "part " + std::to_string(i) + ", ";
  cn::q3_server_set_string(t.server, 600, value);
  cn::q3_server_set_string(t.server, 601, "a short one");
  cn::q3_server_set_string(t.server, 601, "a short one");  // unchanged: not told again
  CHECK(t.server.slots[0].command_sequence == 4);          // three pieces and one
  t.run(300);
  CHECK(ann.end.stream.game.strings[600] == value);
  CHECK(ann.end.stream.game.strings[601] == "a short one");
  // The game hears the long one once, whole.
  CHECK(commands_heard(ann, "cs 600 ").size() == 1 && commands_heard(ann, "bcs").empty());
  // Emptied again.
  cn::q3_server_set_string(t.server, 601, "");
  t.run(300);
  CHECK(ann.end.stream.game.strings[601].empty());
}

TEST(a_clients_rate_paces_its_snapshots) {
  Table t;
  t.entities = 60;
  Seat& slow = t.sit("\\name\\Slow\\rate\\1000\\snaps\\20");
  t.run(1000);
  const cn::Q3ServerSlot& slot = t.server.slots[0];
  const uint64_t bytes = slot.bytes_out, snapshots = slot.snapshots_whole + slot.snapshots_delta;
  t.run(4000);
  // 1000 bytes a second, each datagram counted with 48 more: fewer than the 20 a second asked.
  CHECK(slot.bytes_out - bytes <= 4000);
  CHECK(slot.snapshots_whole + slot.snapshots_delta - snapshots < 60);
  CHECK(slot.rate_delayed && (slow.flags_seen & ge::gen3::kSnapRateDelayed) != 0);
  CHECK(slow.snapshots_unequal == 0 && slow.end.stage == cn::Q3ClientStage::active);
}

TEST(moves_ride_again_beside_the_next_message) {
  for (const int repeats : {1, 0}) {
    Table t;
    Seat& ann = t.sit("\\name\\Ann\\rate\\25000\\snaps\\20", repeats);
    t.run(500);
    // Every other message up is lost.
    int n = 0;
    t.lose = [&n](bool up, const Mail& mail) { return up && in_band(mail) && (n++ & 1); };
    const uint64_t before = t.server.slots[0].moves_in;
    const int32_t made = ann.end.move_number;
    t.run(3000);
    const int64_t run = int64_t(t.server.slots[0].moves_in - before);
    const int64_t moves = ann.end.move_number - made;
    if (repeats == 1)
      CHECK(run >= moves - 8);  // all but the last few, still on their way
    else
      CHECK(run < moves * 3 / 4 && run > moves / 4);
    CHECK(ann.end.stage == cn::Q3ClientStage::active);
  }
}

TEST(a_strangers_word_is_not_taken) {
  Table t;
  Seat& ann = t.sit();
  t.run(500);
  const gn::Address stranger = gn::ipv4(10, 9, 9, 9, 27960);
  // A channel's datagram from nobody the server knows: told there is no connection.
  const uint8_t datagram[] = {5, 0, 0, 0, 0x34, 0x12, 1, 2, 3, 4, 5, 6, 7, 8};
  cn::q3_server_receive(t.server, stranger, datagram, t.now);
  CHECK(t.server.strangers == 1 && t.last_stray() == "disconnect|");
  CHECK(t.server.slots[0].state == cn::Q3SlotState::active);

  // A `disconnect` to the client from elsewhere, or from the server while it still talks.
  const std::vector<uint8_t> bye = ge::gen3::oob_text("disconnect");
  cn::q3_client_receive(ann.end, stranger, bye, t.now);
  cn::q3_client_receive(ann.end, t.server_address, bye, t.now);
  CHECK(ann.end.stage == cn::Q3ClientStage::active);
  // The server starts over and knows nobody: after three seconds of its silence its word counts.
  const cn::Q3ServerConfig config = t.server.config;
  cn::Q3Send send = t.server.send;
  cn::q3_server_start(t.server, config, send);
  t.level(5, "q3table");
  t.run(2000);
  CHECK(ann.end.stage == cn::Q3ClientStage::active && t.server.strangers > 10);
  t.run(1500);
  CHECK(ann.end.stage == cn::Q3ClientStage::idle);
  const cn::Q3ClientEvent* dropped = first(ann, CK::dropped);
  CHECK(dropped && dropped->text == "Server disconnected for unknown reason");
}

TEST(packets_out_of_turn_are_named_on_the_console_and_ignored) {
  Table t;
  Seat& ann = t.sit();
  t.run(500);
  ann.end.notes.clear();
  const auto heard = [&ann](std::string_view words) {
    for (const std::string& line : ann.end.notes)
      if (line.find(words) != std::string::npos) return true;
    return false;
  };
  const gn::Address stranger = gn::ipv4(10, 9, 9, 9, 27960);
  const std::vector<uint8_t> answer = ge::gen3::oob_text("connectResponse");
  cn::q3_client_receive(ann.end, stranger, answer, t.now);
  CHECK(heard("A connect answer came from 10.9.9.9:27960"));
  cn::q3_client_receive(ann.end, t.server_address, answer, t.now);
  CHECK(heard("A second connect answer came"));
  cn::q3_client_receive(ann.end, t.server_address, ge::gen3::oob_text("challengeResponse 7"),
                        t.now);
  CHECK(heard("A challenge nobody asked for"));
  const uint8_t runt[] = {1, 0, 0};
  cn::q3_client_receive(ann.end, t.server_address, runt, t.now);
  CHECK(heard("too short to be one"));
  CHECK(ann.end.notes.size() == 4 && ann.end.stage == cn::Q3ClientStage::active);
  t.run(300);
  CHECK(ann.end.stage == cn::Q3ClientStage::active);
}

TEST(a_watched_connection_writes_a_line_a_message_each_way) {
  Table t;
  Seat& ann = t.sit();
  t.run(500);
  CHECK(ann.end.notes.empty());  // quiet unless asked
  ann.end.config.show_net = 3;
  ann.end.config.show_send = true;
  t.run(300);
  int in = 0, out = 0, entities = 0;
  for (const std::string& line : ann.end.notes) {
    in += line.starts_with("in: message ") ? 1 : 0;
    out += line.starts_with("out: message ") && line.ends_with(" moves") ? 1 : 0;
    entities +=
        line.find("a snapshot from message") != std::string::npos && line.ends_with(" entities")
            ? 1
            : 0;
  }
  CHECK_MSG(in >= 3 && out >= 3 && entities >= 2, ann.end.notes.empty() ? "" : ann.end.notes[0]);
  // Size alone at 1.
  ann.end.notes.clear();
  ann.end.config.show_net = 1;
  ann.end.config.show_send = false;
  t.run(200);
  CHECK(!ann.end.notes.empty());
  for (const std::string& line : ann.end.notes) CHECK_MSG(line.ends_with(" bytes"), line);
}

TEST(a_session_holds_over_every_network) {
  for (const char* preset : {"lan", "wifi", "bad", "awful"}) {
    cn::Q3TrialOptions options;
    options.preset = preset;
    options.seconds = 20;
    const cn::Q3TrialReport report = cn::run_q3_trial(options);
    CHECK_MSG(report.ok, std::string("the session over `") + preset + "` failed: " + report.error);
    CHECK(report.faults == 0 && report.snapshots_checked > 200);
    CHECK(report.clients.size() == 4 && report.connects >= 5);
    // Three of four end in the game; the dropped one was told and is out.
    CHECK(report.clients[0].stage == "active" && report.clients[1].stage == "active");
    CHECK(report.clients[3].stage == "idle" && !report.clients[3].should_be_in);
    // Two levels each; three for the one that left and came back.
    CHECK(report.clients[0].game_states == 2 && report.clients[1].game_states == 3);
    CHECK(report.clients[0].prints > 10);
    CHECK(report.clients[0].says > 8 && report.clients[0].deltas > 50);
    // The same options, the same session.
    CHECK(cn::run_q3_trial(options).digest == report.digest);
    if (std::string(preset) == "wifi") {
      options.seed = 2;  // another network, another session
      CHECK(cn::run_q3_trial(options).digest != report.digest);
    }
  }
  cn::Q3TrialOptions unknown;
  unknown.preset = "moonlink";
  CHECK(!cn::run_q3_trial(unknown).ok);
}

TEST(a_lossy_network_costs_repeats_not_commands) {
  cn::Q3TrialOptions options;
  options.seconds = 20;
  const cn::Q3TrialReport clean = cn::run_q3_trial(options);
  options.preset = "awful";
  const cn::Q3TrialReport lossy = cn::run_q3_trial(options);
  CHECK(clean.ok && lossy.ok && lossy.net_lost > 100 && clean.net_lost == 0);
  CHECK(lossy.clients[0].print_sends > lossy.clients[0].prints);
  CHECK(lossy.clients[0].say_sends > lossy.clients[0].says);
  CHECK(lossy.clients[0].thrown >= clean.clients[0].thrown);
}

// A single-player server is this machine's player's alone: only an address of this machine is it.
// The player on this machine is never kept out by bots: with every seat a bot's, the last bot
// goes and the player sits in its place; with a person in a seat, the player is told why.
TEST(a_player_on_this_machine_takes_the_last_bots_seat_on_a_server_of_bots) {
  for (const bool person_in : {false, true}) {
    cn::Q3ServerConfig config;
    config.max_clients = 2;
    Table t(config);
    Seat* person = nullptr;
    if (person_in) {
      person = &t.sit("\\name\\Bob");
      t.run(300);
      t.server.bots = 0b10;
    } else {
      t.server.bots = 0b11;
    }
    std::vector<int> let_go;
    t.server.make_room = [&](int slot) {
      let_go.push_back(slot);
      t.server.bots &= ~(uint64_t{1} << slot);
      return true;
    };
    Seat& me = t.sit("\\name\\Me");
    me.address = gn::ipv4(127, 0, 0, 1, 27960);
    cn::q3_client_connect(me.end, t.server_address, t.now);
    t.run(500);
    if (person_in) {
      CHECK(let_go.empty() && t.slot_of(me) < 0 && t.slot_of(*person) == 0);
      bool told = false;
      for (const cn::Q3ClientEvent& e : me.heard)
        told |= e.kind == cn::Q3ClientEvent::Kind::refused &&
                e.text.find("Server is full on local connect.") != std::string::npos;
      CHECK(told);
    } else {
      CHECK(let_go.size() == 1 && let_go[0] == 1);
      CHECK(t.slot_of(me) == 1);
    }
  }
}

TEST(this_machine_is_loopback_alone) {
  CHECK(cn::q3_this_machine(gn::ipv4(127, 0, 0, 1, 27960)));
  CHECK(cn::q3_this_machine(gn::ipv4(127, 1, 2, 3, 27960)));
  CHECK(!cn::q3_this_machine(gn::ipv4(10, 0, 0, 7, 27961)));
  CHECK(!cn::q3_this_machine(gn::ipv4(192, 168, 1, 127, 27961)));
}
