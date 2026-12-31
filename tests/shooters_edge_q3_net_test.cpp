// Quake III Arena's two ends (games/q3/net/q3_net_server.hpp, q3_net_client.hpp) at one table: a
// client's way in and its first snapshots, whole and then deltas, each equal to what the server
// built; a session's messages kept as a recording; a connect packet and a client message as the
// original program wrote them, taken by the server end; datagrams out of the original program's
// channel read by ours.
//
// ge:summary Test: Quake III Arena's client getting in, its snapshots, recordings and the
// ge:summary original's datagrams
// ge:keywords test q3 server-end client-end handshake snapshot delta recording datagram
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

namespace sc = shooters_edge::client;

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

uint64_t digest(std::span<const uint8_t> bytes) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (const uint8_t b : bytes) h = (h ^ b) * 0x100000001b3ull;
  return h;
}

using SK = cn::Q3ServerEvent::Kind;

using CK = cn::Q3ClientEvent::Kind;

// The connect packet of the adaptive code's test: what the original program packed.
constexpr std::string_view kMeasuredInfo =
    "\\challenge\\-1403256822\\qport\\48879\\protocol\\68\\name\\UnnamedPlayer\\rate\\25000"
    "\\snaps\\20\\model\\sarge\\headmodel\\sarge\\team_model\\james\\team_headmodel\\*james"
    "\\color1\\4\\color2\\5\\handicap\\100\\sex\\male\\cl_anonymous\\0\\cg_predictItems\\1"
    "\\teamtask\\0\\cl_guid\\0123456789ABCDEF0123456789ABCDEF";

}  // namespace

TEST(a_client_gets_in_and_its_snapshots_are_the_servers) {
  Table t;
  Seat& ann = t.sit();
  t.run(100);
  // Four steps of the way in, a datagram each: asked, challenged, connected, the level sent.
  CHECK(t.server.challenges_sent == 1 && t.server.connects == 1 && t.server.refused == 0);
  CHECK(ann.end.game_states == 1 && t.server.slots[0].game_states == 1);
  CHECK(ann.end.stream.game.client == 0 && ann.end.server_id == 5);
  CHECK(ann.end.stream.game.strings[20] == "models/q3table.md3");
  CHECK(ann.end.stream.game.checksum_feed == t.server.game.checksum_feed);
  t.run(1900);
  CHECK(ann.end.stage == cn::Q3ClientStage::active);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::active);
  CHECK(t.server.slots[0].name == "Ann" && t.server.slots[0].rate == 25000);
  CHECK(t.server.slots[0].snapshot_ms == 50);
  // The game heard it connect, begin, then move, in that order.
  CHECK(t.heard.size() > 3 && t.heard[0].kind == SK::connected && t.heard[1].kind == SK::began);
  CHECK(ge::gen3::packet_info_value(t.heard[0].text, "name") == "Ann");
  CHECK(!ge::gen3::packet_info_value(t.heard[0].text, "ip").empty());
  CHECK(count(t.heard, SK::began) == 1 && count(t.heard, SK::move) > 150);
  // A snapshot each server frame: the first whole, the rest deltas, every one what was built.
  CHECK(t.server.slots[0].snapshots_whole == 1 && t.server.slots[0].snapshots_delta > 30);
  CHECK(ann.end.snapshots_delta > 30 && ann.end.snapshots_thrown == 0);
  CHECK(ann.snapshots_checked > 30 && ann.snapshots_unequal == 0);
  CHECK(ann.end.stream.newest.player.command_time > 1800);
  CHECK(t.server.damaged == 0 && t.server.strangers == 0);
}

TEST(a_client_that_asks_for_whole_snapshots_gets_them) {
  Table t;
  Seat& ann = t.sit();
  ann.end.config.no_delta = true;
  t.run(2000);
  CHECK(t.server.slots[0].snapshots_delta == 0 && t.server.slots[0].snapshots_whole > 30);
  CHECK(ann.end.snapshots_delta == 0 && ann.snapshots_unequal == 0 && ann.snapshots_checked > 30);
}

