// engine/menupages/lobby_page: a session's seats as rows over the simulated network, READY and
// TEAM asked of the host and shown when its roster comes back, START the leader's alone.
//
// ge:summary Tests the lobby page: seats as rows, ready, team and start reaching the host
// ge:keywords test lobby-page session ready team start leader
// ge:skill ui net testing
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "menupages/lobby_page.hpp"

namespace mp = ge::menupages;
using namespace ge::net;
using namespace ge::ui;

namespace {

NodeConfig node_config(bool host, uint64_t seed) {
  NodeConfig c;
  c.protocol = protocol_id("lobby-page-test", 1);
  c.accept = host;
  c.max_peers = host ? 8 : 1;
  c.channels.count = 1;
  c.channels.delivery[0] = Delivery::reliable;
  c.timeout_us = 1000000;
  c.seed = seed;
  return c;
}

struct Client {
  Transport t;
  Node n;
  SessionClient s;
};

struct World {
  SimNetwork net = make_sim_network(1, {});
  Transport host_t;
  Node host_n;
  SessionHost host;
  std::vector<std::unique_ptr<Client>> clients;
  int64_t now = 0;

  explicit World(int n) {
    SessionConfig sc;
    sc.max_players = 4;
    sc.team_count = 2;
    sc.seed = 42;
    open_sim_transport(host_t, net, sim_address(0, 1));
    node_init(host_n, node_config(true, 7), host_t);
    session_host_init(host, sc, host_n, now);
    for (int i = 0; i < n; i++) {
      auto c = std::make_unique<Client>();
      open_sim_transport(c->t, net, sim_address(static_cast<uint32_t>(i + 1), 1));
      node_init(c->n, node_config(false, 100 + static_cast<uint64_t>(i)), c->t);
      session_client_init(c->s, c->n, 0);
      session_client_join(c->s, sim_address(0, 1), i == 0 ? "ana" : "ben", 0, now);
      clients.push_back(std::move(c));
    }
  }
  void run(int ms) {
    for (int t = 0; t < ms; t += 10) {
      now += 10000;
      sim_advance(net, now);
      node_update(host_n, now);
      session_host_update(host, now);
      for (auto& c : clients) node_update(c->n, now), session_client_update(c->s, now);
      node_flush(host_n, now);
      for (auto& c : clients) node_flush(c->n, now);
    }
  }
};

}  // namespace

TEST(the_lobby_shows_its_seats_and_asks_the_host) {
  World w(2);
  w.run(500);
  SessionClient& ana = w.clients[0]->s;
  SessionClient& ben = w.clients[1]->s;
  CHECK(ana.state == ClientState::seated && ben.state == ClientState::seated);
  Menu m;
  m.add_page("root");
  mp::LobbyPage page;
  page.fill(m, "lobby", "LOBBY", ana);
  const Page& p = *m.page("lobby");
  CHECK_MSG(
      p.items[0].text.starts_with("ana  TEAM ") && p.items[0].text.ends_with("(leader) (you)"),
      p.items[0].text);
  CHECK(p.items[1].text.starts_with("ben") && p.items[1].kind == ItemKind::label);
  CHECK(!p.find("start")->disabled);  // ana leads
  // READY and a team for ana: asked, then shown as the host decided.
  m.open("lobby");
  CHECK(m.focus("ready"));
  for (const MenuEvent& e : m.input(MenuInput{.accept = true})) CHECK(page.event(e, m, ana));
  CHECK(m.focus("team"));
  const int team_before = w.host.players[ana.me].team;
  for (const MenuEvent& e : m.input(MenuInput{.right = true})) CHECK(page.event(e, m, ana));
  w.run(200);
  CHECK(w.host.players[ana.me].ready);
  CHECK_MSG(w.host.players[ana.me].team != team_before,
            std::to_string(w.host.players[ana.me].team));
  page.fill(m, "lobby", "LOBBY", ana);
  CHECK(m.page("lobby")->find("ready")->on);
  CHECK(m.page("lobby")->items[0].text.find("READY") != std::string::npos);
  // Ben does not lead: START dimmed for him.
  Menu bm;
  bm.add_page("root");
  mp::LobbyPage ben_page;
  ben_page.fill(bm, "lobby", "LOBBY", ben);
  CHECK(bm.page("lobby")->find("start")->disabled);
  CHECK(bm.page("lobby")->items[1].text.ends_with("(you)"));
}
