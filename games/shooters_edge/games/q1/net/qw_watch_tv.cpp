// setv --watch: a server's spectator view broadcast live (qw_watch_tv.hpp).
//
// ge:summary setv --watch defined: the watcher feeding a TV host with WebSocket viewers, listed
// ge:keywords watch-tv setv live broadcast tv-node watcher retry
// ge:skill net replay
// ge:test tests/shooters_edge_qw_watch_tv_test.cpp
#include "shooters_edge/games/q1/net/qw_watch_tv.hpp"

#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include "net/node.hpp"
#include "net/packet.hpp"
#include "tv/node.hpp"

namespace shooters_edge::net {

namespace {

constexpr uint32_t kListedVersion = 1;

void say(WatchTv& w, std::string line) { w.log.push_back(std::move(line)); }

// Told to every viewer with no picture yet, and to each who comes later.
void tell(WatchTv& w, std::string notice) {
  if (notice == w.notice) return;
  w.notice = std::move(notice);
  w.notice_to = -1;
}

// "ultrav" from "maps/ultrav.bsp".
std::string map_name(const QwClientEnd& c) {
  if (c.models.size() < 2 || c.models[1].size() < 10) return "its map";
  return c.models[1].substr(5, c.models[1].size() - 9);
}

// The watcher sent to the server. Its recording's header opens the broadcast; a node whose viewers
// wait with that header already takes the same one again as read.
void join(WatchTv& w, int64_t now_us) {
  w.watcher = std::make_unique<QwWatcher>();
  ClientConfig cc;
  cc.name = w.config.watcher;
  cc.spectator_password = w.config.server_password;
  cc.fetch_looks = false;  // the viewers have their own
  cc.fetch_map_only = true;
  if (!w.web_refused) cc.map_repos = w.config.map_sources;
  cc.web.user_agent = "shooters-edge-tv";
  cc.read_file = [&w](const std::string& gamedir, const std::string& path) {
    return watch_map_file(w.maps, gamedir, path);
  };
  cc.seed = static_cast<int>(w.config.seed % 100000) + w.joins;
  cc.qport = static_cast<uint16_t>(1 + (w.config.seed + static_cast<uint64_t>(w.joins)) % 65000);
  watcher_start(*w.watcher, w.up, w.server, cc, {{"title", w.config.name}}, now_us);
  const std::span<const uint8_t> header = w.watcher->cast.fresh();
  if (!w.host.tv.have_header) ge::tv::tv_feed(w.host.tv, header, now_us / 1000);
  w.joins++;
  w.retry_at_us = -1;
}

// A new broadcast: a fresh node (its viewers let go: they join this one anew) and a watcher.
void begin(WatchTv& w, int64_t now_us) {
  for (size_t i = 0; i < w.host.net.peers.size(); ++i) {
    if (w.host.net.peers[i].state == gn::PeerState::connected)
      gn::node_disconnect(w.host.net, static_cast<int>(i), now_us);
  }
  if (w.has_web) {
    const gn::Address at = w.web.listener.local;
    ge::tv::tv_web_close(w.web);
    std::string error;
    w.has_web = ge::tv::tv_web_listen(w.web, at, error);
    if (!w.has_web) say(w, "the WebSocket viewers' port did not open again: " + error);
  }
  ge::tv::Config c;
  c.name = w.config.name;
  c.delay_ms = static_cast<int64_t>(w.config.delay_s * 1000);
  c.max_viewers = w.config.max_viewers;
  w.host.tv = ge::tv::Node{};
  w.host.tv.config = c;
  w.broadcasts++;
  tell(w, "Joining the server");
  join(w, now_us);
  say(w,
      "watching " + gn::to_string(w.server) + " (broadcast " + std::to_string(w.broadcasts) + ")");
}

// Why the watcher is not in the match, for a player; `was` its stage before it was let go.
std::string why_words(const QwClientEnd& c, ClientStage was) {
  if (c.map_refused && c.map_sum == 0)
    return "This server lets in only those who have its map " + map_name(c) +
           ", and no copy of it was found to show the match with";
  if (c.map_refused)
    return "This server plays a version of " + map_name(c) +
           " that was not found, so it does not let us in to show the match";
  if (!c.refused.empty()) return "The server did not let us in to show the match: " + c.refused;
  if (was == ClientStage::challenge || was == ClientStage::connect)
    return "The server does not answer";
  return "The connection to the server was lost";
}

// The watcher let go before it was in the match: its viewers told why, and when it tries again.
void turned_away(WatchTv& w, ClientStage was, int64_t now_us) {
  const QwClientEnd& c = w.watcher->client;
  double wait_s =
      std::min(w.config.retry_s * static_cast<double>(1 << std::min(w.failed, 4)), 60.0);
  const bool known =
      std::find(w.maps.refused.begin(), w.maps.refused.end(), c.map_sum) != w.maps.refused.end();
  if (c.map_refused && c.map_sum != 0 && !known) {
    // That copy is not the server's: the next one is tried as soon as the server takes a new join.
    w.maps.refused.push_back(c.map_sum);
    if (c.repo_took) w.web_refused = true;
    wait_s = w.config.retry_s;
  } else {
    w.failed++;
  }
  const std::string why = why_words(c, was);
  tell(w, why + ". Trying again");
  say(w, "not let into " + gn::to_string(w.server) + ": " + why + "; again in " +
             std::to_string(static_cast<int>(wait_s)) + " s");
  w.retry_at_us = now_us + static_cast<int64_t>(wait_s * 1e6);
}

// The watcher got in: a map it fetched is kept for its next joins.
void got_in(WatchTv& w) {
  const QwClientEnd& c = w.watcher->client;
  if (c.models.size() >= 2)
    if (const auto it = c.downloaded.find(c.models[1]); it != c.downloaded.end())
      watch_map_keep(w.maps, it->first, it->second);
  w.failed = 0;
  tell(w, "In the match");
  say(w, "in the match on " + gn::to_string(w.server));
}

// The notice sent down as the node's own line, again whenever the number of viewers changed.
void send_notice(WatchTv& w) {
  ge::tv::Node& n = w.host.tv;
  const int64_t viewers = ge::tv::tv_viewer_count(n);
  if (n.blocks_in > 0 || viewers == w.notice_to) return;
  if (viewers > 0) n.down.push_back({std::string(), w.notice});
  w.notice_to = viewers;
}

}  // namespace

bool watch_tv_open(WatchTv& w, const gn::Address& bind, const gn::Address& server,
                   const WatchTvConfig& config, std::string& error) {
  // The server is asked from every address of this machine: a node kept to this machine
  // (--bind=127.0.0.1, as a private hub starts its own) still watches a server elsewhere.
  gn::Address any;
  any.family = server.family;
  if (!gn::open_udp_transport(w.up, any, &error)) return false;
  if (!gn::open_udp_transport(w.down, bind, &error)) return false;
  if (config.web_port != 0) {
    gn::Address at = bind;
    at.port = config.web_port;
    if (!ge::tv::tv_web_listen(w.web, at, error)) return false;
    w.has_web = true;
  }
  watch_tv_start(w, server, config, 0);
  return true;
}

void watch_tv_start(WatchTv& w, const gn::Address& server, const WatchTvConfig& config,
                    int64_t now_us) {
  w.config = config;
  w.server = server;
  w.maps.folders = config.map_folders;
  ge::tv::tv_host_init(w.host, {}, w.down, config.max_viewers, config.seed);
  w.host.source = config.match_of.empty() ? gn::to_string(server) : config.match_of;
  w.host.public_protocol = gn::protocol_id("shooters_edge", 1);
  if (w.has_web) w.host.web = &w.web;
  if (!config.masters.empty())
    ge::tv::tv_host_list(w.host, config.masters, kListedVersion, config.seed + 1);
  begin(w, now_us);
}

void watch_tv_update(WatchTv& w, int64_t now_us) {
  if (w.retry_at_us >= 0 && now_us >= w.retry_at_us) {
    if (w.host.tv.blocks_in == 0)
      join(w, now_us);  // nothing was shown yet: its viewers wait on
    else
      begin(w, now_us);
  }
  if (w.watcher && w.retry_at_us < 0) {
    QwClientEnd& c = w.watcher->client;
    const ClientStage was = c.stage;
    const bool was_in = w.watcher->in_match;
    watcher_tick(*w.watcher, now_us);
    for (const std::string& line : std::exchange(c.repo_said, {})) say(w, line);
    if (w.watcher->in_match && !was_in) got_in(w);
    if (c.prespawn_held && !w.watcher->in_match) tell(w, "Fetching the map " + map_name(c));
    if (w.watcher->ended && !w.watcher->in_match) {
      turned_away(w, was, now_us);
    } else if (w.watcher->in_match) {
      const std::span<const uint8_t> fresh = w.watcher->cast.fresh();
      if (!fresh.empty() && !ge::tv::tv_feed(w.host.tv, fresh, now_us / 1000)) {
        say(w, "the broadcast stopped: " + w.host.tv.error);
        watcher_stop(*w.watcher);
      }
    }
    if (w.watcher->ended && w.watcher->in_match) {
      const std::string why = c.refused.empty() ? std::string(client_stage_name(was)) : c.refused;
      ge::tv::tv_end(w.host.tv);
      // The delay is run out first: whoever watches sees the match to where it stopped.
      const double wait_s = std::max(w.config.retry_s, w.config.delay_s + 1);
      say(w, "the watcher left " + gn::to_string(w.server) + " (" + why + "); again in " +
                 std::to_string(static_cast<int>(wait_s)) + " s");
      w.retry_at_us = now_us + static_cast<int64_t>(wait_s * 1e6);
    }
  }
  send_notice(w);
  ge::tv::tv_host_update(w.host, now_us);
}

std::string watch_tv_status(const WatchTv& w) {
  const ge::tv::Node& n = w.host.tv;
  std::string s = "tv: watching " + gn::to_string(w.server) + ", broadcast " +
                  std::to_string(w.broadcasts) +
                  (w.retry_at_us >= 0 ? " (waiting to join again)"
                   : n.blocks_in > 0  ? ""
                                      : " (joining)") +
                  ", viewers " + std::to_string(ge::tv::tv_viewer_count(n)) + ", sent " +
                  std::to_string(n.bytes_out / 1024) + " KiB";
  return s;
}

void watch_tv_close(WatchTv& w, int64_t now_us) {
  if (w.watcher && !w.watcher->ended) watcher_stop(*w.watcher);
  ge::tv::tv_host_unlist(w.host, now_us);
  if (w.has_web) ge::tv::tv_web_close(w.web);
  gn::close_transport(w.down);
  gn::close_transport(w.up);
}

}  // namespace shooters_edge::net
