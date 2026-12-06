// Quake III Arena's two ends (q3/net/q3_net_server.hpp, q3_net_client.hpp) at one table: a
// client's way in and its first snapshots, whole and then deltas, each equal to what the server
// built; a connect packet and a client message as the original program wrote them, taken by the
// server end; datagrams out of the original program's channel, a client's and a server's, read
// by ours; the refusals and their words; a lost game state sent again; commands arriving once
// and in order through loss, both ways; a gap in a client's commands, a silent client and a kick
// dropping it; flood protection; a reconnect, too soon and in time; a new level, a restart, a
// long config string and a game state in pieces; the rate pacing snapshots; moves riding again
// beside the next message; a stranger's words not taken; and whole sessions over the simulated
// network under loss, replayed to the bit (q3_trial.hpp).
//
// ge:summary Test: Quake III Arena's server and client ends against each other and against
// ge:summary datagrams measured from the original program
// ge:keywords test q3 server-end client-end handshake refusal gamestate reliable delta zombie
// ge:keywords flood reconnect level-change restart rate packet-repeats trial measured-bytes
// ge:skill net shooter testing
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/net/q3_net_client.hpp"
#include "shooters_edge/q3/net/q3_net_server.hpp"
#include "shooters_edge/q3/net/q3_trial.hpp"
#include "shooters_edge/q3/server/q3_adaptive.hpp"
#include "shooters_edge/q3/server/q3_client_message.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"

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
    if (slot < 0 || (snap.flags & cn::kQ3SnapNotActive)) return;
    const cn::Q3SentFrame& sent =
        server.slots[size_t(slot)].frames[size_t(snap.message & (cn::kQ3SnapshotBackup - 1))];
    if (sent.message != snap.message) return;
    seat.snapshots_checked++;
    bool equal = cn::q3_same_bits(snap.player, sent.player) &&
                 snap.entity_count == int32_t(sent.entities.size()) &&
                 snap.area_bytes == sent.area_bytes;
    for (int i = 0; equal && i < snap.entity_count; i++)
      equal = cn::q3_same_bits(seat.end.stream.entity(snap, i), sent.entities[size_t(i)]);
    if (!equal) seat.snapshots_unequal++;
  }

  // The words of the server's last connectionless answer to nobody at the table.
  std::string last_stray() const {
    cn::Q3OobPacket packet;
    if (strays.empty() || !cn::q3_read_oob(strays.back().bytes, packet, false)) return "(none)";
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

bool in_band(const Mail& mail) { return !cn::q3_is_out_of_band(mail.bytes); }

uint64_t digest(std::span<const uint8_t> bytes) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (const uint8_t b : bytes) h = (h ^ b) * 0x100000001b3ull;
  return h;
}

using SK = cn::Q3ServerEvent::Kind;
using CK = cn::Q3ClientEvent::Kind;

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
  CHECK(cn::q3_info_value(t.heard[0].text, "name") == "Ann");
  CHECK(!cn::q3_info_value(t.heard[0].text, "ip").empty());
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

// The connect packet of the adaptive code's test: what the original program packed.
constexpr std::string_view kMeasuredInfo =
    "\\challenge\\-1403256822\\qport\\48879\\protocol\\68\\name\\UnnamedPlayer\\rate\\25000"
    "\\snaps\\20\\model\\sarge\\headmodel\\sarge\\team_model\\james\\team_headmodel\\*james"
    "\\color1\\4\\color2\\5\\handicap\\100\\sex\\male\\cl_anonymous\\0\\cg_predictItems\\1"
    "\\teamtask\\0\\cl_guid\\0123456789ABCDEF0123456789ABCDEF";

