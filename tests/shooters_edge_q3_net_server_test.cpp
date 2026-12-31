// Quake III Arena's server end towards its clients: the own network sent every frame; the
// handshake's ping limits; the remote console; reserved slots; a client let go; the echo; channel
// notes; refusals in words; a lost game state sent again; commands once and in order through loss;
// a gap or too many unacknowledged commands dropping a client; flood protection.
//
// ge:summary Tests: Quake III Arena's server end: ping limits, remote console, slots, refusals,
// ge:summary commands
// ge:keywords test q3 server-end rcon reserved-slots refusal gamestate reliable commands
// ge:keywords flood-protection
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
    cn::q3_server_receive(none.server, from, ge::gen3::oob_text("rcon secret status"), 1000);
    CHECK_MSG(none.last_stray() == "print|No rconpassword set on the server.\n", none.last_stray());
    CHECK(none.server.rcon_asked.empty() && none.server.rcon_refused == 1);
  }
  cn::Q3ServerConfig config;
  config.rcon_password = "secret";
  Table t(config);
  cn::q3_server_receive(t.server, from, ge::gen3::oob_text("rcon guess map q3dm1"), 1000);
  CHECK_MSG(t.last_stray() == "print|Bad rconpassword.\n", t.last_stray());
  CHECK(t.server.rcon_asked.empty());
  CHECK(t.server.rcon_notes.size() == 1 &&
        t.server.rcon_notes[0] == "Bad rcon from 10.0.0.9:27960: map q3dm1");
  // Half a second passes between two, whoever sends them and whatever they hold.
  cn::q3_server_receive(t.server, from, ge::gen3::oob_text("rcon secret status"), 1400);
  CHECK(t.strays.size() == 1 && t.server.rcon_asked.empty());
  cn::q3_server_receive(t.server, from,
                        ge::gen3::oob_text("rcon \"secret\"  say \"two  words\" ok"), 1500);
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
    ge::gen3::OobPacket packet;
    CHECK(ge::gen3::read_oob(mail.bytes, packet, false) && packet.line == "print");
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
    ge::gen3::OobPacket packet;
    if (up && ge::gen3::is_out_of_band(mail.bytes) && ge::gen3::read_oob(mail.bytes, packet, false))
      said.push_back(packet.line);
    return false;
  };
  ann.inbox.push_back({gn::sim_address(9, 27960), ge::gen3::oob_text("echo intruder")});
  t.run(50);
  CHECK(said.empty());
  ann.inbox.push_back({t.server_address, ge::gen3::oob_text("echo marco polo")});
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
  cn::q3_server_receive(t.server, from, ge::gen3::oob_text("getchallenge"), 10);
  ge::gen3::OobPacket answer;
  CHECK(t.strays.size() == 1 && ge::gen3::read_oob(t.strays[0].bytes, answer, false));
  CHECK(answer.command() == "challengeResponse");
  const std::string challenge(answer.word(1));
  // Asked again before it connects, an address is told the same number.
  cn::q3_server_receive(t.server, from, ge::gen3::oob_text("getchallenge"), 500);
  CHECK(ge::gen3::read_oob(t.strays.back().bytes, answer, false) && answer.word(1) == challenge);

  const auto connect = [&](const std::string& info, int32_t now) {
    cn::q3_server_receive(t.server, from, ge::gen3::oob_connect(info), now);
    return t.last_stray();
  };
  CHECK(connect("\\challenge\\" + challenge + "\\qport\\7\\protocol\\67\\name\\Old", 600) ==
        "print|Server uses protocol version 68.\n");
  CHECK(connect("\\challenge\\12345\\qport\\7\\protocol\\68\\name\\Guess", 700) ==
        "print|No or bad challenge for address.\n");
  // The game's own refusal, in its words.
  t.server.admit = [](int, const std::string& info) {
    return ge::gen3::packet_info_value(info, "name") == "Banned" ? std::string("You are banned.")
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
  for (int i = 0; i < ge::gen3::kReliableCommands; i++)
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
