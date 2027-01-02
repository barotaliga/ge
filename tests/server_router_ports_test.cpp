// engine/server/router_ports: a range of ports and a web page's forwarded by the simulated router
// in one go, renewed, taken down when they are no longer wanted, and each thing that can go wrong
// said with what to do.
//
// ge:summary Test: many UDP and TCP ports forwarded by the simulated home router and taken down
// ge:keywords test scale_open_ports port-range router port-forward upnp nat-pmp pcp tcp cgnat
// ge:skill net testing
#include "server/router_ports.hpp"

#include <string>

#include "check.hpp"
#include "net/portmap_wire.hpp"
#include "net/sim_network.hpp"
#include "net/sim_router.hpp"

namespace gn = ge::net;
namespace sv = ge::server;

namespace {

constexpr uint32_t kHome = 1, kPublic = 11, kGateway = 21;
constexpr int64_t kS = 1'000'000;

struct Home {
  gn::SimNetwork net = gn::make_sim_network(7, {});
  gn::SimRouter router;
  gn::Transport sock;
  sv::RouterPorts ports;
  std::string gateway = gn::to_string(gn::sim_address(kGateway, gn::portmap_wire::kServerPort));
  int64_t now = 0;

  Home(uint8_t speaks, uint32_t lease_s = 7200) {
    gn::NatConfig nc;
    nc.kind = gn::NatKind::symmetric;
    nc.public_node = kPublic;
    nc.inside = {kHome, kHome + 1};
    nc.gateway = kGateway;
    gn::SimRouterConfig rc;
    rc.nat = gn::sim_add_nat(net, nc);
    rc.protocols = speaks;
    rc.max_lifetime_s = lease_s;
    CHECK(gn::sim_router_init(router, net, rc, 0));
    CHECK(gn::open_sim_transport(sock, net, gn::sim_address(kHome, 5350)));
    ports.given = &sock;
    ports.seed = 3;
  }
  void run(const std::vector<sv::RouterPort>& wanted, int64_t us) {
    for (const int64_t until = now + us; now < until; now += 10'000) {
      gn::sim_advance(net, now);
      gn::sim_router_update(router, now);
      sv::router_ports(ports, wanted, gateway, now);
    }
  }
  std::string said() {
    std::string all;
    for (const std::string& line : ports.said) all += line + "\n";
    ports.said.clear();
    return all;
  }
  int udp() { return gn::sim_router_forwards(router, now); }
  int tcp() { return gn::sim_router_tcp_forwards(router, now); }
};

const std::vector<sv::RouterPort> kWanted{{27500}, {27501}, {27502}, {27910}, {28080, true}};

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

}  // namespace

TEST(router_ports_open_a_range_and_a_web_page_and_close_them) {
  for (const gn::PortmapProto p :
       {gn::PortmapProto::pcp, gn::PortmapProto::natpmp, gn::PortmapProto::upnp}) {
    // Leases of 20 s; UPnP does not say what it gives, so what it is asked for.
    Home h(gn::portmap_bit(p), p == gn::PortmapProto::upnp ? 7200 : 20);
    h.run(kWanted, 20 * kS);
    CHECK(h.udp() == 4 && h.tcp() == 1);
    const std::string said = h.said();
    CHECK_MSG(said.starts_with("The router forwards UDP 27500-27502, 27910 and TCP 28080 to this "
                               "machine: it is reached at "),
              said + gn::portmap_proto_name(p));
    // Held for two minutes, and nothing more is said.
    h.run(kWanted, 120 * kS);
    const std::string later = h.said();
    CHECK_MSG(h.udp() == 4 && h.tcp() == 1 && later.empty(),
              later + gn::portmap_proto_name(p) + " tcp " + std::to_string(h.tcp()));
    // One fewer, then none.
    h.run({{27500}, {28080, true}}, 3 * kS);
    CHECK(h.udp() == 1 && h.tcp() == 1);
    h.run({}, 3 * kS);
    CHECK(h.udp() == 0 && h.tcp() == 0);
    CHECK(sv::router_ports_done(h.ports) && !sv::router_ports_busy(h.ports));
  }
}

TEST(router_ports_another_machine_has_are_said_and_asked_again) {
  for (const uint8_t speaks :
       {gn::portmap_bit(gn::PortmapProto::pcp), gn::portmap_bit(gn::PortmapProto::upnp)}) {
    Home h(speaks);
    CHECK(gn::sim_nat_forward(h.net, 0, gn::sim_address(kHome + 1, 27501), 27501, 60 * kS));
    h.run(kWanted, 10 * kS);
    const std::string said = h.said();
    CHECK_MSG(has(said, "forwards UDP 27500, 27502, 27910 and TCP 28080") &&
                  has(said, "refused UDP 27501: another machine may have them"),
              said);
    CHECK(h.udp() == 4);  // the other's among them, and none of ours elsewhere
    h.run(kWanted, sv::kAgainUs);
    CHECK_MSG(has(h.said(), "forwards UDP 27500-27502, 27910"), h.ports.told);
  }
}

TEST(router_ports_say_what_to_do_when_no_router_answers) {
  Home h(0);
  h.run(kWanted, 60 * kS);
  const std::string said = h.said();
  CHECK_MSG(has(said, "No router answered") && has(said, "UDP 27500-27502, 27910 and TCP 28080") &&
                has(said, "scale_gateway"),
            said);
  CHECK(h.router.stats.mapped == 0);
  h.run({}, kS);
  CHECK(sv::router_ports_done(h.ports));
}

TEST(router_ports_move_to_another_router_when_one_is_named) {
  Home h(gn::kPortmapAll);
  h.run(kWanted, 5 * kS);
  CHECK(h.udp() == 4);
  h.gateway = "10.0.0.1";  // nobody there
  h.run(kWanted, 5 * kS);
  CHECK(h.udp() == 0 && h.tcp() == 0);
}

TEST(router_ports_know_an_address_nobody_outside_reaches) {
  const auto hidden = [](const char* text) {
    gn::Address a;
    CHECK(gn::parse_address(text, a));
    return sv::router_private(a);
  };
  for (const char* a : {"10.1.2.3:0", "192.168.0.2:0", "172.31.0.1:0", "100.64.3.4:0"})
    CHECK_MSG(hidden(a), a);
  for (const char* a : {"203.0.113.5:0", "172.32.0.1:0", "100.128.0.1:0"}) CHECK_MSG(!hidden(a), a);
}