TEST(the_original_programs_connect_packet_and_message_are_taken) {
  Table t;
  const gn::Address from = gn::ipv4(10, 0, 0, 7, 27961);
  // The server handed this address the challenge the packet answers.
  t.server.challenges[0] = {from, -1403256822, 0, false};
  const std::vector<uint8_t> packet = cn::q3_oob_connect(kMeasuredInfo);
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
  CHECK(cn::q3_info_value(slot.info, "cl_guid") == "0123456789ABCDEF0123456789ABCDEF");
  CHECK(cn::q3_info_value(slot.info, "ip") == gn::to_string(from));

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
  cn::q3_mask_client_message(message, slot.challenge, slot.commands);
  cn::Q3Channel channel;
  channel.client = true;
  channel.qport = 48879;
  uint8_t datagram[cn::kQ3MaxPacket];
  const size_t n = cn::q3_channel_transmit(channel, message, datagram);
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
  cn::q3_server_receive(t.server, from, cn::q3_oob_connect(kMeasuredInfo), 100);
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

TEST(a_player_on_the_servers_own_network_is_sent_every_frame_unless_told_not_to) {
  for (const bool forced : {true, false}) {
    cn::Q3ServerConfig config;
    config.lan_force_rate = forced;
    Table t(config);
    Seat& far = t.sit("\\name\\Far\\rate\\2000\\snaps\\5");
    Seat& near = t.sit("\\name\\Near\\rate\\2000\\snaps\\5");
    near.address = gn::ipv4(192, 168, 1, 5, 27960);
    Seat& link = t.sit("\\name\\Link\\rate\\25000\\snaps\\5");
    link.address = gn::Address{
        gn::Family::ipv6, {0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7}, 27960};
    t.run(1500);
    CHECK(far.end.stage == cn::Q3ClientStage::active && near.end.stage == far.end.stage);
    const uint64_t far_before = far.end.snapshots, near_before = near.end.snapshots;
    t.run(2000);
    const uint64_t far_got = far.end.snapshots - far_before;
    const uint64_t near_got = near.end.snapshots - near_before;
    CHECK_MSG(far_got >= 8 && far_got <= 12, std::to_string(far_got));
    if (forced) CHECK(link.end.snapshots + 2 >= near.end.snapshots);  // sat a moment later
    if (forced)
      CHECK_MSG(near_got >= 38, std::to_string(near_got));  // every 50 ms frame of the table
    else
      CHECK_MSG(near_got >= 8 && near_got <= 12, std::to_string(near_got));
  }
}

TEST(the_handshakes_round_trip_is_held_to_the_ping_limits_except_on_the_own_network) {
  cn::Q3ServerConfig config;
  config.min_ping = 500;  // the table's handshake takes a step or two of 10 ms
  {
    Table t(config);
    Seat& far = t.sit("\\name\\Far");
    Seat& near = t.sit("\\name\\Near");
    near.address = gn::ipv4(10, 0, 0, 5, 27960);
    t.run(600);
    const cn::Q3ClientEvent* refused = first(far, CK::refused);
    CHECK(refused && refused->text == "This server takes high pings only.\n");
    CHECK(far.end.stage < cn::Q3ClientStage::connected);
    CHECK(near.end.stage >= cn::Q3ClientStage::primed);
  }
  config.min_ping = 0;
  config.max_ping = 5;
  {
    Table t(config);
    Seat& far = t.sit("\\name\\Far");
    t.run(600);
    const cn::Q3ClientEvent* refused = first(far, CK::refused);
    CHECK(refused && refused->text == "This server takes low pings only.\n");
    CHECK(far.end.stage < cn::Q3ClientStage::connected);
  }
  config.min_ping = 5;
  config.max_ping = 500;
  Table t(config);
  Seat& far = t.sit("\\name\\Far");
  t.run(600);
  CHECK(first(far, CK::refused) == nullptr && far.end.stage >= cn::Q3ClientStage::primed);
}

TEST(the_remote_console_is_refused_slowed_and_hands_a_line_on_as_written) {
  const gn::Address from = gn::ipv4(10, 0, 0, 9, 27960);
  {
    Table none;  // no password set: nobody runs a line
    cn::q3_server_receive(none.server, from, cn::q3_oob_text("rcon secret status"), 1000);
    CHECK_MSG(none.last_stray() == "print|No rconpassword set on the server.\n", none.last_stray());
    CHECK(none.server.rcon_asked.empty() && none.server.rcon_refused == 1);
  }
  cn::Q3ServerConfig config;
  config.rcon_password = "secret";
  Table t(config);
  cn::q3_server_receive(t.server, from, cn::q3_oob_text("rcon guess map q3dm1"), 1000);
  CHECK_MSG(t.last_stray() == "print|Bad rconpassword.\n", t.last_stray());
  CHECK(t.server.rcon_asked.empty());
  CHECK(t.server.rcon_notes.size() == 1 &&
        t.server.rcon_notes[0] == "Bad rcon from 10.0.0.9:27960: map q3dm1");
  // Half a second passes between two, whoever sends them and whatever they hold.
  cn::q3_server_receive(t.server, from, cn::q3_oob_text("rcon secret status"), 1400);
  CHECK(t.strays.size() == 1 && t.server.rcon_asked.empty());
  cn::q3_server_receive(t.server, from, cn::q3_oob_text("rcon \"secret\"  say \"two  words\" ok"),
                        1500);
  CHECK(t.strays.size() == 1 && t.server.rcon_runs == 1);
  CHECK(t.server.rcon_asked.size() == 1 && t.server.rcon_asked[0].from == from);
  if (!t.server.rcon_asked.empty())
    CHECK_MSG(t.server.rcon_asked[0].line == "say \"two  words\" ok", t.server.rcon_asked[0].line);
  CHECK(t.server.rcon_notes.back() == "Rcon from 10.0.0.9:27960: say \"two  words\" ok");
  for (const std::string& note : t.server.rcon_notes) CHECK(note.find("secret") == note.npos);
}

TEST(a_remote_consoles_answer_goes_back_in_packets_of_whole_lines) {
  Table t;
  const gn::Address to = gn::ipv4(10, 0, 0, 9, 27960);
  std::string text;
  for (int i = 0; i < 60; i++) text += "row " + std::to_string(i) + std::string(40, '.') + "\n";
  text += std::string(2300, 'x') + "\n";  // one line longer than a packet
  cn::q3_server_rcon_answer(t.server, to, text);
  std::string back;
  for (const Mail& mail : t.strays) {
    cn::Q3OobPacket packet;
    CHECK(cn::q3_read_oob(mail.bytes, packet, false) && packet.line == "print");
    CHECK(packet.rest.size() <= cn::kQ3RconPacket && !packet.rest.empty());
    back += packet.rest;
  }
  CHECK(t.strays.size() == 6 && back == text);
  CHECK(t.strays[0].bytes.size() > 900);  // filled with whole lines, not one a packet
  t.strays.clear();
  cn::q3_server_rcon_answer(t.server, to, "");  // a line that said nothing is still answered
  CHECK(t.strays.size() == 1 && t.last_stray() == "print|");
}

TEST(reserved_slots_seat_only_the_private_password_and_browsers_are_told_the_rest) {
  cn::Q3ServerConfig config;
  config.max_clients = 3;
  config.private_clients = 1;
  config.private_password = "inner";
  Table t(config);
  CHECK(cn::q3_server_browse_facts(t.server).max_clients == 2);
  Seat& ann = t.sit("\\name\\Ann");
  Seat& bob = t.sit("\\name\\Bob\\password\\guess");
  t.run(300);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::free);
  CHECK(t.server.slots[1].name == "Ann" && t.server.slots[2].name == "Bob");
  Seat& cy = t.sit("\\name\\Cy");
  t.run(300);
  const cn::Q3ClientEvent* refused = first(cy, CK::refused);
  CHECK(refused && refused->text == "Server is full.\n");
  Seat& dee = t.sit("\\name\\Dee\\password\\inner");
  t.run(300);
  CHECK(t.server.slots[0].name == "Dee" && dee.end.stage >= cn::Q3ClientStage::primed);
  CHECK(ann.end.stage >= cn::Q3ClientStage::primed && bob.end.stage >= cn::Q3ClientStage::primed);
  // A remote console's answer reaches a player in the game as words to say.
  cn::q3_server_rcon_answer(t.server, t.server.slots[0].address, "map: yard\n");
  t.run(100);
  const cn::Q3ClientEvent* printed = first(dee, CK::printed);
  CHECK(printed && printed->text == "map: yard\n");
  CHECK(first(ann, CK::printed) == nullptr);
}

