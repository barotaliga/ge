// engine/net/udp_socket.hpp and a node over real sockets: two nodes on loopback UDP connect and
// trade a reliable message, the same code the simulated network runs. A machine with no loopback
// socket (a sandbox) skips.
//
// ge:summary Test: UDP sockets on loopback, and two nodes over them
// ge:keywords test net udp socket loopback node real-network
// ge:skill net testing
#include "net/udp_socket.hpp"

#include <string>

#include "check.hpp"
#include "net/node.hpp"

using namespace ge::net;

TEST(udp_loopback_round_trip) {
  UdpSocket a, b;
  std::string err;
  if (!udp_open(a, loopback_v4(0), &err)) {
    ge::test::skip("no loopback UDP socket here: " + err);
    return;
  }
  CHECK_MSG(udp_open(b, loopback_v4(0), &err), err);
  CHECK(a.local.port != 0 && b.local.port != 0 && a.local.port != b.local.port);
  uint8_t buf[64];
  Address from;
  CHECK(udp_receive(a, buf, sizeof buf, from) == -1);  // nothing waiting: at once
  const uint8_t m[3] = {1, 2, 3};
  CHECK(udp_send(a, b.local, m, sizeof m, &err));
  int got = -1;
  for (int i = 0; i < 100000 && got < 0; i++) got = udp_receive(b, buf, sizeof buf, from);
  CHECK(got == 3 && buf[2] == 3 && from == a.local);
  udp_close(a);
  udp_close(b);
  CHECK(a.handle == -1);
  CHECK(os_entropy() != os_entropy());
}

// A probe to the limited broadcast (255.255.255.255) goes out as each interface's own broadcast,
// which every system takes (macOS refuses the limited one on an unbound socket), and a socket
// listening on every address of this machine hears it. A sandbox with no broadcast skips.
TEST(udp_a_limited_broadcast_reaches_a_listener_on_this_machine) {
  UdpSocket a, b;
  std::string err;
  if (!udp_open(b, ipv4(0, 0, 0, 0, 0), &err) || !udp_open(a, ipv4(0, 0, 0, 0, 0), &err)) {
    ge::test::skip("no UDP socket here: " + err);
    return;
  }
  const uint8_t m[3] = {7, 8, 9};
  if (!udp_send(a, ipv4(255, 255, 255, 255, b.local.port), m, sizeof m, &err)) {
    ge::test::skip("this machine sends no broadcast: " + err);
    return;
  }
  uint8_t buf[64];
  Address from;
  int got = -1;
  for (int i = 0; i < 200000 && got < 0; i++) got = udp_receive(b, buf, sizeof buf, from);
  CHECK_MSG(got == 3 && buf[0] == 7, "the broadcast was not heard on this machine");
  udp_close(a);
  udp_close(b);
}

TEST(udp_two_nodes_talk) {
  Transport ht, ct;
  std::string err;
  if (!open_udp_transport(ht, loopback_v4(0), &err) ||
      !open_udp_transport(ct, loopback_v4(0), &err)) {
    ge::test::skip("no loopback UDP socket here: " + err);
    return;
  }
  NodeConfig hc;
  hc.protocol = protocol_id("udp-test", 1);
  hc.accept = true;
  hc.max_peers = 2;
  hc.channels.count = 1;
  hc.channels.delivery[0] = Delivery::reliable;
  hc.seed = os_entropy();
  NodeConfig cc = hc;
  cc.accept = false;
  cc.max_peers = 1;
  cc.seed = os_entropy();
  Node host, client;
  node_init(host, hc, ht);
  node_init(client, cc, ct);
  node_connect(client, ht.local, 0);
  bool sent = false, heard = false;
  // The clock here is a counter, not the wall: each loop is a millisecond to the nodes.
  for (int64_t t = 0; t < 3000000 && !heard; t += 1000) {
    node_update(host, t);
    node_update(client, t);
    for (const Event& e : host.events) {
      if (e.type == EventType::message && e.size == 5)
        heard = std::string(reinterpret_cast<const char*>(event_data(host, e)), 5) == "hello";
    }
    if (!sent && peer_connected(client, 0))
      sent = node_send(client, 0, 0, reinterpret_cast<const uint8_t*>("hello"), 5);
    node_flush(host, t);
    node_flush(client, t);
  }
  CHECK(heard);
  close_transport(ht);
  close_transport(ct);
}

// `showip`'s lines: the canonical name, each address with its reverse name, then the sockets.
TEST(showip_lists_the_machines_addresses_then_the_servers_sockets) {
  Address v4, v6, udp, tcp;
  CHECK(parse_address("192.168.1.20:0", v4) && parse_address("[fe80::1]:0", v6));
  CHECK(parse_address("0.0.0.0:27910", udp) && parse_address("0.0.0.0:27910", tcp));
  const std::string text = showip_text("box.example", {{v4, "box.lan"}, {v6, ""}},
                                       {{"Server UDP", udp}, {"Server TCP", tcp}});
  CHECK_MSG(text ==
                "Hostname: box.example\n"
                "IP      : 192.168.1.20 (box.lan)\n"
                "IP6     : fe80::1\n"
                "Server UDP socket bound to 0.0.0.0:27910\n"
                "Server TCP socket bound to 0.0.0.0:27910\n",
            text);
  // The machine's own: a name, or the resolver's refusal in the game's words.
  std::string name, canonical, why;
  std::vector<HostAddress> mine;
  if (host_addresses(name, canonical, mine, true, &why))
    CHECK(!name.empty());
  else
    CHECK_MSG(why.rfind("Couldn't ", 0) == 0, why);
}
