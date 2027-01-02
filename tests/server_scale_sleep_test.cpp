// server/scale_sleep.hpp behind a front (server/scale_front.hpp), over the simulated network with a
// made-up game's words: what its port answers is learned from a server once and said again with
// none running, only the owner of an address can wake a server, the join reaches the new server
// with that server's own number, and a player is told when no server can start.
//
// ge:summary Test: a port with no server behind it answers, wakes one and hands the join over
// ge:keywords test server scaling sleep wake learned-answers challenge refusal heartbeat spoof
// ge:skill net testing
#include "server/scale_sleep.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/front_link.hpp"
#include "net/node.hpp"
#include "net/sim_network.hpp"
#include "server/scale_front.hpp"

using namespace ge::server;
namespace gn = ge::net;

namespace {

#define OOB "\xff\xff\xff\xff"
constexpr int64_t kMs = 1000, kS = 1'000'000;
const gn::Address kPort = gn::sim_address(1, 27500);
const gn::Address kBack = gn::sim_address(1, 40000);
const gn::Address kMaster = gn::sim_address(9, 27000);
const SleepAsk kAsks[] = {{OOB "status\n"}, {OOB "info ", true}};
const SleepAsk kNumbers[] = {{OOB "getnumber\n"}, {OOB "getnumber ", true}};
// The join goes over the wire backwards, as a packed one would.
bool recode(bool, const std::string& in, std::string& out) {
  out = in;
  if (out.size() > 12) std::reverse(out.begin() + 12, out.end());
  return true;
}
const SleepTalk kTalk{.asks = kAsks,
                      .challenges = kNumbers,
                      .join = OOB "connect ",
                      .refuse_head = OOB "print\n",
                      .refuse_tail = "\n",
                      .recode = recode};

using Mail = std::vector<std::pair<gn::Address, std::string>>;
Mail read(gn::Transport& t, int64_t now) {
  Mail out;
  uint8_t b[gn::kMaxDatagram];
  gn::Address from;
  for (int n; (n = gn::transport_receive(t, b, sizeof b, from, now)) >= 0;)
    out.push_back({from, std::string(reinterpret_cast<char*>(b), static_cast<size_t>(n))});
  return out;
}
void send(gn::Transport& t, const gn::Address& to, const std::string& s, int64_t now) {
  gn::transport_send(t, to, reinterpret_cast<const uint8_t*>(s.data()), s.size(), now);
}
std::string connect(int number) {
  std::string out;
  recode(true, std::string(OOB "connect ") + "name=ann number=" + std::to_string(number), out);
  return out;
}

// The made-up game's server: its own number for everybody is `number`.
struct Server {
  gn::FrontLink link;
  gn::Transport game;
  int number = 0;
  std::string map = "dm4";
  std::vector<std::string> joined;  // "<address> <join unpacked>"
  void step(int64_t now) {
    gn::front_link_update(link, {}, now);
    for (const auto& [from, v] : read(game, now)) {
      if (v == OOB "status\n") send(game, from, OOB "n\\map\\" + map, now);
      if (v.starts_with(OOB "info ")) send(game, from, OOB "told " + v.substr(9) + " dm4", now);
      if (v.starts_with(OOB "getnumber"))
        send(game, from,
             OOB "number " + std::to_string(number) + (v.size() > 14 ? v.substr(13) : ""), now);
      if (!v.starts_with(OOB "connect ")) continue;
      std::string plain;
      recode(false, v, plain);
      joined.push_back(gn::to_string(from) + " " + plain.substr(12));
    }
  }
};

struct World {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  std::unique_ptr<Front> front = std::make_unique<Front>();
  std::unique_ptr<Server> server;
  gn::Transport ann, master;
  gn::Address ann_at = gn::sim_address(5, 27001);
  int64_t now = kS;

