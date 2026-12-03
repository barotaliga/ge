// engine/net/node.hpp over the simulated network: the handshake, a host's maximum (32 connect, the
// 33rd is denied), a host that takes no one, a strange protocol ignored, timeouts, disconnects and
// a connect to nobody failing.
//
// ge:summary Test: nodes' handshake, the 32-peer limit, denial, timeouts and disconnects
// ge:keywords test net node handshake max-peers deny timeout disconnect protocol
// ge:skill net testing
#include "net/node.hpp"

#include <memory>
#include <vector>

#include "check.hpp"

using namespace ge::net;

namespace {

struct End {
  Transport t;
  Node n;
};

NodeConfig config(bool host, int max_peers, uint64_t seed) {
  NodeConfig c;
  c.protocol = protocol_id("node-test", 1);
  c.accept = host;
  c.max_peers = max_peers;
  c.channels.count = 1;
  c.channels.delivery[0] = Delivery::reliable;
  c.seed = seed;
  return c;
}

std::unique_ptr<End> make_end(SimNetwork& net, uint32_t node, bool host, int max_peers) {
  auto e = std::make_unique<End>();
  open_sim_transport(e->t, net, sim_address(node, 1));
  node_init(e->n, config(host, max_peers, node + 100), e->t);
  return e;
}

// Step every end `ms` milliseconds from `now`; returns the new time.
int64_t step(SimNetwork& net, std::vector<End*> ends, int64_t now, int ms,
             std::vector<std::vector<Event>>* seen = nullptr) {
  for (int i = 0; i < ms; i += 10) {
    now += 10000;
    sim_advance(net, now);
    for (size_t k = 0; k < ends.size(); k++) {
      node_update(ends[k]->n, now);
      if (seen) {
        for (const Event& e : ends[k]->n.events) (*seen)[k].push_back(e);
      }
    }
    for (End* e : ends) node_flush(e->n, now);
  }
  return now;
}

}  // namespace

TEST(node_host_takes_32_and_denies_the_33rd) {
  LinkConditions c;
  c.latency_ms = 20;
  SimNetwork net = make_sim_network(1, c);
  auto host = make_end(net, 0, true, 32);
  std::vector<std::unique_ptr<End>> clients;
  std::vector<End*> all{host.get()};
  for (int i = 0; i < 33; i++) {
    clients.push_back(make_end(net, static_cast<uint32_t>(i + 1), false, 1));
    all.push_back(clients.back().get());
  }
  std::vector<std::vector<Event>> seen(all.size());
  int64_t now = 0;
  for (int i = 0; i < 33; i++) {
    node_connect(clients[i]->n, sim_address(0, 1), now);
    now = step(net, all, now, 10, &seen);
  }
  now = step(net, all, now, 500, &seen);
  CHECK(node_connected_count(host->n) == 32);
  int connected = 0, denied = 0;
  for (size_t k = 1; k < all.size(); k++) {
    for (const Event& e : seen[k]) {
      connected += e.type == EventType::connected;
      denied += e.type == EventType::connect_failed && e.reason == Reason::denied_full;
    }
  }
  CHECK(connected == 32 && denied == 1);
  CHECK(host->n.stats.denied == 1);
  // A message from each client reaches the host from the right peer.
  for (int i = 0; i < 32; i++) {
    const uint8_t m = static_cast<uint8_t>(i);
    CHECK(node_send(clients[i]->n, 0, 0, &m, 1));
  }
  seen.assign(all.size(), {});
  step(net, all, now, 200, &seen);
  int got = 0;
  for (const Event& e : seen[0]) {
    if (e.type != EventType::message) continue;
    got++;
    // The client in slot e.peer is the one whose address the host holds.
    CHECK(host->n.peers[e.peer].address.family == Family::sim);
  }
  CHECK(got == 32);
}

TEST(node_closed_host_and_strange_protocols) {
  SimNetwork net = make_sim_network(1, {});
  auto host = make_end(net, 0, true, 4);
  auto client = make_end(net, 1, false, 1);
  host->n.closed = true;
  std::vector<std::vector<Event>> seen(2);
  node_connect(client->n, sim_address(0, 1), 0);
  step(net, {host.get(), client.get()}, 0, 100, &seen);
  CHECK(seen[1].size() == 1 && seen[1][0].reason == Reason::denied_closed);

  // A node of another protocol is never heard.
  auto other = std::make_unique<End>();
  open_sim_transport(other->t, net, sim_address(2, 1));
  NodeConfig oc = config(false, 1, 7);
  oc.protocol = protocol_id("node-test", 2);
  node_init(other->n, oc, other->t);
  host->n.closed = false;
  node_connect(other->n, sim_address(0, 1), 1000000);
  seen.assign(3, {});
  step(net, {host.get(), client.get(), other.get()}, 1000000, 300, &seen);
  CHECK(host->n.stats.foreign > 0);
  CHECK(node_connected_count(host->n) == 0);
}