// The game's clock runs ahead of the end's (a level before left it there); the empty snapshots a
// client let go is still sent go on from the game's time, so it reads why and does not fault.
TEST(a_client_let_go_is_never_shown_an_earlier_time) {
  Table t;
  t.game_ahead = 50000;
  Seat& ann = t.sit();
  t.run(400);
  const int32_t before = ann.end.stream.newest.server_time;
  CHECK(before > 50000);
  cn::q3_server_drop(t.server, 0, "was kicked");
  int32_t least = before;
  for (int i = 0; i < 10; i++) {
    t.run(50);
    least = std::min(least, ann.end.stream.newest.server_time);
  }
  CHECK_MSG(least >= before, std::to_string(least) + " after " + std::to_string(before));
  const cn::Q3ClientEvent* dropped = first(ann, CK::dropped);
  CHECK(dropped && dropped->text.find("was kicked") != std::string::npos);
}

// A server may ask a client to say a word back, out of band; nobody else is answered.
TEST(a_servers_echo_is_answered_with_its_word_and_a_strangers_is_not) {
  Table t;
  Seat& ann = t.sit();
  t.run(300);
  std::vector<std::string> said;
  t.lose = [&](bool up, const Mail& mail) {
    cn::Q3OobPacket packet;
    if (up && cn::q3_is_out_of_band(mail.bytes) && cn::q3_read_oob(mail.bytes, packet, false))
      said.push_back(packet.line);
    return false;
  };
  ann.inbox.push_back({gn::sim_address(9, 27960), cn::q3_oob_text("echo intruder")});
  t.run(50);
  CHECK(said.empty());
  ann.inbox.push_back({t.server_address, cn::q3_oob_text("echo marco polo")});
  t.run(50);
  CHECK_MSG(said.size() == 1 && said[0] == "marco", said.empty() ? "(none)" : said[0]);
}

