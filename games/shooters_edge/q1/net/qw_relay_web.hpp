// A RELAY'S STREAM ON THE ENGINE'S TV WIRE (docs/hub.md § Watching in a browser, ANOTHER RELAY'S
// BROADCAST): `setv --server=<host:stream port> --stream=<id> --web=<tcp port>`. The node's
// QuakeWorld face (qw_tv.hpp) takes the match from a server's stream port or, with `--stream`, one
// stream of a relay of the community's; each record it releases goes onto a growing multiview
// recording broadcast as a replay file a block a second (client/recording_tv.hpp) to a TV host
// (engine/tv/net_link.hpp's `TvHost`) on the same port over UDP, so game windows (`se -tv`) and
// browsers (`--web`, the hub's Watch page) watch it as they watch our own matches. Its record names
// the server whose match it is (`source`, from `--match-of`), so a hub lays the broadcast on that
// server's card.
//
// EACH LEVEL IS ONE BROADCAST: a recording opens with its level's start, so the first released
// record of a level ends the broadcast before (its viewers let go to join again) and begins a new
// one; records before the first level are not broadcast.
//
//   relay_web_open(r, tv, bind, cfg, error)   hooks the QuakeWorld face's releases
//   every frame, after tv_update: relay_web_update(r, now_us)      at the end: relay_web_close(r)
//
// ge:summary A relay's stream (ours or another's) broadcast on our TV wire and to browsers
// ge:keywords relay-web qtv stream relay setv tv-host websocket browser hub watch multiview
// ge:keywords relay_web_open relay_web_update match-of
// ge:skill net replay
// ge:test tests/shooters_edge_qw_relay_web_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/client/recording_tv.hpp"
#include "shooters_edge/q1/net/qw_tv.hpp"
#include "tv/net_link.hpp"
#include "tv/websocket.hpp"

namespace shooters_edge::net {

struct RelayWebConfig {
  std::string name = "Shooter's Edge TV";  // the node's name on the hub and in its viewers' chat
  std::string match_of;                    // the server whose match it is (its record's `source`)
  uint16_t web_port = 0;                   // the WebSocket viewers' TCP port (0: none)
  int max_viewers = 32;                    // game windows over UDP
  std::vector<gn::Address> masters;        // listed there as a TV node (none: unlisted)
  uint64_t seed = 1;
};

struct RelayWeb {
  RelayWebConfig config;
  gn::Transport down;  // game windows, status asks, the masters
  ge::tv::TvHost host;
  ge::tv::TvWeb web;
  bool has_web = false;
  client::RecordingBroadcast cast;
  bool live = false;   // a level's broadcast is on
  int broadcasts = 0;  // begun, counting the first
  int64_t now_us = 0;
  std::vector<std::string> log;  // what happened, in the operator's words, oldest first
};

// The TV host bound at `bind` over UDP (and the WebSocket's port on the same host), fed by `tv`'s
// releases from now on. False with the reason when a socket does not open.
bool relay_web_open(RelayWeb& r, TvNode& tv, const gn::Address& bind, const RelayWebConfig& cfg,
                    std::string& error);
// The same on `r.down` (and `r.web` when `r.has_web`) the caller opened: the simulated network's
// in a test.
void relay_web_start(RelayWeb& r, TvNode& tv, const RelayWebConfig& cfg);
// One released record (the hook's body: tests call it directly).
void relay_web_record(RelayWeb& r, std::span<const uint8_t> record, bool level);
// The second's block closed, the new bytes fed to the host, the host stepped.
void relay_web_update(RelayWeb& r, int64_t now_us);
std::string relay_web_status(const RelayWeb& r);
void relay_web_close(RelayWeb& r);

}  // namespace shooters_edge::net
