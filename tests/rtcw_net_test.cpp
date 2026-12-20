// Return to Castle Wolfenstein's two ends (rtcw/net/rtcw_net.hpp) at one table, for each release:
// a client's way in and its snapshots, whole and then deltas, each equal to what the server built;
// the session's messages kept as a recording the game's reader takes; a stranger turned away by a
// single player server and taken by a multiplayer one; a client of the other release refused by
// its protocol; the game's own packs.
//
// ge:summary Test: Return to Castle Wolfenstein's client getting in over each release, its
// ge:summary snapshots and recordings, strangers and the other release refused, stock packs
// ge:keywords test rtcw server-end client-end handshake snapshot delta recording protocol
// ge:keywords stock-pack single-player-local
// ge:skill net shooter testing

#include "shooters_edge/rtcw/net/rtcw_net.hpp"
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo.hpp"

namespace {

namespace cn = shooters_edge::net;
namespace sc = shooters_edge::client;
namespace gn = ge::net;
namespace g3 = ge::gen3;

struct Mail {
  gn::Address from;
  std::vector<uint8_t> bytes;
};

template <class G>
struct Seat {
  g3::ClientEnd<G> end;
  gn::Address address;
  std::deque<Mail> inbox;
  std::vector<g3::ClientEvent> heard;
  int snapshots_unequal = 0, snapshots_checked = 0;
};

// A server end of release G, its clients and the datagrams between them, stepped 10 ms at a time.
// The game is the least that puts the ends to work: a player moved by its moves, a few entities
// that move. `game_type` goes into the server info (the campaign's type makes it single player).
template <class G>
struct Table {
  using Records = typename G::Records;
  g3::ServerEnd<G> server;
  gn::Address server_address;
  std::deque<Mail> to_server;
  std::vector<Mail> strays;           // what the server sent to nobody at the table
  std::vector<std::string> connects;  // every connect packet a client sent, as bytes
  std::vector<std::unique_ptr<Seat<G>>> seats;
  std::vector<typename Records::Player> players;
  std::vector<bool> in_game;
  int32_t now = 0;
  int entities = 6;

  explicit Table(int32_t game_type, gn::Address at = gn::loopback_v4(27960)) : server_address(at) {
    g3::server_start(server, g3::ServerConfig{},
                     [this](const gn::Address& to, std::span<const uint8_t> d) {
                       Mail mail{server_address, {d.begin(), d.end()}};
                       for (auto& seat : seats)
                         if (seat->address == to) {
                           seat->inbox.push_back(std::move(mail));
                           return;
                         }
                       mail.from = to;
                       strays.push_back(std::move(mail));
                     });
    players.resize(server.slots.size());
    in_game.resize(server.slots.size());
    server.game.strings[g3::kCsServerInfo] = "\\mapname\\village1\\sv_hostname\\the table" +
                                             std::string("\\g_gametype\\") +
                                             std::to_string(game_type);
    server.game.strings[g3::kCsSystemInfo] = "\\sv_serverid\\7";
    server.game.strings[30] = "models/mapobjects/barrel.md3";
    for (int i = 0; i < entities; i++)
      server.game.baselines[size_t(100) + size_t(i)].number = 100 + i;
    server.game.checksum_feed = 0x5EED0001;
    g3::server_level(server, 7);
  }

  template <class Other = G>
  Seat<Other>& sit_as(std::vector<std::unique_ptr<Seat<Other>>>& into, const gn::Address& address) {
    Seat<Other>& seat = *into.emplace_back(std::make_unique<Seat<Other>>());
    seat.address = address;
    g3::ClientConfig config;
    config.qport = uint16_t(2000 + into.size());
    config.info = "\\name\\BJ\\rate\\25000\\snaps\\20";
    Seat<Other>* at = &seat;
    g3::client_start(seat.end, config, [this, at](const gn::Address&, std::span<const uint8_t> d) {
      const std::string text(d.begin(), d.end());
      if (text.starts_with("\xFF\xFF\xFF\xFF"
                           "connect "))
        connects.push_back(text);
      to_server.push_back(Mail{at->address, {d.begin(), d.end()}});
    });
    g3::client_connect(seat.end, server_address, now);
    return seat;
  }
  Seat<G>& sit(const gn::Address& address) { return sit_as<G>(seats, address); }

  int slot_of(const Seat<G>& seat) const {
    for (size_t i = 0; i < server.slots.size(); i++)
      if (server.slots[i].state != g3::SlotState::free && server.slots[i].address == seat.address)
        return int(i);
    return -1;
  }

  void hear() {
    for (const g3::ServerEvent<G>& e : server.events) {
      typename Records::Player& p = players[size_t(e.slot)];
      using K = typename g3::ServerEvent<G>::Kind;
      if (e.kind == K::began) {
        p = {};
        p.client = e.slot;
        p.stats[0] = 100;
        in_game[size_t(e.slot)] = true;
      } else if (e.kind == K::move) {
        p.command_time = e.move.server_time;
        p.origin[0] += float(e.move.forward_move) / 127.0f;
        p.weapon = e.move.weapon;
      } else if (e.kind == K::dropped) {
        in_game[size_t(e.slot)] = false;
      }
    }
    server.events.clear();
  }