TEST(node_times_out_disconnects_and_fails_to_reach_nobody) {
  SimNetwork net = make_sim_network(1, {});
  auto host = make_end(net, 0, true, 4);
  auto a = make_end(net, 1, false, 1);
  auto b = make_end(net, 2, false, 1);
  node_connect(a->n, sim_address(0, 1), 0);
  node_connect(b->n, sim_address(0, 1), 0);
  std::vector<std::vector<Event>> seen(3);
  int64_t now = step(net, {host.get(), a.get(), b.get()}, 0, 100, &seen);
  CHECK(node_connected_count(host->n) == 2);

  // a says goodbye: the host hears it at once.
  node_disconnect(a->n, 0, now);
  seen.assign(3, {});
  now = step(net, {host.get(), a.get(), b.get()}, now, 50, &seen);
  CHECK(seen[0].size() == 1 && seen[0][0].type == EventType::disconnected &&
        seen[0][0].reason == Reason::remote_closed);

  // b goes silent (its link cut): the host times it out after five seconds.
  LinkConditions cut;
  cut.loss = 1;
  sim_set_path(net, 0, 2, cut);
  seen.assign(3, {});
  now = step(net, {host.get(), b.get()}, now, 5200, &seen);
  CHECK(seen[0].size() == 1 && seen[0][0].reason == Reason::timed_out);
  CHECK(node_connected_count(host->n) == 0);

  // A connect to an address nobody holds fails after its timeout.
  auto lonely = make_end(net, 9, false, 1);
  node_connect(lonely->n, sim_address(42, 1), now);
  std::vector<std::vector<Event>> s1(1);
  step(net, {lonely.get()}, now, 5100, &s1);
  CHECK(s1[0].size() == 1 && s1[0][0].reason == Reason::connect_timed_out);
}

TEST(node_fake_conditions_on_a_transport_delay_and_drop_its_sends) {
  SimNetwork net = make_sim_network(3, LinkConditions{});
  auto host = make_end(net, 0, true, 4);
  auto client = make_end(net, 1, false, 1);
  FakeLink fake;
  LinkConditions c;
  c.latency_ms = 80;  // one way, on the client's sends alone
  c.drop_every = 4;   // and one of every four lost
  transport_fake(client->t, &fake, c, 9);
  int64_t now = 0;
  const int peer = node_connect(client->n, sim_address(0, 1), now);
  step(net, {host.get(), client.get()}, now, 3000);
  CHECK(peer_connected(client->n, peer));
  // The round trip the client measures carries the fake 80 ms its sends wait (and the ticks).
  const double rtt = client->n.peers[static_cast<size_t>(peer)].conn.stats.rtt_ms;
  CHECK(rtt > 80 && rtt < 130);
  CHECK(fake.lost > 0 && fake.delayed > 0 && fake.overflow == 0);
  // The client's own loss meter (smoothed) sees its sends go missing.
  const double loss = client->n.peers[static_cast<size_t>(peer)].conn.stats.loss;
  CHECK_MSG(loss > 0.05, "loss " + std::to_string(loss));
  transport_fake(client->t, nullptr, c, 0);
  CHECK(client->t.fake == nullptr);
}

namespace {

// A host and a client on a clean link of 5 ms each way, channels 0 unreliable, 1 sequenced and
// 2 reliable, both pumped (update, then flush) every 4 ms: a link's cost when little is said.
struct QuietLink {
  SimNetwork net;
  std::unique_ptr<End> host, client;
  int64_t now = 0;
  int snapshots_hz = 0, inputs_hz = 0, lines_hz = 0;  // down, up, and each way
  int lines_got = 0;

  QuietLink()
      : net(make_sim_network(1, [] {
          LinkConditions c;
          c.latency_ms = 5;
          return c;
        }())) {
    host = end(0, true);
    client = end(1, false);
    node_connect(client->n, sim_address(0, 1), now);
    run(1000);
  }
  std::unique_ptr<End> end(uint32_t node, bool accept) {
    auto e = std::make_unique<End>();
    open_sim_transport(e->t, net, sim_address(node, 1));
    NodeConfig c = config(accept, 1, node + 100);
    c.channels.count = 3;
    c.channels.delivery[0] = Delivery::unreliable;
    c.channels.delivery[1] = Delivery::sequenced;
    c.channels.delivery[2] = Delivery::reliable;
    node_init(e->n, c, e->t);
    return e;
  }
  static bool due(int hz, int64_t from, int64_t to) {
    return hz > 0 && to * hz / 1000000 != from * hz / 1000000;
  }
  void run(int ms) {
    const uint8_t bytes[40] = {};
    for (const int64_t until = now + ms * 1000ll; now < until;) {
      const int64_t before = now;
      now += 4000;
      sim_advance(net, now);
      for (End* e : {host.get(), client.get()}) {
        node_update(e->n, now);
        for (const Event& ev : e->n.events)
          lines_got += ev.type == EventType::message && ev.channel == 2;
      }
      if (due(snapshots_hz, before, now)) node_send(host->n, 0, 0, bytes, 40);
      if (due(inputs_hz, before, now)) node_send(client->n, 0, 1, bytes, 12);
      if (due(lines_hz, before, now)) {
        node_send(host->n, 0, 2, bytes, 24);
        node_send(client->n, 0, 2, bytes, 24);
      }
      node_flush(host->n, now);
      node_flush(client->n, now);
    }
  }
  const LinkStats& stats(const End& e) const { return e.n.peers[0].conn.stats; }
};

// The round trip an end may measure on QuietLink: the link's 10 ms, over it by each end's wait
// for its next pump and no more (an ack's hold is told and left out), never under.
bool rtt_true(double rtt_ms) { return rtt_ms >= 9.9 && rtt_ms <= 10 + 2 * 4 + 0.3; }

}  // namespace