// The channel watched from the server's console: every datagram, or only what went wrong.
TEST(the_server_notes_a_channels_datagrams_and_its_losses_when_asked) {
  Table t;
  t.sit();
  t.run(300);
  CHECK(t.server.channel_notes.empty());
  t.server.config.show_packets = true;
  t.run(100);
  int in = 0, out = 0;
  for (const std::string& line : t.server.channel_notes) {
    in += line.find(" in: ") != std::string::npos ? 1 : 0;
    out += line.find(" out: ") != std::string::npos ? 1 : 0;
  }
  CHECK_MSG(in >= 2 && out >= 1, std::to_string(in) + " in, " + std::to_string(out) + " out");
  CHECK(t.server.channel_notes.size() <= 512);
  t.server.config.show_packets = false;
  t.server.config.show_drop = true;
  t.server.channel_notes.clear();
  t.run(100);
  CHECK(t.server.channel_notes.empty());  // nothing lost, nothing said
  int ups = 0;
  t.lose = [&](bool up, const Mail&) {
    if (!up) return false;
    ups++;
    return ups >= 3 && ups <= 5;
  };
  t.run(600);
  CHECK(t.server.channel_notes.size() == 1);
  CHECK_MSG(!t.server.channel_notes.empty() &&
                t.server.channel_notes[0].find(" lost 3 before message ") != std::string::npos,
            t.server.channel_notes.empty() ? "(none)" : t.server.channel_notes[0]);
}

