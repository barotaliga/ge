// THE SERVER'S PORT OPENED ON THE HOME ROUTER: a dedicated server at home asks the router to
// forward its game port from the internet (`sv_open_port 1`), so players anywhere join it with no
// one setting up the router by hand. The same for every game on the engine: the asking is
// engine/net/portmap.hpp's (PCP, then NAT-PMP, then UPnP), from a socket of its own beside the
// game's.
//
// - THE ROUTER: `sv_gateway` names it (an address, port 5351 when left out); "" finds the
//   machine's default route where the system tells it (Linux), and UPnP's search finds a router
//   with none named.
// - THE FORWARD is asked for the game's UDP port, the same port outside, for an hour at a time and
//   renewed at half its life. A lease the router drops is asked for again.
// - WHAT IT SAYS (`said`, for the server's console and log), once each: the forward made with the
//   public address players reach the server at, or why none was ("no router answered"), or the
//   forward lost.
// - CLOSED with the server: the router is asked to take the forward down (`router_close`, then
//   `router_frame` until `router_done`, a second at most).
// - A HOST THAT COMES AND GOES (a window's match: hosted, stopped, moved to another port; the
//   dedicated server's too): `RouterKeep` is told each frame the port it wants forwarded (0: none)
//   and keeps the forward for it. A forward no longer wanted is taken down before the next is asked
//   for (none wanted for two seconds: taken down), and nothing waits but `router_keep_end`, when
//   the program closes.
//
// The clock is the caller's; over the simulated network it replays to the bit (the router's test
// runs against engine/net/sim_router.hpp).
//
// ge:summary The server's game port forwarded by the home router (sv_open_port, sv_gateway)
// ge:keywords sv_open_port sv_gateway port-forward open-port router upnp nat-pmp pcp home-server
// ge:keywords public-address default-gateway router_open router_frame router_close router_keep
// ge:keywords listen-server window-hosting router_keep_end
// ge:skill net
// ge:test tests/server_router_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "net/portmap.hpp"
#include "net/transport.hpp"

namespace ge::server {

struct ServerRouter {
  net::Portmap pm;
  net::Transport* transport = nullptr;  // the router's socket (the caller's)
  bool on = false;
  net::PortmapState told = net::PortmapState::idle;  // the state last said
  uint16_t port = 0;
  std::vector<std::string> said;  // lines for the console, in order (the caller clears them)
};

// The router as `sv_gateway` names it (`text`: an address, port 5351 when left out), else the
// machine's default route (Linux's route table); false when neither gives one.
bool router_gateway(const std::string& text, net::Address& out);

// Ask the router at `gateway` (none: UPnP's search alone) to forward UDP `port` to this machine,
// over `transport` (a socket of the router's own). `seed` draws PCP's nonce.
void router_open(ServerRouter& r, net::Transport& transport, const net::Address& gateway,
                 uint16_t port, uint64_t seed, int64_t now_us);
// Read the router's answers, renew, and say what changed.
void router_frame(ServerRouter& r, int64_t now_us);
// Ask the router to take the forward down; `router_frame` until `router_done`.
void router_close(ServerRouter& r, int64_t now_us);
bool router_done(const ServerRouter& r);

// The forward kept for whatever port a host wants each frame.
struct RouterKeep {
  ServerRouter r;
  net::Transport own;               // the router's socket, opened when first needed
  net::Transport* given = nullptr;  // or the caller's (a test's simulated network)
  uint64_t seed = 0;                // PCP's nonce (0: the machine's random source)
  std::string gateway;              // sv_gateway as the forward was asked with
  int64_t idle_since = -1;          // when the host stopped wanting the forward (-1: it wants it)
  uint16_t refused = 0;             // the port no socket could be opened for (said once)
  bool closing = false;             // a forward no longer wanted, being taken down
};

// Each frame: the forward of UDP `port` (0: none) asked of the router `gateway` names
// (`router_gateway`), the last one taken down first when either changed; lines in `k.r.said`. When
// no port is wanted, the forward is taken down only after `kRouterKeepGraceUs`, so a host that
// closes and opens its socket again across a change of map keeps it.
inline constexpr int64_t kRouterKeepGraceUs = 2000000;
void router_keep(RouterKeep& k, uint16_t port, const std::string& gateway, int64_t now_us);
// Closing: the forward taken down, a second at most (the wait is the caller's thread's), and the
// socket closed.
void router_keep_end(RouterKeep& k, int64_t now_us);

}  // namespace ge::server
