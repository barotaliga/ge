// A WATCHED MATCH ON A PAGE: the TV node a game's watcher broadcasts through when the hub wants the
// match in a browser (`setv --watch=<server> --web=<port>`). It is one node on the engine's TV wire
// (engine/tv/net_link.hpp), whatever game is on it: browsers join on its WebSocket port, our own
// windows (`se -tv`) on its UDP port, and it answers a status ask there with the game server whose
// match it shows, which is how a hub puts the match on that server's card. A game feeds it the
// match as its broadcast writes it (`tv_feed(pages.host.tv, bytes, now_ms)`).
//
// ge:summary The TV node that shows a watched server to browsers, for any game's watcher
// ge:keywords tv pages browser websocket web-port watch hub source status setv any-game tv_pages
// ge:keywords tv_notice_say tv_turned_away server-full not-let-in waiting
// ge:skill net replay
// ge:test tests/shooters_edge_q2_tv_face_test.cpp tests/shooters_edge_q3_tv_relay_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"
#include "tv/net_link.hpp"
#include "tv/node.hpp"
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

// WHAT VIEWERS WITH NO PICTURE YET ARE TOLD (`client/tv/tv_live.hpp`'s `tv_notice` shows it): a
// watcher that is not in the match shows nothing, and its viewers read why instead of waiting for a
// match they take for not begun.
struct TvNotice {
  std::string text;
  int64_t to = -1;  // how many watched when it was last sent (-1: not sent)
};
// Told to everyone there, and to each who comes later.
void tv_notice_say(TvNotice& n, std::string text);
// Sent down as the node's own line, again whenever the number of viewers changed; nothing once the
// node has a match to show. Each frame, before the node's update.
void tv_notice_send(TvNotice& n, ge::tv::Node& node);
// The words for a server that turned the watcher away with `said` (its own, line ends and all).
std::string tv_turned_away(std::string_view said);
inline constexpr const char* kTvJoining = "Joining the server";
inline constexpr const char* kTvNoAnswer = "The server does not answer. Trying again";

// Never moved once opened: the host points at its own socket and its web end.
struct TvPages {
  ge::net::Transport port;
  ge::tv::TvHost host;
  ge::tv::TvWeb web;
  TvNotice notice;  // for whoever waits; a game's watcher says it (`tv_notice_say`)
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
// The level shown, for the node's status answer: a header that went out ahead of the match names
// none, and a level changes under it.
void tv_node_map(ge::tv::Node& node, std::string_view map);
// How many watch, in the status line's words ("2 on pages and in windows").
std::string tv_pages_status(const TvPages& p);
// The masters told it is gone, the ports closed.
void tv_pages_close(TvPages& p, int64_t now_us);

}  // namespace shooters_edge::net
