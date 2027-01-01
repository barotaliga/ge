// A relay's stream on the engine's TV wire (qw_relay_web.hpp).
//
// ge:summary The relay's released records broadcast as a growing recording on our TV wire
// ge:keywords relay-web qtv broadcast tv-host websocket level
// ge:skill net replay
// ge:test tests/shooters_edge_qw_relay_web_test.cpp
#include "shooters_edge/games/q1/net/qw_relay_web.hpp"

#include <utility>

#include "net/node.hpp"
#include "net/packet.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_metadata.hpp"
#include "tv/node.hpp"

namespace shooters_edge::net {

namespace {

constexpr uint32_t kListedVersion = 1;

void say(RelayWeb& r, std::string line) { r.log.push_back(std::move(line)); }

// The broadcast before ended and its viewers let go; a new node begun for the level.
void begin(RelayWeb& r) {
  if (r.live) {
    r.cast.finish();
    ge::tv::tv_feed(r.host.tv, r.cast.fresh(), r.now_us / 1000);
    ge::tv::tv_end(r.host.tv);
  }
  for (size_t i = 0; i < r.host.net.peers.size(); ++i) {
    if (r.host.net.peers[i].state == gn::PeerState::connected)
      gn::node_disconnect(r.host.net, static_cast<int>(i), r.now_us);
  }
  ge::tv::Config c;
  c.name = r.config.name;
  c.max_viewers = r.config.max_viewers;
  r.host.tv = ge::tv::Node{};
  r.host.tv.config = c;
  r.cast.start(client::kQwRecordedGame, {{"title", r.config.name}});
  r.live = true;
  r.broadcasts++;
  say(r, "a level began: broadcast " + std::to_string(r.broadcasts));
}

}  // namespace

bool relay_web_open(RelayWeb& r, TvNode& tv, const gn::Address& bind, const RelayWebConfig& cfg,
                    std::string& error) {
  if (!gn::open_udp_transport(r.down, bind, &error)) return false;
  if (cfg.web_port != 0) {
    gn::Address at = bind;
    at.port = cfg.web_port;
    if (!ge::tv::tv_web_listen(r.web, at, error)) {
      gn::close_transport(r.down);
      return false;
    }
    r.has_web = true;
  }
  relay_web_start(r, tv, cfg);
  return true;
}

void relay_web_start(RelayWeb& r, TvNode& tv, const RelayWebConfig& cfg) {
  r.config = cfg;
  ge::tv::tv_host_init(r.host, {}, r.down, cfg.max_viewers, cfg.seed);
  r.host.source = cfg.match_of;
  r.host.every_view = true;  // a stream port sends every player
  r.host.public_protocol = gn::protocol_id("shooters_edge", 1);
  if (r.has_web) r.host.web = &r.web;
  if (!cfg.masters.empty()) ge::tv::tv_host_list(r.host, cfg.masters, kListedVersion, cfg.seed + 1);
  tv.on_release = [&r](std::span<const uint8_t> record, bool level) {
    relay_web_record(r, record, level);
  };
}

void relay_web_record(RelayWeb& r, std::span<const uint8_t> record, bool level) {
  if (level) begin(r);
  if (r.live) r.cast.append(record);
}

void relay_web_update(RelayWeb& r, int64_t now_us) {
  r.now_us = now_us;
  if (r.live) {
    r.cast.clock(now_us / 1000);
    const std::span<const uint8_t> fresh = r.cast.fresh();
    if (!fresh.empty() && !ge::tv::tv_feed(r.host.tv, fresh, now_us / 1000)) {
      say(r, "the broadcast stopped: " + r.host.tv.error);
      r.live = false;
    }
  }
  ge::tv::tv_host_update(r.host, now_us);
}

std::string relay_web_status(const RelayWeb& r) {
  return "web tv: broadcast " + std::to_string(r.broadcasts) + (r.live ? "" : " (no level yet)") +
         ", viewers " + std::to_string(ge::tv::tv_viewer_count(r.host.tv)) + ", sent " +
         std::to_string(r.host.tv.bytes_out / 1024) + " KiB";
}

void relay_web_close(RelayWeb& r) {
  ge::tv::tv_host_unlist(r.host, r.now_us);
  if (r.has_web) ge::tv::tv_web_close(r.web);
  gn::close_transport(r.down);
}

}  // namespace shooters_edge::net
