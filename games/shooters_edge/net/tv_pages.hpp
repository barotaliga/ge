// A WATCHED MATCH ON A PAGE: the TV node a game's watcher broadcasts through when the hub wants the
// match in a browser (`setv --watch=<server> --web=<port>`). It is one node on the engine's TV wire
// (engine/tv/net_link.hpp), whatever game is on it: browsers join on its WebSocket port, our own
// windows (`se -tv`) on its UDP port, and it answers a status ask there with the game server whose
// match it shows, which is how a hub puts the match on that server's card. A game feeds it the
// match as its broadcast writes it (`tv_feed(pages.host.tv, bytes, now_ms)`).
//
// ge:summary The TV node that shows a watched server to browsers, for any game's watcher
// ge:keywords tv pages browser websocket web-port watch hub source status setv any-game tv_pages
// ge:skill net replay
// ge:test tests/shooters_edge_q2_tv_face_test.cpp tests/shooters_edge_q3_tv_relay_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"
#include "tv/net_link.hpp"
#include "tv/websocket.hpp"

namespace shooters_edge::net {

struct TvPagesConfig {
  std::string name = "Shooter's Edge TV";  // the node's name on the hub
  std::string source;                      // the game server whose match it shows, host:port
  double delay_s = 0;                      // the match held back, s of its own time
  int windows = 32;                        // our windows over UDP (browsers: no limit)
  uint16_t web_port = 0;                   // the browsers' TCP port (0: none)
  std::vector<ge::net::Address> masters;   // listed there as a TV node (none: unlisted)
  uint64_t seed = 1;                       // live: `tv_pages_seed`
};

// Never moved once opened: the host points at its own socket and its web end.
struct TvPages {
  ge::net::Transport port;
  ge::tv::TvHost host;
  ge::tv::TvWeb web;
};

// A seed off the clock, for a node on real sockets.
uint64_t tv_pages_seed();
// The node on `bind` (its record, our windows) and on the browsers' port on the same host. False
// with the reason when a port does not open.
bool tv_pages_open(TvPages& p, const ge::net::Address& bind, const TvPagesConfig& config,
                   std::string& error);
// The same on `p.port` the caller opened (the simulated network's in a test), with no browsers.
void tv_pages_start(TvPages& p, const TvPagesConfig& config);
// One frame: what is due goes out, the asks are answered, the masters told.
void tv_pages_update(TvPages& p, int64_t now_us);
// How many watch, in the status line's words ("2 on pages and in windows").
std::string tv_pages_status(const TvPages& p);
// The masters told it is gone, the ports closed.
void tv_pages_close(TvPages& p, int64_t now_us);

}  // namespace shooters_edge::net
