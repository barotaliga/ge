// engine/hub/poller.hpp: the hub reads the master's list and every listed node's status through
// its cookie round, sees a record change, polls a node with humans on it more often, and drops a
// node the master no longer lists once it has been silent long enough.
//
// ge:summary Test: the hub's poller: list, statuses, changes, busy nodes, drops
// ge:keywords test hub poller master list status cookie change busy drop
// ge:skill net testing
#include "hub/poller.hpp"

#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "hops/forward/forward.hpp"
#include "net/packet.hpp"

using namespace ge::net;
using namespace ge::hub;

namespace {

const uint32_t kGame = protocol_id("hub_test", 1);
const Address kMasterAt = sim_address(1, 27900);

struct Node {
  Transport port;
  MasterBeat beat;
  Status status;
  bool answering = true;
};

struct World {
  SimNetwork net = make_sim_network(5, LinkConditions{});
  Transport master_port, hub_port;
  Master master;
  Poller poller;
  std::vector<std::unique_ptr<Node>> nodes;
  int64_t now = 0;

  explicit World(const PollerConfig& extra = {}) {
    open_sim_transport(master_port, net, kMasterAt);
    master_init(master, MasterConfig{}, master_port);
    open_sim_transport(hub_port, net, sim_address(2, 40000));
    PollerConfig c = extra;
    c.masters = {kMasterAt};
    c.protocol = kGame;
    poller_init(poller, c, now);
  }

  Node& add(uint32_t at, NodeKind kind, int humans_on, int bots_on) {
    nodes.push_back(std::make_unique<Node>());
    Node& n = *nodes.back();
    open_sim_transport(n.port, net, sim_address(at, 27500));
    MasterBeatConfig c;
    c.masters = {kMasterAt};
    c.protocol = kGame;
    c.kind = kind;
    c.seed = at;
    master_beat_init(n.beat, c);
    n.status.kind = kind;
    n.status.protocol = kGame;
    n.status.name = "node " + std::to_string(at);
    n.status.map = "start";
    n.status.max_players = 8;
    for (int i = 0; i < humans_on + bots_on; i++) {
      StatusPlayer p;
      p.name = "p" + std::to_string(i);
      p.flags = i < humans_on ? 0 : kPlayerBot;
      n.status.players.push_back(p);
    }
    return n;
  }

  void tick(int64_t dt = 50000) {
    for (auto& n : nodes) {
      master_beat_update(n->beat, n->port, now);
      uint8_t buf[kMaxDatagram], out[kMaxDatagram];
      Address from;
      int k = 0;
      while ((k = transport_receive(n->port, buf, sizeof buf, from, now)) >= 0) {
        if (master_beat_read(n->beat, buf, static_cast<size_t>(k), from, now)) continue;
        if (!n->answering) continue;
        const uint32_t asked =
            n->status.kind == NodeKind::forward ? ge::forward::forward_protocol() : kGame;
        const size_t a = status_answer(buf, static_cast<size_t>(k), from, asked, 77, now, n->status,
                                       out, sizeof out);
        if (a) transport_send(n->port, from, out, a, now);
      }
    }
    master_update(master, now);
    poller_pump(poller, hub_port, now);
    now += dt;
    sim_advance(net, now);
  }

  void run_s(double s) {
    const int64_t until = now + static_cast<int64_t>(s * 1e6);
    while (now < until) tick();
  }
};

PollerConfig quick() {
  PollerConfig c;
  c.list_us = 1000000;
  c.status_us = 5000000;
  c.busy_us = 1000000;
  c.drop_us = 10000000;
  return c;
}

}  // namespace

TEST(poller_reads_the_list_and_every_status) {
  World w(quick());
  for (uint32_t i = 0; i < 3; i++) w.add(10 + i, NodeKind::game, 0, 2);
  w.add(20, NodeKind::tv, 0, 0);
  w.run_s(4);
  CHECK(w.poller.nodes.size() == 4);
  CHECK(poller_count(w.poller, kind_bit(NodeKind::game)) == 3);
  CHECK(poller_count(w.poller, kind_bit(NodeKind::tv)) == 1);
  CHECK(w.poller.stats.cookies >= 4 && w.poller.stats.records >= 4);
  const HubNode* n = poller_find(w.poller, sim_address(11, 27500));
  CHECK(n && n->have && n->status.name == "node 11" && n->listed);
  CHECK(n && n->status.players.size() == 2);
}