  World() {
    gn::open_sim_transport(front->port, net, kPort);
    gn::open_sim_transport(front->back, net, kBack);
    gn::open_sim_transport(ann, net, ann_at);
    gn::open_sim_transport(master, net, kMaster);
    front_begin(*front, 1, 77, 5);
    front->sleep.talk = &kTalk;
  }
  void start(int number) {
    server = std::make_unique<Server>();
    server->number = number;
    server->link.place = {kBack, 77, 1};
    gn::open_sim_transport(server->link.link, net, gn::sim_address(1, 41000));
    gn::open_pipe_transport(server->game, gn::front_link_pipe(server->link));
  }
  void stop() {
    front_drop(*front);
    gn::close_transport(server->link.link);
    server.reset();
  }
  // A moment passes; `open`: the server that is up, if one is, was not asked to end.
  void step(bool open, int64_t us = 50 * kMs) {
    now += us;
    front->ending = !open && server != nullptr;
    for (int k = 0; k < 4; k++) {
      gn::sim_advance(net, now);
      if (server) server->step(now);
      front_step(*front, now);
      if (k == 0) front_sleep(*front, open, now);
    }
  }
  void learn() {
    start(111);
    step(false);
    for (int i = 0; i < 40 && !front->sleep.learned; i++) step(true);
    send(server->game, kMaster, OOB "alive", now);
    step(true);
    send(server->game, kMaster, OOB "gone", now);
    step(false);
    stop();
  }
  // What Ann is told when she says `s`.
  std::string told(const std::string& s, bool open = false) {
    send(ann, kPort, s, now);
    step(open);
    std::string all;
    for (const auto& [from, v] : read(ann, now)) all += v;
    return all;
  }
  int number() {
    const std::string v = told(OOB "getnumber\n");
    return v.starts_with(OOB "number ") ? std::stoi(v.substr(11)) : 0;
  }
};

}  // namespace

TEST(sleep_answers_are_learned_and_said_again) {
  World w;
  CHECK(w.told(OOB "status\n").empty());  // nothing known yet
  w.learn();
  CHECK(w.front->sleep.learned);
  CHECK(w.told(OOB "status\n") == OOB "n\\map\\dm4");
  CHECK(w.told(OOB "status") == OOB "n\\map\\dm4");
  const std::string info = w.told(OOB "info abc");
  CHECK_MSG(info == OOB "told abc dm4", info);
  CHECK(w.told(OOB "what\n").empty());
  CHECK(!sleep_wanted(w.front->sleep));
}

// A server that runs with nobody on it is asked again; one that no longer answers changes nothing.
TEST(sleep_answers_are_learned_again) {
  World w;
  w.start(1);
  w.server->map = "early";
  w.step(false);
  for (int i = 0; i < 40 && !w.front->sleep.learned; i++) w.step(true);
  w.server->map = "settled";
  for (int i = 0; i < 40 && w.front->sleep.rounds < 2; i++) w.step(true);
  CHECK(w.front->sleep.rounds == 2);
  w.server->map = "";
  w.step(false);
  w.stop();
  CHECK(w.told(OOB "status\n") == OOB "n\\map\\settled");
}

TEST(sleep_masters_hear_of_the_port_and_its_goodbye_waits) {
  World w;
  w.learn();
  const auto heard = [&] {
    std::string all;
    for (const auto& [from, v] : read(w.master, w.now)) all += v;
    return all;
  };
  CHECK(heard() == OOB "alive");
  w.step(false, kBeatUs + kS);
  w.step(false);
  CHECK(heard() == OOB "alive");
  front_farewell(*w.front, w.now);
  w.step(false);
  CHECK(heard() == OOB "gone");
}

// A port that is not on show says nothing to browsers and tells the masters goodbye, but whoever
// was given its address gets in; on show again, it is as before.
TEST(sleep_a_port_not_on_show_takes_a_join_and_nothing_else) {
  World w;
  w.learn();
  read(w.master, w.now);
  front_show(*w.front, false, w.now);
  w.step(false);
  const auto heard = [&] {
    std::string all;
    for (const auto& [from, v] : read(w.master, w.now)) all += v;
    return all;
  };
  CHECK(heard() == OOB "gone");
  w.step(false, kBeatUs + kS);
  CHECK(heard().empty());
  CHECK(w.told(OOB "status\n").empty());
  w.told(connect(w.number()));
  CHECK(sleep_wanted(w.front->sleep));
  front_show(*w.front, true, w.now);
  CHECK(w.told(OOB "status\n") == OOB "n\\map\\dm4");
  w.step(false);
  CHECK(heard() == OOB "alive");
  // The same with a server up that nobody is on.
  w.start(5);
  front_show(*w.front, false, w.now);
  for (int i = 0; i < 3; i++) w.step(true);
  read(w.ann, w.now);
  CHECK(w.told(OOB "status\n", true).empty());
  CHECK(w.told(OOB "getnumber\n", true) == OOB "number 5");
  send(w.server->game, gn::sim_address(8, 27000), OOB "alive", w.now);
  w.step(true);
  CHECK(!w.front->listed);
}