// The client end's tap hands over every server message unmasked: appended block by block they
// are a recording, and the recording's reader sees the session the client saw.
TEST(a_sessions_messages_kept_are_a_recording) {
  Table t;
  Seat& ann = t.sit();
  std::vector<uint8_t> file;
  ann.end.on_message = [&file](int32_t sequence, std::span<const uint8_t> message) {
    sc::q3_demo_append(file, sequence, message);
  };
  t.run(2000);
  sc::q3_demo_end(file);
  CHECK(sc::is_q3_demo(file));
  sc::Q3DemoFacts facts;
  std::string error;
  CHECK(sc::q3_demo_facts(file, facts, error));
  CHECK(facts.map == "q3table" && facts.game_states == 1 && facts.unusable == 0);
  // The reader counts the empty snapshots of the way in too; the end counts them the same.
  CHECK(facts.snapshots == int32_t(ann.end.snapshots) && facts.snapshots > 30);
  CHECK(facts.messages == int32_t(ann.end.messages_in));
  CHECK(facts.last_time == ann.end.stream.newest.server_time);
}

// A recording asked for before the connection opens with the server's own game state and is
// what the tap would have kept.
TEST(a_recording_started_before_the_join_opens_with_the_servers_game_state) {
  Table t;
  Seat& ann = t.sit();
  cn::q3_client_record(ann.end);
  CHECK(ann.end.recording.stage == cn::Q3Recording::Stage::await_state);
  t.run(2000);
  CHECK(ann.end.recording.stage == cn::Q3Recording::Stage::running);
  cn::q3_client_record_stop(ann.end);
  CHECK(ann.end.recording.stage == cn::Q3Recording::Stage::off);
  const std::vector<uint8_t>& file = ann.end.recording.bytes;
  sc::Q3DemoFacts facts;
  std::string error;
  CHECK_MSG(sc::is_q3_demo(file) && sc::q3_demo_facts(file, facts, error), error);
  CHECK(facts.map == "q3table" && facts.game_states == 1 && facts.unusable == 0 && !facts.cut);
  CHECK(facts.snapshots == int32_t(ann.end.snapshots) && facts.snapshots > 30);
  CHECK(facts.last_time == ann.end.stream.newest.server_time);
}

// Started in the middle of a match: the file opens with a game state the end wrote from what it
// held, the end asks for whole snapshots until one comes, and every snapshot in the file reads.
TEST(a_recording_started_mid_match_reads_whole_from_its_first_snapshot) {
  Table t;
  Seat& ann = t.sit();
  t.run(2000);
  CHECK(ann.end.stage == cn::Q3ClientStage::active && ann.end.snapshots_delta > 10);
  // A config string changed since the join must be in the written game state.
  cn::q3_server_set_string(t.server, 21, "models/late.md3");
  t.run(300);
  const uint64_t before = ann.end.snapshots;
  const int32_t started_at = ann.end.stream.newest.server_time;
  cn::q3_client_record(ann.end);
  CHECK(ann.end.recording.stage == cn::Q3Recording::Stage::await_whole);
  CHECK(ann.end.recording.blocks == 1);
  t.run(2000);
  CHECK(ann.end.recording.stage == cn::Q3Recording::Stage::running);
  cn::q3_client_record_stop(ann.end);
  const std::vector<uint8_t>& file = ann.end.recording.bytes;
  sc::Q3DemoFacts facts;
  std::string error;
  CHECK_MSG(sc::is_q3_demo(file) && sc::q3_demo_facts(file, facts, error), error);
  CHECK(facts.map == "q3table" && facts.game_states == 1 && !facts.cut);
  CHECK_MSG(facts.unusable == 0, std::to_string(facts.unusable));
  // Every snapshot since the first whole one, a few at most lost to the wait for it.
  const int32_t since = int32_t(ann.end.snapshots - before);
  CHECK_MSG(facts.snapshots <= since && facts.snapshots >= since - 4,
            std::to_string(facts.snapshots) + " of " + std::to_string(since));
  CHECK(facts.first_time > started_at && facts.last_time == ann.end.stream.newest.server_time);
  // Deltas again once the whole one came.
  CHECK(t.server.slots[0].snapshots_whole < 8);
  // The reader's stream holds the late string.
  sc::Q3DemoReader reader;
  reader.file = file;
  CHECK(sc::q3_demo_next(reader, error) == sc::Q3DemoRead::message);
  CHECK(reader.news.game_state && reader.stream.game.strings[21] == "models/late.md3");
}