TEST(a_hub_just_started_looks_for_forwarders_through_its_second_list) {
  // One started a little after the hub misses the first list; the second finds it.
  World w(quick());
  CHECK(poller_looking(w.poller, w.now));
  w.run_s(0.9);
  CHECK(w.poller.stats.lists == 1 && poller_looking(w.poller, w.now));
  w.add(20, NodeKind::forward, 0, 0);
  bool looked = true;
  while (poller_count(w.poller, kind_bit(NodeKind::forward)) == 0 && w.now < 10000000) {
    looked = looked && poller_looking(w.poller, w.now);
    w.tick();
  }
  CHECK(looked && poller_count(w.poller, kind_bit(NodeKind::forward)) == 1);
  w.run_s(1);
  CHECK(!poller_looking(w.poller, w.now));
}

TEST(a_hub_of_some_games_keeps_its_forwards) {
  PollerConfig c = quick();
  c.shown = [](const Status& s) { return s.map == "start"; };
  World w(c);
  w.add(10, NodeKind::game, 0, 2);
  w.add(11, NodeKind::game, 0, 2).status.map = "elsewhere";
  w.add(20, NodeKind::tv, 0, 0).status.map = "elsewhere";
  w.add(21, NodeKind::forward, 0, 0).status.map.clear();
  // One the hub started itself is shown whatever its record says.
  w.add(22, NodeKind::tv, 0, 0).status.map = "elsewhere";
  CHECK(poller_pin(w.poller, sim_address(22, 27500), 0));
  w.run_s(4);
  CHECK(poller_count(w.poller, kind_bit(NodeKind::game)) == 1);
  CHECK(poller_count(w.poller, kind_bit(NodeKind::tv)) == 1);
  const HubNode* own = poller_find(w.poller, sim_address(22, 27500));
  CHECK(own && own->started && own->have && !own->hidden);
  CHECK(poller_count(w.poller, kind_bit(NodeKind::forward)) == 1);
  const HubNode* n = poller_find(w.poller, sim_address(21, 27500));
  CHECK(n && n->have && !n->hidden);
}

TEST(poller_sees_a_record_change) {
  World w(quick());
  Node& a = w.add(10, NodeKind::game, 0, 1);
  w.run_s(3);
  const uint64_t serial = w.poller.serial;
  const HubNode* n = poller_find(w.poller, sim_address(10, 27500));
  CHECK(n && n->changes == 1);
  a.status.map = "tower";
  w.run_s(6);
  n = poller_find(w.poller, sim_address(10, 27500));
  CHECK(n && n->status.map == "tower" && n->changes == 2);
  CHECK(w.poller.serial > serial);
}

TEST(poller_gives_a_team_without_a_colour_one) {
  World w(quick());
  w.add(10, NodeKind::game, 0, 1).status.teams = {
      {"red", 1, 0}, {"clan", 2, 0}, {"blue", 3, 0x123456}};
  w.run_s(3);
  const HubNode* n = poller_find(w.poller, sim_address(10, 27500));
  CHECK(n && n->status.teams.size() == 3);
  if (!n || n->status.teams.size() != 3) return;
  CHECK(n->status.teams[0].colour == 0xd8402fu && n->status.teams[1].colour != 0);
  CHECK(n->status.teams[2].colour == 0x123456u);  // a told one is kept
}

TEST(poller_asks_a_busy_node_more_often) {
  World w(quick());
  w.add(10, NodeKind::game, 2, 0);
  w.add(11, NodeKind::game, 0, 2);
  w.run_s(20);
  // A record per busy_us (1 s) on the first, per status_us (5 s) on the second; one ask each
  // after the first goes with the cookie it already holds.
  const HubNode* busy = poller_find(w.poller, sim_address(10, 27500));
  const HubNode* idle = poller_find(w.poller, sim_address(11, 27500));
  CHECK(busy && idle && busy->heard_us > 0 && idle->heard_us > 0);
  CHECK(humans(busy->status) == 2 && humans(idle->status) == 0);
  CHECK(w.poller.stats.records >= 18 + 4);
}