  void check_snapshot(Seat<G>& seat) {
    const auto& snap = seat.end.stream.newest;
    const int slot = slot_of(seat);
    if (slot < 0 || (snap.flags & g3::kSnapNotActive)) return;
    const auto& sent =
        server.slots[size_t(slot)].frames[size_t(snap.message & (g3::kSnapshotBackup - 1))];
    if (sent.message != snap.message) return;
    seat.snapshots_checked++;
    bool equal = g3::same_bits(snap.player, sent.player) &&
                 snap.entity_count == int32_t(sent.entities.size());
    for (int i = 0; equal && i < snap.entity_count; i++)
      equal = g3::same_bits(seat.end.stream.entity(snap, i), sent.entities[size_t(i)]);
    if (!equal) seat.snapshots_unequal++;
  }

  // Every datagram to the server delivered, then the server's frame and snapshots, then each of
  // `ends` reads its mail and moves.
  template <class Other>
  void seats_step(std::vector<std::unique_ptr<Seat<Other>>>& those, bool check) {
    for (auto& held : those) {
      Seat<Other>& seat = *held;
      while (!seat.inbox.empty()) {
        const Mail mail = std::move(seat.inbox.front());
        seat.inbox.pop_front();
        g3::client_receive(seat.end, mail.from, mail.bytes, now);
        if constexpr (std::is_same_v<Other, G>)
          for (const g3::ClientEvent& e : seat.end.events)
            if (check && e.kind == g3::ClientEvent::Kind::snapshot) check_snapshot(seat);
        for (g3::ClientEvent& e : seat.end.events) seat.heard.push_back(std::move(e));
        seat.end.events.clear();
      }
      g3::client_frame(seat.end, now);
      if (seat.end.stage >= g3::ClientStage::primed) {
        typename Other::Command move = {};
        move.server_time = now;
        move.angles[1] = now & 0xFFFF;
        move.forward_move = 127;
        move.weapon = uint8_t(2 + now / 1000 % 6);
        g3::client_move(seat.end, move, now);
      }
      for (g3::ClientEvent& e : seat.end.events) seat.heard.push_back(std::move(e));
      seat.end.events.clear();
    }
  }

  void step() {
    now += 10;
    while (!to_server.empty()) {
      const Mail mail = std::move(to_server.front());
      to_server.pop_front();
      g3::server_receive(server, mail.from, mail.bytes, now);
    }
    if (now % 50 == 0) g3::server_frame(server, now);
    hear();
    if (now % 50 == 0) {
      for (size_t s = 0; s < server.slots.size(); s++) {
        if (!in_game[s] || !g3::server_snapshot_due(server, int(s), now)) continue;
        std::vector<typename Records::Entity> seen(static_cast<size_t>(entities));
        const int32_t frame = now / 50;
        for (int i = 0; i < entities; i++) {
          seen[size_t(i)].number = 100 + i;
          seen[size_t(i)].pos.base[0] = float(frame * (i % 3) + i);
          seen[size_t(i)].frame = (now / 100 + i) & 7;
        }
        const uint8_t areas[2] = {0xF0, 0x0F};
        g3::SnapshotOut<Records> snap;
        snap.server_time = now;
        snap.areas = areas;
        snap.player = &players[s];
        snap.entities = seen;
        g3::server_snapshot(server, int(s), snap, now);
      }
      hear();
    }
    seats_step(seats, true);
  }
  void run(int32_t ms) {
    for (const int32_t until = now + ms; now < until;) step();
  }