TEST(node_two_idle_ends_trade_keepalives_and_never_an_ack_for_an_ack) {
  QuietLink q;
  const LinkStats h0 = q.stats(*q.host), c0 = q.stats(*q.client);
  q.run(10000);
  const LinkStats h1 = q.stats(*q.host), c1 = q.stats(*q.client);
  // A keepalive every 100 ms each way, whatever the pump: 250 pumps a second sent 250 packets a
  // second while each end answered the other's answers.
  const uint64_t host_sent = h1.packets_sent - h0.packets_sent;
  const uint64_t client_sent = c1.packets_sent - c0.packets_sent;
  CHECK_MSG(host_sent >= 90 && host_sent <= 105, std::to_string(host_sent));
  CHECK_MSG(client_sent >= 90 && client_sent <= 105, std::to_string(client_sent));
  CHECK_MSG((c1.bytes_received - c0.bytes_received) / 10 < 250,
            std::to_string((c1.bytes_received - c0.bytes_received) / 10) + " B/s");
  // The link still reads true: every keepalive acked, the hold left out of the round trip.
  CHECK(h1.packets_lost == 0 && c1.packets_lost == 0);
  CHECK(h1.rtt_samples > h0.rtt_samples + 50);
  CHECK_MSG(rtt_true(h1.rtt_ms), std::to_string(h1.rtt_ms));
  CHECK_MSG(rtt_true(c1.rtt_ms), std::to_string(c1.rtt_ms));
}

TEST(node_a_listening_end_acks_on_its_keepalives) {
  QuietLink q;
  q.snapshots_hz = 20;
  const LinkStats h0 = q.stats(*q.host), c0 = q.stats(*q.client);
  q.run(10000);
  const LinkStats h1 = q.stats(*q.host), c1 = q.stats(*q.client);
  const uint64_t host_sent = h1.packets_sent - h0.packets_sent;
  const uint64_t client_sent = c1.packets_sent - c0.packets_sent;
  CHECK_MSG(host_sent >= 199 && host_sent <= 202, std::to_string(host_sent));
  CHECK_MSG(client_sent >= 90 && client_sent <= 105, std::to_string(client_sent));
  CHECK(h1.packets_lost == 0 && c1.packets_lost == 0);
  // The host's snapshots are acked up to 100 ms late, and its round trip does not show it.
  CHECK_MSG(rtt_true(h1.rtt_ms), std::to_string(h1.rtt_ms));
}

TEST(node_a_game_s_two_way_traffic_sends_no_packet_without_a_message) {
  QuietLink q;
  q.snapshots_hz = 20;
  q.inputs_hz = 72;
  const LinkStats h0 = q.stats(*q.host), c0 = q.stats(*q.client);
  q.run(10000);
  const LinkStats h1 = q.stats(*q.host), c1 = q.stats(*q.client);
  CHECK_MSG(h1.packets_sent - h0.packets_sent == 200,
            std::to_string(h1.packets_sent - h0.packets_sent));
  CHECK_MSG(c1.packets_sent - c0.packets_sent == 720,
            std::to_string(c1.packets_sent - c0.packets_sent));
  CHECK(h1.packets_lost == 0 && c1.packets_lost == 0);
  // An input's ack waits up to 50 ms for a snapshot to ride, and says so: the client's ping
  // reads the link, not the host's send rate.
  CHECK_MSG(rtt_true(h1.rtt_ms), std::to_string(h1.rtt_ms));
  CHECK_MSG(rtt_true(c1.rtt_ms), std::to_string(c1.rtt_ms));
}

TEST(node_a_reliable_message_is_acked_at_the_next_flush_and_never_sent_twice) {
  QuietLink q;
  q.lines_hz = 2;
  const LinkStats h0 = q.stats(*q.host), c0 = q.stats(*q.client);
  q.run(10000);
  q.lines_hz = 0;
  q.run(500);
  const LinkStats h1 = q.stats(*q.host), c1 = q.stats(*q.client);
  CHECK_MSG(q.lines_got == 40, std::to_string(q.lines_got));
  CHECK_MSG(h1.resends == h0.resends && c1.resends == c0.resends,
            std::to_string(h1.resends) + " and " + std::to_string(c1.resends) + " resends");
  CHECK(h1.packets_lost == 0 && c1.packets_lost == 0);
  CHECK_MSG(rtt_true(h1.rtt_ms), std::to_string(h1.rtt_ms));
}