TEST(a_carried_match_is_asked_as_often_as_a_busy_one) {
  World w(quick());
  Node& bots = w.add(10, NodeKind::game, 0, 3);
  w.add(11, NodeKind::game, 0, 3);
  Node& tv = w.add(20, NodeKind::tv, 0, 0);
  tv.status.keys = {{std::string(kSourceKey), to_string(sim_address(10, 27500))}};
  w.run_s(6);
  const HubNode* n = poller_find(w.poller, sim_address(10, 27500));
  const HubNode* quiet = poller_find(w.poller, sim_address(11, 27500));
  const HubNode* node = poller_find(w.poller, sim_address(20, 27500));
  CHECK(n && node_carried(*n) && node && node_carried(*node));
  CHECK(quiet && !node_carried(*quiet));
  bots.status.players[0].score = 17;
  tv.status.keys.push_back({"viewers", "2"});
  w.run_s(1.5);
  n = poller_find(w.poller, sim_address(10, 27500));
  CHECK(n && n->status.players[0].score == 17);
  CHECK(n && n->status.streams.size() == 1 && n->status.streams[0].viewers == 2);
}

TEST(poller_drops_a_node_gone_from_the_list) {
  World w(quick());
  w.add(10, NodeKind::game, 0, 1);
  Node& b = w.add(11, NodeKind::game, 0, 1);
  w.run_s(3);
  CHECK(w.poller.nodes.size() == 2);
  master_beat_stop(b.beat, b.port, w.now);
  b.answering = false;
  w.run_s(3);
  const HubNode* n = poller_find(w.poller, sim_address(11, 27500));
  CHECK(n && !n->listed);  // off the list at once, kept while its record is fresh
  w.run_s(12);
  CHECK(poller_find(w.poller, sim_address(11, 27500)) == nullptr);
  CHECK(w.poller.stats.dropped == 1 && w.poller.nodes.size() == 1);
}

TEST(the_engine_master_takes_a_browsed_node_over) {
  // A node the browse found first (browse.hpp) that the engine's master then lists: from that list
  // on it is the poller's, asked in the engine's protocol, and its own record replaces the
  // browse's.
  World w(quick());
  w.add(30, NodeKind::game, 1, 0);
  HubNode b;
  b.address = sim_address(30, 27500);
  b.browsed = true;
  b.have = true;
  b.status.name = "as browsed";
  b.heard_us = 0;
  w.poller.nodes.push_back(b);
  w.run_s(4);
  CHECK(w.poller.nodes.size() == 1);
  const HubNode* n = poller_find(w.poller, sim_address(30, 27500));
  CHECK(n && !n->browsed && n->listed && n->status.name == "node 30");
}

TEST(a_tv_node_naming_its_server_puts_a_watch_on_that_servers_record) {
  Poller p;
  HubNode server, tv, other;
  server.address = ipv4(10, 0, 0, 5, 27500);
  server.kind = NodeKind::game;
  server.have = true;
  other = server;
  other.address = ipv4(10, 0, 0, 5, 27501);
  tv.address = ipv4(10, 0, 0, 5, 27900);
  tv.kind = NodeKind::tv;
  tv.have = true;
  // The node watches the server on its own host, so it names it on loopback.
  tv.status.keys = {{std::string(kSourceKey), "127.0.0.1:27500"}, {"viewers", "3"}};
  p.nodes = {server, tv, other};
  poller_attach_broadcasts(p);
  CHECK(p.nodes[0].status.streams.size() == 1);
  CHECK(p.nodes[0].status.streams[0].node == tv.address);
  CHECK(p.nodes[0].status.streams[0].viewers == 3);
  CHECK(p.nodes[2].status.streams.empty());
  // One a browser can watch goes before one it cannot, and one of every view before a spectator's.
  HubNode page = tv, every = tv;
  page.address.port = 27901;
  page.status.keys.emplace_back("web", "27901");
  every.address.port = 27902;
  every.status.keys.emplace_back("web", "27902");
  every.status.keys.emplace_back(std::string(kViewsKey), "all");
  p.nodes.push_back(page);
  p.nodes.push_back(every);
  poller_attach_broadcasts(p);
  const auto& three = p.nodes[0].status.streams;
  CHECK(three.size() == 3);
  CHECK(three.size() == 3 && three[0].node == every.address && three[1].node == page.address &&
        three[2].node == tv.address);
  p.nodes.resize(3);
  // Again: the stream is laid once, not twice; gone with the node's record, gone from the card.
  poller_attach_broadcasts(p);
  CHECK(p.nodes[0].status.streams.size() == 1);
  p.nodes[1].have = false;
  poller_attach_broadcasts(p);
  CHECK(p.nodes[0].status.streams.empty());
}

