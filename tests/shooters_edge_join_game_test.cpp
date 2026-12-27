// Which game a server plays, asked beside a join (games/shooters_edge/net/join_game.hpp): every
// built game's status question over a simulated network, answered as each game's servers do. The
// loaded game's own server is joined without waiting; another game's is named once; a question two
// games share goes once; an answer in a shared form is told apart by its protocol and by our own
// servers' `*game` key; an address with no port is asked at each game's own; a port that says the
// game sends nothing; a silent server is given up.
//
// ge:summary Tests which game a server plays, asked of every built game beside a join
// ge:keywords test join-game game-switch status-query silent_port plays unnamed-port
// ge:skill net testing
#include "shooters_edge/net/join_game.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "net/server_list.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace {

namespace gn = ge::net;
namespace sn = shooters_edge::net;

constexpr char kOob[] = "\xff\xff\xff\xff";

struct Lan {
  gn::SimNetwork net;
  gn::Transport window;
  sn::JoinGame join;
  double now = 0;

  struct Server {
    gn::Transport at;
    std::string answer;
    int asked = 0;
  };
  std::vector<Server> servers;

  explicit Lan(size_t count) : servers(count) {
    gn::open_sim_transport(window, net, gn::sim_address(1, 5000));
    join.link = &window;
  }
  void serve(size_t i, uint16_t port, std::string answer) {
    gn::open_sim_transport(servers[i].at, net, gn::sim_address(2, port));
    servers[i].answer = std::move(answer);
  }
  void ask(uint16_t port, bool named) {
    sn::join_game_ask(join, sn::net_modules(), gn::sim_address(2, port), named, now);
  }
  // Frames until a game is named, or `s` seconds are over.
  const sn::NetModule* run(const char* loaded, double s) {
    uint8_t data[gn::kMaxDatagram];
    gn::Address from;
    for (const double end = now + s; now < end; now += 0.01) {
      const auto us = static_cast<int64_t>(now * 1e6);
      gn::sim_advance(net, us);
      for (Server& server : servers)
        while (gn::transport_receive(server.at, data, sizeof data, from, us) >= 0) {
          ++server.asked;
          gn::transport_send(server.at, from,
                             reinterpret_cast<const uint8_t*>(server.answer.data()),
                             server.answer.size(), us);
        }
      if (const sn::NetModule* m = sn::join_game_step(join, sn::net_module(loaded), now)) return m;
    }
    return nullptr;
  }
};

std::string qw_answer() { return std::string(kOob) + "n\\hostname\\a\\map\\dm2\\maxclients\\8\n"; }
std::string q2_answer() {
  return std::string(kOob) + "print\n\\hostname\\b\\mapname\\q2dm1\\maxclients\\8\n";
}
std::string gen3_answer(const std::string& pairs) {
  return std::string(kOob) + "statusResponse\n\\sv_hostname\\c\\mapname\\q3dm6" + pairs + "\n";
}

bool is(const sn::NetModule* m, const char* id) { return m != nullptr && std::string(m->id) == id; }

}  // namespace

TEST(another_game_s_server_is_named_and_the_loaded_game_s_own_ends_the_question) {
  struct Row {
    std::string answer;
    const char* id;
  };
  const std::vector<Row> rows = {
      {qw_answer(), "q1"}, {q2_answer(), "q2"}, {gen3_answer("\\protocol\\68"), "q3"}};
  for (const Row& row : rows)
    for (const char* loaded : {"q1", "q2", "q3"}) {
      Lan lan(1);
      lan.serve(0, 30000, row.answer);
      lan.ask(30000, true);
      const sn::NetModule* m = lan.run(loaded, 5);
      if (std::string(loaded) == row.id)
        CHECK(m == nullptr);
      else
        CHECK(is(m, row.id));
      CHECK(lan.join.asks.empty());
      CHECK(lan.now < 0.5 || m == nullptr);
      CHECK(lan.run(loaded, 5) == nullptr);  // said once
      // One packet a question, though two games may share it.
      std::vector<std::vector<uint8_t>> questions;
      for (const sn::NetModule* g : sn::net_modules()) {
        uint8_t q[256];
        const size_t n = g->asks.query().status(q, sizeof q);
        const std::vector<uint8_t> bytes(q, q + n);
        if (std::ranges::find(questions, bytes) == questions.end()) questions.push_back(bytes);
      }
      CHECK(lan.servers[0].asked == static_cast<int>(questions.size()));
    }
}

TEST(a_shared_form_is_told_apart_by_protocol_and_our_servers_by_game_key) {
  Lan other(1);
  other.serve(0, 30000, gen3_answer("\\protocol\\1"));  // no protocol of Quake III Arena's
  other.ask(30000, true);
  CHECK(!is(other.run("q2", 5), "q3"));

  Lan ours(1);
  ours.serve(0, 30000, gen3_answer("\\*game\\q2"));
  ours.ask(30000, true);
  CHECK(is(ours.run("q3", 5), "q2"));
}

TEST(an_unnamed_port_is_asked_at_each_game_s_own_the_loaded_game_first) {
  const uint16_t q1 = sn::net_module("q1")->port, q2 = sn::net_module("q2")->port;
  Lan alone(1);
  alone.serve(0, q2, q2_answer());
  alone.ask(q1, false);
  CHECK(is(alone.run("q1", 5), "q2"));

  Lan both(2);
  both.serve(0, q2, q2_answer());
  both.serve(1, q1, qw_answer());
  both.ask(q1, false);
  CHECK(both.run("q1", 5) == nullptr);
}

TEST(a_port_that_says_the_game_sends_nothing_and_a_silent_server_is_given_up) {
  Lan old(1);
  old.serve(0, 26000, qw_answer());
  old.ask(26000, true);
  CHECK(is(old.run("q2", 5), "q1"));
  CHECK(old.servers[0].asked == 0);
  old.ask(26000, true);
  CHECK(old.run("q1", 5) == nullptr);

  Lan silent(0);
  silent.ask(30000, true);
  CHECK(silent.run("q1", 10) == nullptr);
  CHECK(silent.join.asks.empty());
}