// Two servers of one game answer alike but for the number that ends their name.
TEST(sleep_a_port_borrows_the_answers_of_another) {
  Sleeper one, three, back;
  one.talk = &kTalk;
  one.known.has_status = true;
  one.known.status.name = "Home";
  const std::string control("\x80\x00\x00\x0b\x83Home\x00\x08", 11);
  one.known.said = {{OOB "host\\Homer\\name\\Home\\map\\Home"}, {control}};
  one.beats = {{kMaster, OOB "alive\nHome", kS}};
  one.farewell = {{kMaster, OOB "gone", kS}};
  one.learned = true;
  sleep_borrow(three, 3, one, 1);
  CHECK(three.learned && three.rounds == 0 && three.known.status.name == "Home #3");
  CHECK(three.known.said[0][0] == OOB "host\\Homer\\name\\Home #3\\map\\Home");
  CHECK(three.known.said[1][0] == std::string("\x80\x00\x00\x0e\x83Home #3\x00\x08", 14));
  CHECK(three.beats[0].bytes == OOB "alive\nHome #3" && three.farewell[0].bytes == OOB "gone");
  sleep_borrow(back, 1, three, 3);
  CHECK(back.known.said == one.known.said && back.known.status.name == "Home");
}

TEST(sleep_only_the_owner_of_an_address_wakes_a_server) {
  World w;
  w.learn();
  w.told(connect(111));  // a number of a server that has ended
  w.told(connect(4));
  CHECK(!sleep_wanted(w.front->sleep));
  const int number = w.number();
  CHECK(number > 0 && number != 111 && number == w.number());
  w.told(connect(number));
  CHECK(sleep_wanted(w.front->sleep) && w.front->news);
  w.told(connect(number));  // said again: one wait
  CHECK(w.front->sleep.waiting.size() == 1);
  // Nobody repeats it: let go.
  w.step(false, kJoinHeldUs + kS);
  CHECK(!sleep_wanted(w.front->sleep));
}

TEST(sleep_the_join_reaches_the_new_server_with_its_number) {
  World w;
  w.learn();
  const int number = w.number();
  CHECK(w.told(OOB "getnumber xyz") == OOB "number " + std::to_string(number) + " xyz");
  w.told(connect(number));
  w.start(222);
  w.step(false);
  w.step(true);
  w.step(true);
  const std::string want = gn::to_string(w.ann_at) + " name=ann number=222";
  CHECK_MSG(w.server->joined == std::vector<std::string>{want},
            w.server->joined.empty() ? "none" : w.server->joined[0]);
  CHECK(!sleep_wanted(w.front->sleep));
  CHECK(read(w.ann, w.now).empty());  // the number between the two of them is not hers to see
  // Her game says it again with the number it knows: the server is given its own.
  w.told(connect(number), true);
  CHECK(w.server->joined.size() == 2 && w.server->joined.back() == want);
  // A server that is up answers for itself.
  CHECK(w.told(OOB "getnumber\n", true) == OOB "number 222");
}

// One whose game does not pack its join is read as it comes, and handed over the same way.
TEST(sleep_a_join_that_came_plain_goes_plain) {
  World w;
  w.learn();
  w.told(OOB "connect number=" + std::to_string(w.number()));
  w.start(5);
  for (int i = 0; i < 3; i++) w.step(i > 0);
  std::string plain;
  recode(false, OOB "connect number=5", plain);  // the made-up server unpacks whatever it gets
  CHECK(w.server->joined ==
        std::vector<std::string>{gn::to_string(w.ann_at) + " " + plain.substr(12)});
}

// A server that must know the number his game was given finds it in a join that came plain too.
bool recode_noting(bool pack, const std::string& in, std::string& out) {
  out = pack ? in + " noted" : in;
  return true;
}