TEST(a_server_named_by_hand_is_asked_with_no_master) {
  // A match hosted on this machine (config.hpp's `hub_servers local`): no master lists it, the
  // hub asks it anyway, shows it once it answers, keeps it when no master lists it, and shows it
  // no more once it has been silent long enough.
  PollerConfig c = quick();
  c.servers = {sim_address(40, 27500), sim_address(41, 27500)};
  World w(c);
  Node& a = w.add(40, NodeKind::game, 1, 0);
  master_beat_stop(a.beat, a.port, w.now);  // never heartbeats
  CHECK(w.poller.nodes.size() == 2 && w.poller.nodes[0].pinned);
  w.run_s(3);
  const HubNode* n = poller_find(w.poller, sim_address(40, 27500));
  CHECK(n && n->have && n->listed && n->status.name == "node 40");
  const HubNode* none = poller_find(w.poller, sim_address(41, 27500));
  CHECK(none && !none->have);  // nothing there yet: kept, asked again
  a.answering = false;
  w.run_s(20);
  n = poller_find(w.poller, sim_address(40, 27500));
  CHECK(n && !n->have && w.poller.nodes.size() == 2);
  a.answering = true;
  w.run_s(3);
  n = poller_find(w.poller, sim_address(40, 27500));
  CHECK(n && n->have);  // back within a busy period
}

TEST(a_server_named_by_hand_that_never_answers_is_told_of_once) {
  PollerConfig c = quick();
  c.servers = {sim_address(40, 27500), sim_address(41, 27500), loopback_v4(27500)};
  World w(c);
  w.add(40, NodeKind::game, 1, 0);
  CHECK(poller_silent(w.poller).empty());  // not asked yet
  w.run_s(10);
  std::vector<std::string> said = poller_silent(w.poller);
  CHECK(said.size() == 1);  // neither the one that answers nor this machine's own
  CHECK_MSG(said[0].find(to_string(sim_address(41, 27500))) == 0, said[0]);
  CHECK(said[0].find("next: check its address") != std::string::npos);
  w.run_s(10);
  CHECK(poller_silent(w.poller).empty());  // once
}

// A socket on loopback hears no other machine, so a hub kept to this one asks from every address.
TEST(a_hub_kept_to_this_machine_asks_from_every_address) {
  CHECK(asking_from(loopback_v4(28900)) == ipv4(0, 0, 0, 0, 28900));
  Address six;
  CHECK(parse_address("[::1]:28900", six));
  CHECK(asking_from(six) == ipv4(0, 0, 0, 0, 28900));
  const Address named = ipv4(192, 0, 2, 7, 28900);
  CHECK(asking_from(named) == named);
}

TEST(a_record_of_a_game_not_shown_is_passed_by) {
  PollerConfig c = quick();
  c.shown = [](const Status& s) { return s.map != "hidden"; };
  World w(c);
  Node& a = w.add(10, NodeKind::game, 0, 1);
  w.add(11, NodeKind::game, 0, 1);
  a.status.map = "hidden";
  w.run_s(3);
  const HubNode* n = poller_find(w.poller, sim_address(10, 27500));
  CHECK(n && !n->have && n->hidden);
  CHECK(poller_count(w.poller, kind_bit(NodeKind::game)) == 1);
  a.status.map = "start";
  w.run_s(7);
  n = poller_find(w.poller, sim_address(10, 27500));
  CHECK(n && n->have && !n->hidden);
}
