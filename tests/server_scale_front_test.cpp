// server/scale_front.hpp and net/front_link.hpp over the simulated network: players reach a
// server through the game's one port with their own address, strangers go to the open server, a
// seated player is never moved, one who was turned away is, a new port behind the same router finds
// its server, and only the open server's unasked words leave by the port.
//
// ge:summary Test: one public port in front of several servers, who gets each datagram
// ge:keywords test server scaling front front-link flow seated open-server nat-rebinding masters
// ge:skill net testing
#include "server/scale_front.hpp"

#include <chrono>
#include <cstring>
#include <memory>
#include <string>
#include <thread>

#include "check.hpp"
#include "net/front_link.hpp"
#include "net/sim_network.hpp"

using namespace ge::server;
namespace gn = ge::net;

namespace {

constexpr int64_t kMs = 1000;
const gn::Address kPort = gn::sim_address(1, 27500);
const gn::Address kBack = gn::sim_address(1, 40000);
const std::string kAsk = "\xff\xff\xff\xffstatus", kPlay = "\x01\x02\x03\x04play";

struct World {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  std::unique_ptr<Front> front = std::make_unique<Front>();
  std::unique_ptr<gn::FrontLink> servers[3];
  gn::Transport game[3];  // what each server's game sees as its socket
  int64_t now = 0;

  World() {
    gn::open_sim_transport(front->port, net, kPort);
    gn::open_sim_transport(front->back, net, kBack);
    front_begin(*front, 77, 5);
    front->servers.resize(8);
    for (int i = 0; i < 3; i++) {
      servers[i] = std::make_unique<gn::FrontLink>();
      servers[i]->place = {kBack, 77, static_cast<uint16_t>(i + 1)};
      gn::open_sim_transport(servers[i]->link, net,
                             gn::sim_address(1, static_cast<uint16_t>(41000 + i)));
      gn::open_pipe_transport(game[i], gn::front_link_pipe(*servers[i]));
    }
    step();
    front_open(*front, 1);
  }
  // A moment passes: everything on its way arrives and is carried on.
  void step(int64_t us = 10 * kMs) {
    now += us;
    for (int k = 0; k < 3; k++) {
      gn::sim_advance(net, now);
      front_step(*front, now);
      for (auto& s : servers) gn::front_link_update(*s, {}, now);
    }
  }
  // The server that got `text` from `who` (1 to 3; 0: none did), every server's box emptied.
  int got(const std::string& text, const gn::Address& who) {
    int at = 0;
    for (int i = 0; i < 3; i++) {
      uint8_t b[gn::kMaxDatagram];
      gn::Address from;
      for (int n; (n = gn::transport_receive(game[i], b, sizeof b, from, now)) >= 0;)
        if (from == who && text == std::string(reinterpret_cast<char*>(b), static_cast<size_t>(n)))
          at = i + 1;
    }
    return at;
  }
  void say(int server, const gn::Address& to, const std::string& text) {
    gn::transport_send(game[server - 1], to, reinterpret_cast<const uint8_t*>(text.data()),
                       text.size(), now);
  }
};

struct Player {
  gn::Transport t;
  gn::Address at;
  Player(World& w, uint32_t node, uint16_t port) : at(gn::sim_address(node, port)) {
    gn::open_sim_transport(t, w.net, at);
  }
  void send(World& w, const std::string& text) {
    gn::transport_send(t, kPort, reinterpret_cast<const uint8_t*>(text.data()), text.size(), w.now);
    w.step();
  }
  // The last datagram that came from the public port ("" none).
  std::string heard(World& w) {
    uint8_t b[gn::kMaxDatagram];
    gn::Address from;
    std::string last;
    for (int n; (n = gn::transport_receive(t, b, sizeof b, from, w.now)) >= 0;)
      if (from == kPort) last.assign(reinterpret_cast<char*>(b), static_cast<size_t>(n));
    return last;
  }
  // Seated on `server`: two of a game's own packets answered.
  void sit(World& w, int server) {
    for (int i = 0; i < 2; i++) {
      send(w, kPlay);
      w.say(server, at, kPlay);
      w.step();
    }
    w.got(kPlay, at);
    heard(w);
  }
};

}  // namespace