// A new level while recording: its game state goes into the file and the recording runs on.
TEST(a_recording_runs_on_through_a_new_level) {
  Table t;
  Seat& ann = t.sit();
  t.run(1500);
  cn::q3_client_record(ann.end);
  t.run(800);
  t.level(6, "q3other");
  t.run(1500);
  cn::q3_client_record_stop(ann.end);
  sc::Q3DemoFacts facts;
  std::string error;
  CHECK_MSG(sc::q3_demo_facts(ann.end.recording.bytes, facts, error), error);
  CHECK(facts.game_states == 2 && facts.unusable == 0 && facts.map == "q3other");
  CHECK(facts.last_time == ann.end.stream.newest.server_time);
}

TEST(the_original_programs_connect_packet_and_message_are_taken) {
  Table t;
  const gn::Address from = gn::ipv4(10, 0, 0, 7, 27961);
  // The server handed this address the challenge the packet answers.
  t.server.challenges[0] = {from, -1403256822, 0, false};
  const std::vector<uint8_t> packet = ge::gen3::oob_connect(kMeasuredInfo);
  CHECK(std::memcmp(packet.data(),
                    "\xff\xff\xff\xff"
                    "connect ",
                    12) == 0);
  CHECK(packet.size() == 12 + 222);
  CHECK(digest(std::span<const uint8_t>(packet).subspan(12)) == 0xe815c43430e7224aull);
  cn::q3_server_receive(t.server, from, packet, 100);
  CHECK(t.last_stray() == "connectResponse|");
  cn::Q3ServerSlot& slot = t.server.slots[0];
  CHECK(slot.state == cn::Q3SlotState::connected && slot.channel.qport == 48879);
  CHECK(slot.name == "UnnamedPlayer" && slot.rate == 25000 && slot.snapshot_ms == 50);
  CHECK(slot.challenge == -1403256822);
  CHECK(ge::gen3::packet_info_value(slot.info, "cl_guid") == "0123456789ABCDEF0123456789ABCDEF");
  CHECK(ge::gen3::packet_info_value(slot.info, "ip") == gn::to_string(from));

  // The client message of the client message's test, as the original program wrote it: put where
  // its numbers fit (the level's id, the message and the command it acknowledges, the command
  // before its own), masked and sent the way a client's channel does.
  std::vector<uint8_t> message = {0x87, 0xcd, 0xc1, 0xf7, 0x1a, 0x95, 0xa6, 0x86, 0xb2, 0xd5,
                                  0x3c, 0x9e, 0xf0, 0x9b, 0x83, 0x61, 0x62, 0xce, 0x8a, 0x64,
                                  0xa3, 0x18, 0xb0, 0x7d, 0xa4, 0xc8, 0x4e, 0x7f, 0x65, 0xf3,
                                  0x5c, 0x36, 0xb2, 0x05, 0x97, 0x3a, 0x39, 0x27, 0x8b, 0xd0,
                                  0xd1, 0xe1, 0x36, 0x18, 0xf7, 0xd8, 0x77, 0x11, 0x00};
  t.server.server_id = t.server.restarted_server_id = 1234567;
  t.server.game.checksum_feed = 0x51C0FFEE;
  slot.state = cn::Q3SlotState::primed;
  slot.game_state_message = 1;
  slot.command_sequence = 9;
  slot.commands[9] = "print \"hello\"";
  slot.client_command = 2;
  ge::gen3::mask_client_message(message, slot.challenge, slot.commands);
  ge::gen3::Channel channel;
  channel.client = true;
  channel.qport = 48879;
  uint8_t datagram[ge::gen3::kMaxPacket];
  const size_t n = ge::gen3::channel_transmit(channel, message, datagram);
  cn::q3_server_receive(t.server, from, {datagram, n}, 200);
  t.hear();
  CHECK(slot.state == cn::Q3SlotState::active && slot.client_command == 3);
  CHECK(slot.message_acknowledged == 88 && slot.command_acknowledged == 9);
  CHECK(slot.delta_message == -1);  // its first move: nothing to be a delta from yet
  // connected, the command, began with the first move, the two moves after it.
  CHECK(t.heard.size() == 5 && t.heard[1].kind == SK::command && t.heard[1].text == "say hello");
  CHECK(t.heard[2].kind == SK::began && count(t.heard, SK::move) == 2);
  if (t.heard.size() == 5) {
    const cn::Q3Command& last = t.heard[4].move;
    CHECK(last.server_time == 100300 && last.buttons == 2049 && last.weapon == 5);
    CHECK(last.forward_move == 127 && last.right_move == -127 && last.up_move == 127);
    CHECK(last.angles[0] == 100 && last.angles[1] == (-19900 & 0xFFFF));
    CHECK(t.heard[2].move.server_time == 100000 && t.heard[3].move.server_time == 100016);
  }
  CHECK(t.server.damaged == 0);
}