TEST(a_connect_is_refused_in_words) {
  cn::Q3ServerConfig config;
  config.max_clients = 1;
  Table t(config);
  const gn::Address from = gn::ipv4(10, 0, 0, 9, 27960);
  cn::q3_server_receive(t.server, from, cn::q3_oob_text("getchallenge"), 10);
  cn::Q3OobPacket answer;
  CHECK(t.strays.size() == 1 && cn::q3_read_oob(t.strays[0].bytes, answer, false));
  CHECK(answer.command() == "challengeResponse");
  const std::string challenge(answer.word(1));
  // Asked again before it connects, an address is told the same number.
  cn::q3_server_receive(t.server, from, cn::q3_oob_text("getchallenge"), 500);
  CHECK(cn::q3_read_oob(t.strays.back().bytes, answer, false) && answer.word(1) == challenge);

  const auto connect = [&](const std::string& info, int32_t now) {
    cn::q3_server_receive(t.server, from, cn::q3_oob_connect(info), now);
    return t.last_stray();
  };
  CHECK(connect("\\challenge\\" + challenge + "\\qport\\7\\protocol\\67\\name\\Old", 600) ==
        "print|Server uses protocol version 68.\n");
  CHECK(connect("\\challenge\\12345\\qport\\7\\protocol\\68\\name\\Guess", 700) ==
        "print|No or bad challenge for address.\n");
  // The game's own refusal, in its words.
  t.server.admit = [](int, const std::string& info) {
    return cn::q3_info_value(info, "name") == "Banned" ? std::string("You are banned.")
                                                       : std::string();
  };
  CHECK(connect("\\challenge\\" + challenge + "\\qport\\7\\protocol\\68\\name\\Banned", 800) ==
        "print|You are banned.\n");
  CHECK(t.server.slots[0].state == cn::Q3SlotState::free && t.server.connects == 0);
  CHECK(t.server.refused == 3);

  // A full server: the client is told, and keeps asking.
  Seat& ann = t.sit();
  t.run(200);
  CHECK(ann.end.stage >= cn::Q3ClientStage::primed);
  Seat& bob = t.sit("\\name\\Bob");
  t.run(200);
  const cn::Q3ClientEvent* refused = first(bob, CK::refused);
  CHECK(refused && refused->text == "Server is full.\n");
  CHECK(bob.end.stage == cn::Q3ClientStage::connecting);
  // When the place is free again its next try gets it.
  cn::q3_server_drop(t.server, 0, "was kicked");
  t.run(6000);
  CHECK(bob.end.stage == cn::Q3ClientStage::active && t.server.slots[0].name == "Bob");
  CHECK(ann.end.stage == cn::Q3ClientStage::idle);
  const cn::Q3ClientEvent* dropped = first(ann, CK::dropped);
  CHECK(dropped && dropped->text == "was kicked");
}

TEST(a_lost_game_state_is_sent_again) {
  Table t;
  // The level's message is lost on its way down; the handshake's packets are not.
  t.lose = [&t](bool up, const Mail& mail) { return !up && in_band(mail) && t.now < 500; };
  Seat& ann = t.sit();
  t.run(450);
  CHECK(ann.end.stage == cn::Q3ClientStage::connected && t.server.slots[0].game_states == 1);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::primed);
  // The server's empty snapshot a second later tells the client something was sent; its next
  // message says it has that and still knows no level.
  t.run(2500);
  CHECK(t.server.slots[0].game_states == 2 && ann.end.game_states == 1);
  CHECK(ann.end.stage == cn::Q3ClientStage::active);
  CHECK(count(t.heard, SK::began) == 1 && ann.snapshots_unequal == 0);
}

TEST(commands_arrive_once_and_in_order_through_loss) {
  cn::Q3ServerConfig config;
  config.flood_protect = false;
  Table t(config);
  Seat& ann = t.sit();
  t.run(300);
  // Four datagrams in ten are lost each way, in runs.
  uint32_t dice = 12345;
  t.lose = [&dice](bool, const Mail& mail) {
    dice = dice * 1664525u + 1013904223u;
    return in_band(mail) && (dice >> 16) % 10 < 4;
  };
  for (int i = 1; i <= 40; i++) {
    cn::q3_server_command(t.server, 0, "print \"line " + std::to_string(i) + "\"");
    cn::q3_client_command(ann.end, "say word " + std::to_string(i));
    t.run(100);
  }
  t.lose = nullptr;
  t.run(500);
  const std::vector<std::string> lines = commands_heard(ann, "print \"line ");
  CHECK(lines.size() == 40);
  for (size_t i = 0; i < lines.size(); i++)
    CHECK(lines[i] == "print \"line " + std::to_string(i + 1) + "\"");
  int said = 0;
  for (const cn::Q3ServerEvent& e : t.heard)
    if (e.kind == SK::command) CHECK(e.text == "say word " + std::to_string(++said));
  CHECK(said == 40);
  // Each went out more than once to get there, and nothing is owed at the end.
  CHECK(t.server.slots[0].command_sends > 60 && ann.end.command_sends > 60);
  CHECK(t.server.slots[0].command_acknowledged == t.server.slots[0].command_sequence);
  CHECK(ann.end.stream.command_acknowledged == ann.end.command_sequence);
  CHECK(ann.end.stage == cn::Q3ClientStage::active && ann.snapshots_unequal == 0);
  CHECK(ann.end.snapshots_thrown == 0 || ann.end.snapshots > ann.end.snapshots_thrown);
}