TEST(front_link_frames_read_back_and_refuse_what_is_cut_short) {
  gn::FrontReport r, back;
  r.slot = 3;
  r.people = 5;
  r.seats = 16;
  r.seated = 7;
  r.watchers = 2;
  r.bots = 4;
  r.match = true;
  r.map = "dm6";
  uint8_t b[128];
  uint64_t key = 0;
  const size_t n = gn::front_write_report(b, sizeof b, 0x123456789abcdefull, r);
  CHECK(gn::front_read_report(b, n, key, back) && key == 0x123456789abcdefull);
  CHECK(back.slot == 3 && back.people == 5 && back.seats == 16 && back.seated == 7 &&
        back.watchers == 2 && back.bots == 4 && back.match && !back.recording && back.map == "dm6");
  for (size_t cut = 0; cut < n - 3; cut++) CHECK(!gn::front_read_report(b, cut, key, back));
  gn::FrontPlace p{gn::loopback_v4(4000), 0xfedcba9876543210ull, 12}, q;
  CHECK(gn::front_place_read(gn::front_place_text(p), q));
  CHECK(q.front == p.front && q.key == p.key && q.slot == 12);
  for (const char* bad : {"", "127.0.0.1:4000", "127.0.0.1:4000 12", "nowhere 12 1",
                          "127.0.0.1:4000 zz 1", "127.0.0.1:4000 12 0"})
    CHECK_MSG(!gn::front_place_read(bad, q), bad);
}

TEST(front_carries_both_ways_with_the_players_own_address) {
  World w;
  Player a(w, 10, 5000);
  a.send(w, kAsk);
  CHECK(w.got(kAsk, a.at) == 1);
  w.say(1, a.at, "answer");
  w.step();
  CHECK(a.heard(w) == "answer");
}

TEST(front_a_seated_player_stays_and_one_turned_away_moves) {
  World w;
  Player a(w, 10, 5000), b(w, 11, 5000);
  a.sit(w, 1);
  b.send(w, kAsk);
  CHECK(w.got(kAsk, b.at) == 1);
  front_open(*w.front, 2);
  b.send(w, kAsk);  // at once: still in the middle of asking, so the same server
  CHECK(w.got(kAsk, b.at) == 1);
  w.step(kFlowMoveUs);
  a.send(w, kPlay);
  CHECK(w.got(kPlay, a.at) == 1);
  a.send(w, kAsk);  // a query of a player's own stays with his server too
  CHECK(w.got(kAsk, a.at) == 1);
  b.send(w, kAsk);
  CHECK(w.got(kAsk, b.at) == 2);
  // Quiet for long: no longer anybody's.
  w.step(kFlowQuietUs + 1);
  a.send(w, kAsk);
  CHECK(w.got(kAsk, a.at) == 2);
}

TEST(front_a_challenge_is_answered_to_the_server_that_made_it) {
  World w;
  Player a(w, 10, 5000);
  const std::string ask = "\xff\xff\xff\xffgetchallenge", answer =
                                                              "\xff\xff\xff\xff"
                                                              "connect 7";
  a.send(w, ask);
  CHECK(w.got(ask, a.at) == 1);
  front_open(*w.front, 2);
  w.step(kFlowMoveUs);
  a.send(w, answer);
  CHECK(w.got(answer, a.at) == 1);
  a.send(w, ask);  // starting over is what moves him
  CHECK(w.got(ask, a.at) == 2);
  // The oldest games' control packets, refused again and again, seat nobody.
  Player b(w, 11, 5000);
  const std::string control("\x80\x00\x00\x0c\x01QUAKE\x00\x03", 12);
  for (int i = 0; i < 4; i++) {
    b.send(w, control);
    CHECK(w.got(control, b.at) == 2);
    w.say(2, b.at, control);
    w.step();
  }
  front_open(*w.front, 3);
  w.step(kFlowMoveUs);
  b.send(w, control);
  CHECK(w.got(control, b.at) == 3);
}

TEST(front_a_player_whose_router_moved_his_port_finds_his_server) {
  World w;
  Player a(w, 10, 5000);
  a.sit(w, 1);
  front_open(*w.front, 2);
  Player moved(w, 10, 6000), stranger(w, 12, 6000);
  moved.send(w, kPlay);
  CHECK(w.got(kPlay, moved.at) == 1);
  w.step(10 * kMs);
  stranger.send(w, kPlay);
  CHECK(w.got(kPlay, stranger.at) == 2);
}

TEST(front_only_the_open_server_speaks_unasked) {
  World w;
  Player master(w, 20, 27000);
  w.say(2, master.at, "beat two");
  w.step();
  CHECK(master.heard(w).empty());
  w.say(1, master.at, "beat one");
  w.step();
  CHECK(master.heard(w) == "beat one");
  master.send(w, kAsk);
  CHECK(w.got(kAsk, master.at) == 1);
  // The open server changes: its own beats go, the first one's no longer do once the master has
  // not asked it for a while.
  front_open(*w.front, 2);
  w.step(kFlowQuietUs + 1);
  w.say(1, master.at, "beat one");
  w.step();
  CHECK(master.heard(w).empty());
  w.say(2, master.at, "beat two");
  w.step();
  CHECK(master.heard(w) == "beat two");
  master.send(w, kAsk);
  CHECK(w.got(kAsk, master.at) == 2);
}