// Datagrams out of the original program's own channel: a client's two (its sequence, its qport,
// the message under the client's mask) and a server's (its sequence, the message under the
// server's mask), read by our ends byte for byte. The second client message acknowledges a server
// command with a percent sign and letters above 127 in it, which the mask's key reads as dots.
TEST(the_original_programs_datagrams_are_read_by_both_ends) {
  const std::vector<uint8_t> first_up = {
      0x01, 0x00, 0x00, 0x00, 0xef, 0xbe, 0x87, 0xcd, 0xc1, 0xf7, 0x1a, 0x95, 0xa6, 0x86,
      0xb2, 0xd5, 0x3c, 0x9e, 0x55, 0xda, 0xab, 0x95, 0xe2, 0x0e, 0x68, 0x56, 0xf4, 0x97,
      0x53, 0x40, 0xbb, 0x37, 0xc3, 0x20, 0x54, 0x2a, 0xa5, 0x8b, 0x67, 0x1a, 0xe4, 0x91,
      0xfd, 0xa7, 0x7b, 0xc4, 0xac, 0x40, 0xe3, 0x8d, 0x40, 0xbf, 0x75, 0xcb, 0xb6};
  const std::vector<uint8_t> second_up = {
      0x02, 0x00, 0x00, 0x00, 0xef, 0xbe, 0x87, 0xcd, 0xc1, 0x17, 0xae, 0x9a, 0x56, 0x43, 0x43,
      0xd5, 0x3c, 0x9e, 0x44, 0xcf, 0x93, 0x19, 0x0a, 0x6f, 0x08, 0x97, 0x52, 0xcb, 0xa9, 0x31,
      0x7f, 0x3b, 0xc9, 0x5e, 0xb4, 0xfb, 0xb7, 0xa2, 0xf6, 0xf6, 0xea, 0xa0, 0x22, 0xb7, 0x15,
      0x88, 0xb6, 0x79, 0xa7, 0x2d, 0x23, 0xc6, 0x8c, 0x99, 0x2b, 0xea, 0xcf, 0x5e, 0xd4, 0x25,
      0x07, 0xc6, 0x04, 0x4f, 0xfd, 0x1b, 0xed, 0xd2, 0xd3, 0x76, 0x05};
  const std::vector<uint8_t> down = {
      0x29, 0x00, 0x00, 0x00, 0x6c, 0x35, 0x22, 0xad, 0x46, 0x8c, 0x4a, 0x9b, 0xa7, 0x66, 0x47,
      0xe4, 0x46, 0xf3, 0x91, 0x49, 0xe6, 0x75, 0x5b, 0xc9, 0x90, 0xb2, 0xc8, 0x55, 0x6b, 0x2d,
      0xcc, 0x61, 0x67, 0xf2, 0xd2, 0x46, 0xa8, 0x45, 0x7b, 0xeb, 0x31, 0xa8, 0x36, 0x90, 0x4a,
      0x81, 0xad, 0x54, 0x12, 0xac, 0xae, 0xf9, 0x00, 0xca, 0xcc, 0x94, 0x5e, 0x4d, 0xb8, 0x56,
      0x08, 0x8d, 0x27, 0x82, 0xb6, 0x0b, 0xb8, 0x01, 0xf3, 0xff, 0xb9, 0x26, 0x08, 0x3d, 0xf3,
      0x2c, 0xc9, 0x3a, 0xfd, 0x03, 0x22, 0xeb, 0x90, 0xe2, 0x13, 0x91, 0xf2, 0xb0, 0xaf, 0x63,
      0xc3, 0x68, 0x87, 0x74, 0x33, 0xea, 0x86, 0x58, 0xab, 0x30, 0xde, 0x86};

  // OUR SERVER END: the client's place as the measured connect packet made it, the level and the
  // commands where the messages' numbers fit.
  Table t;
  const gn::Address from = gn::ipv4(10, 0, 0, 7, 27961);
  t.server.challenges[0] = {from, -1403256822, 0, false};
  cn::q3_server_receive(t.server, from, ge::gen3::oob_connect(kMeasuredInfo), 100);
  cn::Q3ServerSlot& slot = t.server.slots[0];
  t.server.server_id = t.server.restarted_server_id = 1234567;
  t.server.game.checksum_feed = 0x51C0FFEE;
  slot.state = cn::Q3SlotState::primed;
  slot.game_state_message = 1;
  slot.command_sequence = 9;
  slot.commands[9] = "print \"hello\"";
  slot.client_command = 2;
  cn::q3_server_receive(t.server, from, first_up, 200);
  t.hear();
  CHECK(slot.state == cn::Q3SlotState::active && slot.client_command == 3);
  CHECK(slot.message_acknowledged == 88 && slot.command_acknowledged == 9);
  CHECK(t.heard.size() == 5 && t.heard[1].kind == SK::command && t.heard[1].text == "say hello");
  if (t.heard.size() == 5) {
    CHECK(t.heard[2].kind == SK::began && t.heard[2].move.server_time == 100000);
    CHECK(t.heard[4].move.server_time == 100300 && t.heard[4].move.buttons == 2049);
  }
  cn::q3_server_command(t.server, 0, "cp \"50% \xE9t\xE9\"");
  CHECK(slot.command_sequence == 10);
  cn::q3_server_receive(t.server, from, second_up, 1300);
  t.hear();
  CHECK(slot.client_command == 4 && slot.command_acknowledged == 10);
  CHECK(slot.message_acknowledged == 90 && slot.channel.incoming_sequence == 2);
  CHECK(last_news(t).kind == SK::command);
  CHECK(last_news(t).text == "say again, with more words than the key's string is long");
  CHECK(t.server.damaged == 0 && slot.state == cn::Q3SlotState::active);

  // OUR CLIENT END: the level in, its third command the last the server took.
  cn::Q3ClientEnd end;
  const gn::Address server = gn::ipv4(10, 0, 0, 1, 27960);
  cn::q3_client_start(end, {}, [](const gn::Address&, std::span<const uint8_t>) {});
  cn::q3_client_connect(end, server, 0);
  end.stage = cn::Q3ClientStage::primed;
  end.challenge = -1403256822;
  end.channel.client = true;
  end.channel.qport = 48879;
  end.command_sequence = 3;
  end.commands[3] = "say hello";
  end.stream.command_sequence = 9;
  cn::q3_client_receive(end, server, down, 500);
  CHECK(end.stage == cn::Q3ClientStage::active && end.server_message == 41);
  CHECK(end.stream.command_acknowledged == 3 && end.stream.command_sequence == 11);
  CHECK(end.events.size() == 3);
  if (end.events.size() == 3) {
    CHECK(end.events[0].kind == CK::command && end.events[0].sequence == 10);
    CHECK(end.events[0].text == "print \"tick 1\"\n");
    CHECK(end.events[1].kind == CK::command && end.events[1].sequence == 11);
    CHECK(end.events[2].kind == CK::snapshot);
  }
  CHECK(end.stream.game.strings[20] == "models/q3table.md3");
  const cn::Q3Snapshot& snap = end.stream.newest;
  CHECK(snap.valid && snap.message == 41 && snap.delta_message == -1);
  CHECK(snap.server_time == 123450 && snap.flags == 4);
  CHECK(snap.area_bytes == 2 && snap.areas[0] == 0xF0 && snap.areas[1] == 0x0F);
  CHECK(snap.player.command_time == 123400 && snap.player.client == 2);
  CHECK(snap.player.origin[0] == 64.0f && snap.player.origin[1] == -12.5f);
  CHECK(snap.player.origin[2] == 24.0f && snap.player.view_angles[1] == 90.0f);
  CHECK(snap.player.weapon == 5 && snap.player.stats[0] == 100 && snap.player.view_height == 26);
  CHECK(snap.entity_count == 1);
  if (snap.entity_count == 1) {
    const cn::Q3EntityState& e = end.stream.entity(snap, 0);
    CHECK(e.number == 100 && e.type == 2 && e.frame == 3);
    CHECK(e.pos.base[0] == 8.0f && e.pos.base[1] == 3.25f);
  }
}
