// MANY PORTS OPENED ON THE HOME ROUTER by one program, UDP and TCP: the ranges of the games'
// servers and the web pages beside them (`scale_open_ports`, docs/servers.md § Ports opened on the
// router). One port of one server is router.hpp's. The asking is net/portmap.hpp's.
//
// - ONE AT A TIME. A home router is a small machine, and most serve one request after the other:
//   the first port finds the way that works (PCP, NAT-PMP, UPnP), each next one is asked the same
//   way at once. Renewals, at half a lease's life, take their turn too.
// - THE SAME PORT OUTSIDE or none: the lists name a server by its port, so one the router gives
//   elsewhere is given back and counts as refused. A refused one is asked again every kAgainUs, and
//   so is a router that did not answer.
// - WHAT IT SAYS (`said`), when it has settled and is not what it said last: what is open and at
//   which public address, what is not and what to do, and when that address is none the internet
//   reaches (the router stands behind another, or the provider shares one address among homes).
// - CLOSED when no longer wanted: call with none wanted until `router_ports_done`. A program that
// is
//   killed leaves its leases to run out, an hour at most, where the router gives leases.
//
// ge:summary Many UDP and TCP ports forwarded by the home router, kept, and taken down
// ge:keywords scale_open_ports scale_gateway port-forward open-ports port-range router upnp nat-pmp
// ge:keywords pcp tcp browser-port cgnat private-address router_ports home-server
// ge:skill net
// ge:test tests/server_router_ports_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "net/portmap.hpp"
#include "net/transport.hpp"

namespace ge::server {

constexpr int64_t kAgainUs = 600'000'000;

struct RouterPort {
  uint16_t port = 0;
  bool tcp = false;
  auto operator<=>(const RouterPort&) const = default;
};

struct RouterPorts {
  struct One {
    RouterPort at;
    net::Portmap pm;
    bool leaving = false;  // no longer wanted
    int64_t again_us = 0;  // refused: asked again then (0: not asked yet, or open)
  };
  std::vector<std::unique_ptr<One>> all;
  One* asking = nullptr;            // whose turn it is
  net::Transport own;               // the router's socket, opened when first needed
  net::Transport* given = nullptr;  // or the caller's (a test's simulated network)
  uint64_t seed = 0;                // PCP's nonce (0: the machine's random source)
  std::string gateway;              // as it was asked with
  net::Address outside;             // the router's public address (family none: not known)
  std::string told;                 // the last line said
  std::vector<std::string> said;    // lines for the console (the caller clears them)
};

// A few times a second, and every few milliseconds while `router_ports_busy`: what is `wanted` is
// asked of the router `gateway` names (router.hpp's router_gateway), what no longer is, taken down.
void router_ports(RouterPorts& k, const std::vector<RouterPort>& wanted, const std::string& gateway,
                  int64_t now_us);
bool router_ports_busy(const RouterPorts& k);
// Nothing is open or asked any more.
bool router_ports_done(const RouterPorts& k);
// The open ones, or those that are not, as words: "UDP 27500-27507, 27910 and TCP 28080"; "" none.
std::string router_ports_text(const RouterPorts& k, bool open);

// Whether nobody on the internet can reach `a`: a home's own range, or one a provider shares.
bool router_private(const net::Address& a);

}  // namespace ge::server