TEST(a_gap_in_a_clients_commands_drops_it) {
  Table t;
  Seat& ann = t.sit();
  t.run(500);
  // A client whose command 1 never was: its next message starts at 2.
  ann.end.command_sequence = 2;
  ann.end.stream.command_acknowledged = 1;
  ann.end.commands[2] = "say after the gap";
  t.run(200);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::zombie);
  CHECK(t.heard.back().kind == SK::dropped && t.heard.back().text == "Lost reliable commands");
  // The client is told why, and its place is kept a while so that can reach it, then freed.
  const cn::Q3ClientEvent* dropped = first(ann, CK::dropped);
  CHECK(dropped && dropped->text == "Lost reliable commands");
  CHECK(ann.end.stage == cn::Q3ClientStage::idle);
  CHECK(!commands_heard(ann, "print \"Ann^7 Lost reliable commands").empty());
  t.run(2500);
  CHECK(t.server.slots[0].state == cn::Q3SlotState::free);
}

TEST(more_unacknowledged_commands_than_the_ring_drops_a_client) {
  Table t;
  Seat& ann = t.sit();
  t.run(500);
  for (int i = 0; i < cn::kQ3ReliableCommands; i++)
    cn::q3_server_command(t.server, 0, "print \"" + std::to_string(i) + "\"");
  CHECK(t.server.slots[0].state == cn::Q3SlotState::active);
  cn::q3_server_command(t.server, 0, "print \"one too many\"");
  t.hear();
  CHECK(t.server.slots[0].state == cn::Q3SlotState::zombie);
  CHECK(t.heard.back().kind == SK::dropped && t.heard.back().text == "Server command overflow");
  (void)ann;
}

TEST(flood_protection_takes_one_command_a_second) {
  Table t;
  Seat& ann = t.sit();
  t.run(500);
  cn::q3_client_command(ann.end, "say one");
  cn::q3_client_command(ann.end, "say two");
  cn::q3_client_command(ann.end, "say three");
  t.run(300);
  CHECK(count(t.heard, SK::command) == 1);
  // The others were taken off the wire all the same: they are not sent again.
  CHECK(t.server.slots[0].client_command == 3 && ann.end.stream.command_acknowledged == 3);
  t.run(1000);
  cn::q3_client_command(ann.end, "say four");
  t.run(200);
  CHECK(count(t.heard, SK::command) == 2 && last_news(t).text == "say four");
  // New info is the end's own word, flood or not.
  cn::q3_client_set_info(ann.end, "\\name\\Anna\\rate\\8000\\snaps\\10");
  t.run(200);
  CHECK(last_news(t).kind == SK::info_changed);
  CHECK(t.server.slots[0].name == "Anna" && t.server.slots[0].rate == 8000);
  CHECK(t.server.slots[0].snapshot_ms == 100);
}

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
  CHECK(dropped && dropped->text == "Server connection timed out");
  CHECK(ann.end.stage == cn::Q3ClientStage::idle);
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
  CHECK((ann.flags_seen & cn::kQ3SnapServerCount) != 0);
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
  CHECK((ann.flags_seen & cn::kQ3SnapServerCount) == 0);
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
  CHECK(slot.rate_delayed && (slow.flags_seen & cn::kQ3SnapRateDelayed) != 0);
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
  const std::vector<uint8_t> bye = cn::q3_oob_text("disconnect");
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
  const std::vector<uint8_t> answer = cn::q3_oob_text("connectResponse");
  cn::q3_client_receive(ann.end, stranger, answer, t.now);
  CHECK(heard("A connect answer came from 10.9.9.9:27960"));
  cn::q3_client_receive(ann.end, t.server_address, answer, t.now);
  CHECK(heard("A second connect answer came"));
  cn::q3_client_receive(ann.end, t.server_address, cn::q3_oob_text("challengeResponse 7"), t.now);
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
TEST(this_machine_is_loopback_alone) {
  CHECK(cn::q3_this_machine(gn::ipv4(127, 0, 0, 1, 27960)));
  CHECK(cn::q3_this_machine(gn::ipv4(127, 1, 2, 3, 27960)));
  CHECK(!cn::q3_this_machine(gn::ipv4(10, 0, 0, 7, 27961)));
  CHECK(!cn::q3_this_machine(gn::ipv4(192, 168, 1, 127, 27961)));
}

}  // namespace
