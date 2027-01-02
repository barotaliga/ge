// server/scale_front.hpp and net/front_link.hpp over the simulated network: players reach the
// server through its public port with their own address, its unasked words are kept and leave only
// while the port is on show, a server of another port or key is not believed, and its TV comes by a
// door of its own.
//
// ge:summary Test: one public port and the server behind it, carried both ways, shown or not
// ge:keywords test server scaling front front-link port-range shown masters door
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
const gn::Address kPort = gn::sim_address(1, 27501);
const gn::Address kBack = gn::sim_address(1, 40000);
const std::string kAsk = "\xff\xff\xff\xffstatus", kPlay = "\x01\x02\x03\x04play";

struct World {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  std::unique_ptr<Front> front = std::make_unique<Front>();
  gn::FrontLink server;
  gn::Transport game;  // what the server's game sees as its socket
  int64_t now = 0;

  World() {
    gn::open_sim_transport(front->port, net, kPort);
    gn::open_sim_transport(front->back, net, kBack);
    front_begin(*front, 2, 77, 5);
    server.place = {kBack, 77, 2};
    gn::open_sim_transport(server.link, net, gn::sim_address(1, 41000));
    gn::open_pipe_transport(game, gn::front_link_pipe(server));
    step();
  }
  // A moment passes: everything on its way arrives and is carried on.
  void step(int64_t us = 10 * kMs) {
    now += us;
    for (int k = 0; k < 3; k++) {
      gn::sim_advance(net, now);
      front_step(*front, now);
      gn::front_link_update(server, {}, now);
    }
  }
  // Whether the server got `text` from `who`; its box is emptied.
  bool got(const std::string& text, const gn::Address& who) {
    bool have = false;
    uint8_t b[gn::kMaxDatagram];
    gn::Address from;
    for (int n; (n = gn::transport_receive(game, b, sizeof b, from, now)) >= 0;)
      have = have || (from == who &&
                      text == std::string(reinterpret_cast<char*>(b), static_cast<size_t>(n)));
    return have;
  }
  void say(const gn::Address& to, const std::string& text) {
    gn::transport_send(game, to, reinterpret_cast<const uint8_t*>(text.data()), text.size(), now);
    step();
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
  CHECK(front_up(*w.front));
  Player a(w, 10, 5000), b(w, 11, 5000);
  for (const std::string& text : {kAsk, kPlay}) {
    a.send(w, text);
    CHECK(w.got(text, a.at));
    b.send(w, text);
    CHECK(w.got(text, b.at));
    w.say(a.at, text + " answer");
    CHECK(a.heard(w) == text + " answer" && b.heard(w).empty());
  }
  front_drop(*w.front);
  a.send(w, kAsk);  // nobody: dropped, never a crash
  CHECK(!front_up(*w.front) || w.got(kAsk, a.at));
}

TEST(front_keeps_unasked_words_in_while_it_is_not_on_show) {
  World w;
  Player master(w, 20, 27000), asks(w, 21, 27000);
  w.say(master.at,
        "\xff\xff\xff\xff"
        "beat");
  CHECK(master.heard(w) ==
            "\xff\xff\xff\xff"
            "beat" &&
        w.front->listed);
  CHECK(w.front->sleep.beats.size() == 1);
  asks.send(w, kAsk);
  w.say(asks.at, kAsk);  // an answer is nothing unasked
  CHECK(w.front->sleep.beats.size() == 1);
  front_show(*w.front, false, w.now);
  w.say(master.at,
        "\xff\xff\xff\xff"
        "beat");
  CHECK(master.heard(w).empty());
  asks.heard(w);
  w.say(asks.at, kAsk);  // who asked a moment ago is still answered
  CHECK(asks.heard(w) == kAsk);
  // After a while he is a stranger again.
  w.step(kHeardUs + 1);
  w.step(kHeardUs + 1);
  w.say(asks.at, kAsk);
  CHECK(asks.heard(w).empty());
}

TEST(front_believes_only_the_server_with_its_key_and_number) {
  World w;
  for (const gn::FrontPlace& place : {gn::FrontPlace{kBack, 78, 2}, gn::FrontPlace{kBack, 77, 1}}) {
    gn::FrontLink liar;
    liar.place = place;
    gn::open_sim_transport(liar.link, w.net, gn::sim_address(1, 45000));
    gn::front_link_update(liar, {}, w.now);
    w.step();
    CHECK(w.front->at == gn::sim_address(1, 41000));
    gn::close_transport(liar.link);
  }
  // And a server takes frames from its front alone.
  Player a(w, 10, 5000);
  uint8_t frame[gn::kFrontFrame];
  const size_t n = gn::front_wrap(frame, a.at, reinterpret_cast<const uint8_t*>("x"), 1);
  gn::transport_send(a.t, gn::sim_address(1, 41000), frame, n, w.now);
  w.step();
  CHECK(!w.got("x", a.at));
}

TEST(front_link_says_when_the_front_is_gone_and_hands_on_its_lines) {
  World w;
  CHECK(front_line(*w.front, "say hello", w.now));
  w.step();
  w.got("", {});
  CHECK(w.server.lines.size() == 1 && w.server.lines[0] == "say hello");
  CHECK(gn::front_link_update(w.server, {}, w.now + gn::kFrontGoneUs - kMs * 100));
  CHECK(!gn::front_link_update(w.server, {}, w.now + gn::kFrontGoneUs + kMs));
  front_drop(*w.front);
  CHECK(!front_line(*w.front, "say hello", w.now));
}

// Its TV gets through the door, counts apart, and the door goes with the server.
TEST(front_a_door_leads_to_the_server_and_back_out) {
  World w;
  gn::Address near;
  gn::parse_address("127.0.0.1:0", near);
  const gn::Address door = front_door(*w.front, near);
  CHECK(door.family == gn::Family::ipv4 && door.port != 0);
  CHECK(front_door(*w.front, near) == door);  // the same one
  gn::Transport tv;
  CHECK(gn::open_udp_transport(tv, near, nullptr));
  const auto ask = [&](const std::string& text) {
    gn::transport_send(tv, door, reinterpret_cast<const uint8_t*>(text.data()), text.size(), w.now);
    for (int i = 0; i < 200 && !w.got(text, tv.local); i++) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      w.step();
    }
  };
  for (int i = 0; i < 2; i++) {
    CHECK(front_door_seated(*w.front, w.now) == 0);
    ask(kPlay);
    w.say(tv.local, kPlay);
  }
  uint8_t b[gn::kMaxDatagram];
  gn::Address from;
  int n = -1;
  for (int i = 0; i < 200 && n < 0; i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    n = gn::transport_receive(tv, b, sizeof b, from, w.now);
  }
  CHECK(n == static_cast<int>(kPlay.size()));
  CHECK(from == door);  // the answer leaves by the door, never by the public port
  CHECK(front_door_seated(*w.front, w.now) == 1);
  front_drop(*w.front);
  CHECK(front_door_seated(*w.front, w.now) == 0);
  gn::close_transport(tv);
}