  // The words of the server's last connectionless answer to nobody at the table.
  std::string last_stray() const {
    g3::OobPacket packet;
    if (strays.empty() || !g3::read_oob(strays.back().bytes, packet, false)) return "(none)";
    return packet.line + "|" + packet.rest;
  }
};

// A player on this machine joins a server of release G and plays two seconds: four datagrams
// in, then a snapshot every server frame, the first whole and the rest deltas, each what the
// server built; the messages kept are a recording the game's reader takes.
template <class G>
void a_player_joins_and_plays(int32_t game_type) {
  Table<G> t(game_type);
  Seat<G>& bj = t.sit(gn::loopback_v4(27961));
  std::vector<uint8_t> file;
  bj.end.on_message = [&file](int32_t sequence, std::span<const uint8_t> message) {
    sc::rtcw_demo_append(file, sequence, message);
  };
  t.run(100);
  // The connect packet: plain text in single player (its info follows in quotes), packed in
  // multiplayer.
  CHECK(!t.connects.empty());
  for (const std::string& c : t.connects)
    CHECK((c.size() > 13 && c[12] == '"' && c.find("\\protocol\\") != std::string::npos) ==
          !G::kConnectPacked);
  t.run(1900);
  sc::rtcw_demo_end(file);
  CHECK(t.server.challenges_sent == 1 && t.server.connects == 1 && t.server.refused == 0);
  CHECK(bj.end.stage == g3::ClientStage::active);
  CHECK(t.server.slots[0].state == g3::SlotState::active && t.server.slots[0].name == "BJ");
  CHECK(bj.end.stream.game.strings[30] == "models/mapobjects/barrel.md3");
  CHECK(bj.end.stream.game.checksum_feed == 0x5EED0001);
  CHECK(t.server.slots[0].snapshots_whole == 1 && t.server.slots[0].snapshots_delta > 30);
  CHECK(bj.snapshots_checked > 30 && bj.snapshots_unequal == 0);
  CHECK(bj.end.stream.newest.player.command_time > 1800);
  CHECK(bj.end.stream.newest.player.weapon == 3);
  CHECK(t.server.damaged == 0 && t.server.strangers == 0);
  sc::RtcwDemoFacts facts;
  std::string error;
  CHECK_MSG(sc::rtcw_demo_facts<typename G::Records>(file, facts, error), error);
  CHECK(facts.map == "village1" && facts.game_states == 1 && facts.unusable == 0);
  CHECK(facts.snapshots == int32_t(bj.end.snapshots) && facts.snapshots > 30);
  CHECK(facts.most_entities == t.entities);
}

}  // namespace

TEST(a_player_joins_a_campaign_server_and_plays) {
  a_player_joins_and_plays<cn::RtcwSpEndGame>(ge::classic::kRtcwGameSingle);
}

TEST(a_player_joins_a_multiplayer_server_and_plays) {
  a_player_joins_and_plays<cn::RtcwMpEndGame>(ge::classic::kRtcwGameObjective);
}

// The campaign is the player's alone: a client from another machine is never handed a challenge,
// so it never gets in. A multiplayer server takes it.
TEST(a_campaign_server_turns_away_another_machine) {
  Table<cn::RtcwSpEndGame> campaign(ge::classic::kRtcwGameSingle, gn::ipv4(10, 0, 0, 1, 27960));
  auto& stranger = campaign.sit(gn::ipv4(10, 0, 0, 2, 27960));
  campaign.run(1000);
  CHECK(campaign.server.challenges_sent == 0 && campaign.server.connects == 0);
  CHECK(stranger.end.stage < g3::ClientStage::primed);
  Table<cn::RtcwMpEndGame> team(ge::classic::kRtcwGameStopwatch, gn::ipv4(10, 0, 0, 1, 27960));
  auto& player = team.sit(gn::ipv4(10, 0, 0, 2, 27960));
  team.run(1000);
  CHECK(team.server.connects == 1 && player.end.stage == g3::ClientStage::active);
}

// A single player client at a multiplayer server names protocol 49 where 60 is spoken: the
// server refuses it with words and gives it no seat.
TEST(a_client_of_the_other_release_is_refused) {
  Table<cn::RtcwMpEndGame> t(ge::classic::kRtcwGameObjective);
  std::vector<std::unique_ptr<Seat<cn::RtcwSpEndGame>>> others;
  auto& sp = t.sit_as<cn::RtcwSpEndGame>(others, gn::loopback_v4(27962));
  for (int i = 0; i < 100; i++) {
    t.now += 10;
    while (!t.to_server.empty()) {
      const Mail mail = std::move(t.to_server.front());
      t.to_server.pop_front();
      g3::server_receive(t.server, mail.from, mail.bytes, t.now);
    }
    t.hear();
    for (Mail& mail : t.strays)
      if (mail.from == sp.address) sp.inbox.push_back(Mail{t.server_address, mail.bytes});
    t.strays.clear();
    t.seats_step(others, false);
  }
  CHECK(t.server.connects == 0 && t.server.refused >= 1);
  CHECK(sp.end.stage < g3::ClientStage::primed);
  bool told = false;
  for (const g3::ClientEvent& e : sp.heard)
    told |= e.kind == g3::ClientEvent::Kind::refused && e.text.find("60") != std::string::npos;
  CHECK(told);
}

// The packs the game ships are never sent; anything else in its folder, and any other folder, is.
TEST(the_games_own_packs_are_known) {
  for (const char* name :
       {"main/pak0", "main/sp_pak1", "main/SP_PAK4", "main/mp_pak0", "main/mp_pak5", "Main/mp_bin"})
    CHECK_MSG(cn::rtcw_stock_pack(name), name);
  for (const char* name : {"main/pak1", "main/sp_pak0", "main/sp_pak5", "main/mp_pak6",
                           "main/mp_bin2", "mymod/pak0", "main/zz_custom", "pak0"})
    CHECK_MSG(!cn::rtcw_stock_pack(name), name);
}