TEST(front_a_server_that_ends_leaves_its_players_to_the_open_one) {
  World w;
  Player a(w, 10, 5000);
  a.sit(w, 1);
  front_drop(*w.front, 1);
  front_open(*w.front, 2);
  a.send(w, kAsk);
  CHECK(w.got(kAsk, a.at) == 2);
  front_drop(*w.front, 2);
  a.send(w, kAsk);  // nobody: dropped, never a crash
  CHECK(w.got(kAsk, a.at) == 0);
}

TEST(front_believes_only_a_server_with_its_key) {
  World w;
  gn::FrontLink liar;
  liar.place = {kBack, 78, 1};
  gn::open_sim_transport(liar.link, w.net, gn::sim_address(1, 45000));
  gn::front_link_update(liar, {}, w.now);
  w.step();
  CHECK(w.front->servers[0].at == gn::sim_address(1, 41000));
  // And a server takes frames from its front alone.
  Player a(w, 10, 5000);
  uint8_t frame[gn::kFrontFrame];
  const size_t n = gn::front_wrap(frame, a.at, reinterpret_cast<const uint8_t*>("x"), 1);
  gn::transport_send(a.t, gn::sim_address(1, 41000), frame, n, w.now);
  w.step();
  CHECK(w.got("x", a.at) == 0);
}

TEST(front_a_flood_of_forged_addresses_never_unseats_a_player) {
  World w;
  Player a(w, 10, 5000);
  a.sit(w, 1);
  front_open(*w.front, 2);
  for (uint32_t i = 0; i < 20000; i++) {
    const gn::Address forged = gn::sim_address(1000 + i, 1);
    gn::sim_send(w.net, forged, kPort, reinterpret_cast<const uint8_t*>(kAsk.data()), kAsk.size());
    if (i % 500 == 0) {
      w.step(kMs);
      w.got("", a.at);
    }
  }
  w.step();
  w.got("", a.at);
  a.send(w, kPlay);
  CHECK(w.got(kPlay, a.at) == 1);
}

TEST(front_link_says_when_the_front_is_gone_and_hands_on_its_lines) {
  World w;
  CHECK(front_line(*w.front, 1, "say hello", w.now));
  CHECK(!front_line(*w.front, 7, "say hello", w.now));
  w.step();
  w.got("", {});
  CHECK(w.servers[0]->lines.size() == 1 && w.servers[0]->lines[0] == "say hello");
  CHECK(gn::front_link_update(*w.servers[0], {}, w.now + gn::kFrontGoneUs - kMs * 100));
  CHECK(!gn::front_link_update(*w.servers[0], {}, w.now + gn::kFrontGoneUs + kMs));
}

// A door is one server's whoever is open: its TV gets through it, counts apart, and goes with it.
TEST(front_a_servers_own_door_leads_to_it_alone) {
  World w;
  gn::Address near;
  gn::parse_address("127.0.0.1:0", near);
  const gn::Address door = front_door(*w.front, 2, near);
  CHECK(door.family == gn::Family::ipv4 && door.port != 0);
  CHECK(front_door(*w.front, 2, near) == door);  // the same one
  CHECK(w.front->open == 1);
  gn::Transport tv;
  CHECK(gn::open_udp_transport(tv, near, nullptr));
  const auto ask = [&](const std::string& text) {
    gn::transport_send(tv, door, reinterpret_cast<const uint8_t*>(text.data()), text.size(), w.now);
    for (int i = 0; i < 200 && w.got(text, tv.local) == 0; i++) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      w.step();
    }
  };
  for (int i = 0; i < 2; i++) {
    ask(kPlay);
    w.say(2, tv.local, kPlay);
    w.step();
  }
  uint8_t b[gn::kMaxDatagram];
  gn::Address from;
  int n = -1;
  for (int i = 0; i < 200 && n < 0; i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    n = gn::transport_receive(tv, b, sizeof b, from, w.now);
  }
  CHECK(n == static_cast<int>(std::string(kPlay).size()));
  CHECK(from == door);  // the answer leaves by the door, never by the public port
  CHECK(front_door_seated(*w.front, 2, w.now) == 1);
  CHECK(front_door_seated(*w.front, 1, w.now) == 0);
  front_drop(*w.front, 2);
  CHECK(front_door_seated(*w.front, 2, w.now) == 0);
  gn::close_transport(tv);
}
