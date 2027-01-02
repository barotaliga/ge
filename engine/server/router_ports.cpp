// Many ports opened on the home router, defined.
//
// voice: agent (an operator's program: its lines are for whoever hosts; docs/architecture.md
// § Player text).
//
// ge:summary Ports asked of the router in turn, renewed, refused ones retried, all taken down
// ge:keywords port-forward port-range router upnp nat-pmp pcp tcp
// ge:skill net
// ge:test tests/server_router_ports_test.cpp
#include "server/router_ports.hpp"

#include <algorithm>

#include "net/portmap_wire.hpp"
#include "server/router.hpp"

namespace ge::server {

namespace {

using One = RouterPorts::One;
using net::PortmapState;

// An address without its port.
std::string host_text(const net::Address& a) {
  const std::string s = net::to_string(a);
  return s.substr(0, s.rfind(':'));
}

bool is_open(const One& o) {
  return o.pm.state == PortmapState::mapped && o.pm.external.port == o.at.port;
}

net::Transport* socket_of(RouterPorts& k) {
  if (k.given != nullptr) return k.given;
  net::Address any;
  if (k.own.kind == net::TransportKind::none &&
      (!net::parse_address("0.0.0.0:0", any) || !net::open_udp_transport(k.own, any, nullptr)))
    return nullptr;
  return &k.own;
}

void begin(RouterPorts& k, One& o, net::Transport& t, int64_t now_us) {
  const auto known = std::find_if(k.all.begin(), k.all.end(), [](const auto& other) {
    return other->pm.state == PortmapState::mapped;
  });
  net::PortmapConfig c;
  router_gateway(k.gateway, c.gateway);
  c.internal_port = c.external_port = o.at.port;
  c.tcp = o.at.tcp;
  c.seed = k.seed != 0 ? k.seed + o.at.port + (o.at.tcp ? 65536 : 0) : net::os_entropy();
  c.description = "game server";
  if (c.gateway.family == net::Family::none)  // no router known: UPnP's search alone
    c.protocols = net::portmap_bit(net::PortmapProto::upnp);
  const net::Portmap like = known != k.all.end() ? (*known)->pm : net::Portmap{};
  net::portmap_init(o.pm, c, t);
  if (like.state == PortmapState::mapped)
    net::portmap_start_like(o.pm, like, now_us);
  else
    net::portmap_start(o.pm, now_us);
}

// `o`'s turn is over: what came of it.
void settle(RouterPorts& k, One& o, int64_t now_us) {
  if (o.pm.state == PortmapState::mapped) {
    k.outside = o.pm.external;
    k.outside.port = 0;
    o.again_us = 0;
    if (is_open(o)) return;
    net::portmap_close(o.pm, now_us);  // given elsewhere: nobody would look for it there
    k.asking = &o;
    return;
  }
  if (o.pm.state == PortmapState::failed && o.pm.why == net::PortmapWhy::lease_lost) {
    o.pm.state = PortmapState::idle;  // the router forgot it (it was restarted): asked anew
    return;
  }
  o.again_us = now_us + kAgainUs;
  if (o.pm.why != net::PortmapWhy::no_router) return;
  for (auto& other : k.all)  // a router that is not there need not be asked for each
    if (other->pm.state == PortmapState::idle) {
      other->pm.why = net::PortmapWhy::no_router;
      other->again_us = o.again_us;
    }
}

// Whose turn is next: what is to go, then what runs out, then what is not open yet.
One* next(RouterPorts& k, int64_t now_us) {
  for (auto& o : k.all)
    if (o->leaving) return o.get();
  for (auto& o : k.all)
    if (net::portmap_due(o->pm, now_us)) return o.get();
  for (auto& o : k.all)
    if (o->pm.state != PortmapState::mapped && now_us >= o->again_us) return o.get();
  return nullptr;
}

void say(RouterPorts& k) {
  const std::string open = router_ports_text(k, true), shut = router_ports_text(k, false);
  const bool silent = std::all_of(k.all.begin(), k.all.end(), [](const auto& o) {
    return o->pm.why == net::PortmapWhy::no_router;
  });
  std::string line;
  if (!open.empty()) {
    line = "The router forwards " + open + " to this machine: it is reached at " +
           host_text(k.outside) + ".";
    if (router_private(k.outside))
      line +=
          " That is not an address on the internet: the router stands behind another one, or the "
          "provider shares one address among homes. Players outside get in only when the other "
          "router forwards the ports too, or with a public address from the provider.";
  }
  if (!shut.empty())
    line += std::string(line.empty() ? "" : " ") +
            (silent ? "No router answered, so these ports are not open: " + shut +
                          ". Switch on UPnP (or NAT-PMP) in the router's settings, open them there "
                          "by hand, or name the router with scale_gateway."
                    : "The router refused " + shut +
                          ": another machine may have them. Open them in its settings by hand, or "
                          "choose others.");
  if (line.empty() || line == k.told) return;
  k.told = line;
  k.said.push_back(line);
}

}  // namespace

bool router_ports_busy(const RouterPorts& k) { return k.asking != nullptr; }
bool router_ports_done(const RouterPorts& k) { return k.all.empty(); }

bool router_private(const net::Address& a) {
  if (a.family != net::Family::ipv4) return false;
  const uint8_t x = a.bytes[0], y = a.bytes[1];
  return x == 0 || x == 10 || x == 127 || (x == 100 && y >= 64 && y < 128) ||
         (x == 169 && y == 254) || (x == 172 && y >= 16 && y < 32) || (x == 192 && y == 168);
}

std::string router_ports_text(const RouterPorts& k, bool open) {
  std::string all;
  for (const bool tcp : {false, true}) {
    std::vector<uint16_t> ports;
    for (const auto& o : k.all)
      if (!o->leaving && o->at.tcp == tcp && is_open(*o) == open) ports.push_back(o->at.port);
    std::sort(ports.begin(), ports.end());
    std::string some;
    for (size_t i = 0; i < ports.size();) {
      size_t last = i;
      while (last + 1 < ports.size() && ports[last + 1] == ports[last] + 1) last++;
      some += (some.empty() ? "" : ", ") + std::to_string(ports[i]);
      if (last > i) some += "-" + std::to_string(ports[last]);
      i = last + 1;
    }
    if (some.empty()) continue;
    all += std::string(all.empty() ? "" : " and ") + (tcp ? "TCP " : "UDP ") + some;
  }
  return all;
}

void router_ports(RouterPorts& k, const std::vector<RouterPort>& wanted, const std::string& gateway,
                  int64_t now_us) {
  // What is wanted: nothing of the old router once another is named.
  const bool moved = gateway != k.gateway;
  for (auto& o : k.all)
    o->leaving = moved || std::find(wanted.begin(), wanted.end(), o->at) == wanted.end();
  if (moved && k.all.empty()) k.gateway = gateway;
  if (gateway == k.gateway)
    for (const RouterPort& w : wanted)
      if (std::none_of(k.all.begin(), k.all.end(), [&](const auto& o) { return o->at == w; })) {
        k.all.push_back(std::make_unique<One>());
        k.all.back()->at = w;
      }
  if (k.all.empty()) {
    k.told.clear();
    return;
  }
  net::Transport* t = socket_of(k);
  if (t == nullptr) {  // as no router: nothing can be asked
    for (auto& o : k.all) o->pm.why = net::PortmapWhy::no_router;
    say(k);
    std::erase_if(k.all, [](const auto& o) { return o->leaving; });
    return;
  }
  if (k.asking != nullptr) {
    One& o = *k.asking;
    net::portmap_update(o.pm, now_us);
    if (net::portmap_due(o.pm, now_us)) return;
    k.asking = nullptr;
    settle(k, o, now_us);
    if (k.asking != nullptr) return;
  }
  for (One* o = nullptr; k.asking == nullptr && (o = next(k, now_us)) != nullptr;) {
    if (o->leaving) {
      if (o->pm.state != PortmapState::mapped) {
        std::erase_if(k.all, [o](const auto& other) { return other.get() == o; });
        continue;
      }
      net::portmap_close(o->pm, now_us);
    } else if (o->pm.state == PortmapState::mapped) {
      net::portmap_update(o->pm, now_us);  // the renewal asked
    } else {
      begin(k, *o, *t, now_us);
    }
    k.asking = o;
  }
  if (k.asking == nullptr && !k.all.empty()) say(k);
}

}  // namespace ge::server