TEST(sleep_a_plain_join_goes_through_the_games_own_way_with_it) {
  World w;
  w.learn();
  SleepTalk talk = kTalk;
  talk.recode = recode_noting;
  w.front->sleep.talk = &talk;
  w.told(OOB "connect number=" + std::to_string(w.number()));
  w.start(5);
  for (int i = 0; i < 3; i++) w.step(i > 0);
  std::string read;
  recode(false, OOB "connect number=5 noted", read);
  CHECK(w.server->joined ==
        std::vector<std::string>{gn::to_string(w.ann_at) + " " + read.substr(12)});
  w.front->sleep.talk = &kTalk;
}

TEST(sleep_a_player_is_told_when_no_server_can_start) {
  World w;
  w.learn();
  const int number = w.number();
  w.front->sleep.refusal = "No room.";
  CHECK(w.told(connect(number)) == OOB "print\nNo room.\n");
  CHECK(!sleep_wanted(w.front->sleep));
}

TEST(sleep_a_flood_is_answered_a_few_times_a_second) {
  World w;
  w.learn();
  w.step(false, 2 * kS);
  for (int i = 0; i < 50; i++) send(w.ann, kPort, OOB "status\n", w.now);
  w.step(false);
  CHECK(read(w.ann, w.now).size() == 8);
  CHECK(w.front->sleep.throttled == 42);
}

// A hub asks by the game's own number, which is not the one its players join with: a sleeping
// server is learned by that one and answers to it, and to no other.
TEST(sleep_a_hub_asks_by_the_games_own_number) {
  Sleeper s;
  static const SleepTalk native{.protocol = 0x1234};
  s.talk = &native;
  s.status_protocol = 0x77;
  s.secret = 5;
  const gn::Address hub = gn::loopback_v4(4000);
  gn::Status real;
  real.name = "Home";
  uint8_t b[gn::kMaxPacket];
  std::vector<SleepOut> out;
  // The server's side: it answers its own number alone.
  int64_t now = kS;
  for (int i = 0; i < 100 && !sleep_probe(s, now, out); i++, now += kS / 10) {
    for (const SleepOut& o : out) {
      const auto* q = reinterpret_cast<const uint8_t*>(o.bytes.data());
      const size_t n = gn::status_answer(q, o.bytes.size(), o.to, 0x77, 9, now, real, b, sizeof b);
      if (n > 0) sleep_learn(s, b, n);
    }
    out.clear();
  }
  CHECK(s.learned && s.known.has_status);
  const auto asked = [&](uint32_t number) {
    uint64_t cookie = 0;
    gn::Status read;
    for (int i = 0; i < 2; i++) {
      out.clear();
      const size_t n = gn::status_ask(number, 3, cookie, b);
      sleep_hear(s, SleepTakes::all, b, n, hub, now, out);
      if (out.empty()) return false;
      const auto* a = reinterpret_cast<const uint8_t*>(out[0].bytes.data());
      if (gn::status_read_reply(a, out[0].bytes.size(), 3, cookie, read) == gn::StatusReply::status)
        return read.name == "Home";
    }
    return false;
  };
  CHECK(asked(0x77));
  CHECK(!asked(0x1234));
}

// The engine's own protocol needs no words: a node connects as to a server, and is held or told.
TEST(sleep_the_engines_own_protocol_wakes_a_server_too) {
  World w;
  static const SleepTalk own{.protocol = 0x1234};
  w.front->sleep.talk = &own;
  gn::Node node;
  gn::NodeConfig c;
  c.protocol = own.protocol;
  c.seed = 3;
  gn::node_init(node, c, w.ann);
  const auto join = [&] {
    gn::Reason why = gn::Reason::none;
    gn::node_connect(node, kPort, w.now);
    for (int i = 0; i < 20 && why == gn::Reason::none; i++) {
      gn::node_flush(node, w.now);
      w.step(false);
      gn::node_update(node, w.now);
      for (const gn::Event& e : node.events)
        if (e.type == gn::EventType::connect_failed) why = e.reason;
    }
    return why;
  };
  w.front->sleep.refusal = "No room.";
  CHECK(join() == gn::Reason::denied_no_room);
  w.front->sleep.refusal.clear();
  CHECK(join() == gn::Reason::none);
  CHECK(sleep_wanted(w.front->sleep));
}
