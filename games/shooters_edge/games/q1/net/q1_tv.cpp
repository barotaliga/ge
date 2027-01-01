// Quake's TV node and forward face for its network row (q1_tv.hpp).
//
// ge:summary Quake's TV node and forward face as its network row opens them for setv and sefwd
// ge:keywords q1-tv tv-open setv watch demo relay netgame-face forward-face module-forward
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/games/q1/net/q1_tv.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "hops/forward/forward.hpp"
#include "net/master.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/q1/net/q1_tv_netgame.hpp"
#include "shooters_edge/games/q1/net/qw_forward.hpp"
#include "shooters_edge/games/q1/net/qw_relay_web.hpp"
#include "shooters_edge/games/q1/net/qw_tv.hpp"
#include "shooters_edge/games/q1/net/qw_tv_recording.hpp"
#include "shooters_edge/games/q1/net/qw_tv_udp.hpp"
#include "shooters_edge/games/q1/net/qw_watch_tv.hpp"

namespace shooters_edge::net {

namespace {

constexpr uint16_t kTvPort = 27900;  // the TV node's face when none is given

enum class Kind : uint8_t { relay, watch, recording };

struct Q1Tv {
  Kind kind = Kind::relay;
  TvNode tv;                      // --server: a stream port relayed
  std::unique_ptr<RelayWeb> web;  // ... and on our TV wire to windows and browsers (--web)
  size_t web_log_at = 0;
  WatchTv watch;       // --watch: a spectator's view broadcast live
  gn::Transport face;  // --demo: the face for QuakeWorld clients
  QwTvUdp demo_face;
  UdpTvRecording demo;
  UdpTvMultiview mv;  // a multiview recording: every player's view on request
  bool multiview = false;
  gn::Transport nq_face;  // --demo: the netgame face for single-player clients
  NetgameTv nq;
  bool has_nq = false;
  size_t log_at = 0;
  int64_t now_us = 0;  // the last step's time, for a close that reports it
};

uint64_t clock_seed() {
  return static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
}

void tv_update(void* node, int64_t now_us, std::vector<std::string>& log) {
  Q1Tv& n = *static_cast<Q1Tv*>(node);
  n.now_us = now_us;
  const std::vector<std::string>* lines = nullptr;
  switch (n.kind) {
    case Kind::relay:
      tv_update(n.tv, static_cast<double>(now_us) / 1e6);
      if (n.web) {
        relay_web_update(*n.web, now_us);
        for (; n.web_log_at < n.web->log.size(); n.web_log_at++)
          log.push_back(n.web->log[n.web_log_at]);
      }
      lines = &n.tv.log;
      break;
    case Kind::watch:
      watch_tv_update(n.watch, now_us);
      lines = &n.watch.log;
      break;
    case Kind::recording:
      if (n.multiview)
        udp_tv_multiview_update(n.mv, n.demo_face, now_us);
      else
        udp_tv_recording_update(n.demo, n.demo_face, now_us);
      udp_tv_frame(n.demo_face, now_us);
      lines = &n.demo_face.log;
      if (n.has_nq) udp_tv_netgame_frame(n.nq, now_us);
      break;
  }
  for (; n.log_at < lines->size(); n.log_at++) log.push_back((*lines)[n.log_at]);
}

std::string tv_status(const void* node) {
  const Q1Tv& n = *static_cast<const Q1Tv*>(node);
  std::string s;
  if (n.kind == Kind::relay)
    s += "tv: viewers " + std::to_string(tv_watching(n.tv)) + ", records " +
         std::to_string(n.tv.counts.records) + ", released " +
         std::to_string(n.tv.counts.released) + ". ";
  if (n.kind == Kind::relay && n.web) s += relay_web_status(*n.web) + ". ";
  if (n.kind == Kind::watch) s += watch_tv_status(n.watch) + ". ";
  if (n.kind == Kind::recording && n.multiview) {
    int views = 0;
    for (const auto& v : n.mv.views) views += v.on ? 1 : 0;
    s += "tv: multiview recording, views converting " + std::to_string(views) + ", started " +
         std::to_string(n.mv.started) + ", let go " + std::to_string(n.mv.let_go) + ", rounds " +
         std::to_string(n.mv.rounds) + (n.mv.ended ? " (ended)" : "") +
         (n.mv.autotrack ? ", following slot " + std::to_string(n.mv.tracked) + " (cuts " +
                               std::to_string(n.mv.cuts) + ")"
                         : "") +
         ", viewers " + std::to_string(udp_tv_viewers(n.demo_face)) + ". ";
  } else if (n.kind == Kind::recording) {
    s += "tv: recording packets " + std::to_string(n.demo.packets) + ", rounds " +
         std::to_string(n.demo.rounds) + (n.demo.ended ? " (ended)" : "") + ", viewers " +
         std::to_string(udp_tv_viewers(n.demo_face)) + ". ";
  }
  if (n.has_nq)
    s += "netgame tv: frames " + std::to_string(n.nq.frames) + ", rounds " +
         std::to_string(n.nq.rounds) + ", viewers " + std::to_string(udp_tv_netgame_viewers(n.nq)) +
         udp_tv_netgame_following(n.nq) + ". ";
  return s;
}

void tv_close(void* node) {
  auto* n = static_cast<Q1Tv*>(node);
  if (n->kind == Kind::relay) tv_close(n->tv);
  if (n->web) relay_web_close(*n->web);
  if (n->kind == Kind::watch) watch_tv_close(n->watch, n->now_us);
  if (n->kind == Kind::recording) udp_tv_stop(n->demo_face);
  if (n->has_nq) udp_tv_netgame_stop(n->nq, n->now_us);
  delete n;
}

// --demo: the recording to QuakeWorld clients, and as a netgame to single-player clients.
bool open_recording(Q1Tv& n, const TvOpen& o, gn::Address bind, std::string& said,
                    std::string& error, std::string& next) {
  if (o.demo_bytes.empty()) {
    error = "the recording " + o.demo + " did not open";
    next = "name a client recording that exists";
    return false;
  }
  std::vector<uint8_t> bytes = o.demo_bytes;
  std::string why;
  const client::AutotrackSettings track = tv_autotrack_settings();
  n.multiview = udp_tv_multiview_open(n.mv, bytes, 8, true, why, o.autotrack ? &track : nullptr);
  if (!n.multiview && !udp_tv_recording_open(n.demo, std::move(bytes), true, error)) {
    error = o.demo + ": " + error;
    next = "name a client recording, a single-player recording or a multiview recording";
    return false;
  }
  if (!gn::open_udp_transport(n.face, bind, &error)) {
    error = "the TV's socket did not open on " + gn::to_string(bind) + ": " + error;
    next = "pick a free --port";
    return false;
  }
  UdpTvConfig fc;
  fc.name = o.name.empty() ? "Shooter's Edge TV" : o.name;
  fc.password = o.password;
  udp_tv_start(n.demo_face, n.face, fc, n.multiview ? 8 : 1);
  n.demo_face.views_on_request = n.multiview;
  n.kind = Kind::recording;
  said = "tv on " + gn::to_string(bind) + ", playing " + o.demo +
         " round and round to QuakeWorld clients";
  if (o.netgame_bind.port == 0) return true;
  std::string nq_error;
  if (!udp_tv_netgame_open(n.nq, o.demo_bytes, true, nq_error)) {
    said += "\nno netgame for single-player clients: " + nq_error;
  } else if (!gn::open_udp_transport(n.nq_face, o.netgame_bind, &nq_error)) {
    said += "\nno netgame for single-player clients: the socket did not open on " +
            gn::to_string(o.netgame_bind) + ": " + nq_error +
            " (pick a free --netgame-port, or 0 for none)";
  } else {
    NetgameTvConfig nc;
    nc.name = fc.name;
    nc.convert_in_background = true;  // a new view never holds up the play
    udp_tv_netgame_start(n.nq, n.nq_face, nc);
    n.has_nq = true;
    said += "\nnetgame on " + gn::to_string(o.netgame_bind) +
            " for single-player clients: connect \"<host>:" + std::to_string(o.netgame_bind.port) +
            "\"";
  }
  return true;
}

}  // namespace

bool q1_tv_open(const TvOpen& o, ModuleTv& out, std::string& said, std::string& error,
                std::string& next) {
  auto n = std::make_unique<Q1Tv>();
  gn::Address bind = o.bind;
  if (bind.port == 0) bind.port = kTvPort;
  std::vector<gn::Address> masters = o.masters;
  for (gn::Address& m : masters)
    if (m.port == 0) m.port = gn::kMasterPort;
  if (o.has_watch) {
    WatchTvConfig wc;
    if (!o.name.empty()) wc.name = o.name;
    wc.match_of = o.match_of;
    wc.server_password = o.server_password;
    wc.delay_s = tv_delay(o.delay_s, false);  // a spectator on a live server
    wc.web_port = static_cast<uint16_t>(o.web_port);
    wc.masters = masters;
    wc.map_folders = o.map_folders;
    wc.map_sources = o.map_sources;
    wc.seed = clock_seed();
    if (!watch_tv_open(n->watch, bind, o.watch, wc, error)) {
      error = "the TV node did not open on " + gn::to_string(bind) + ": " + error;
      next = "pick a free --port (and --web)";
      return false;
    }
    n->kind = Kind::watch;
    said = "tv on " + gn::to_string(bind) + ", watching " + gn::to_string(o.watch) + ", " +
           ge::core::num::to_fixed(wc.delay_s, 0) + " s behind" +
           (o.web_port > 0 ? ", browsers on tcp " + std::to_string(o.web_port) : "") +
           (masters.empty() ? "" : ", listed at the masters");
  } else if (!o.demo.empty()) {
    if (!open_recording(*n, o, bind, said, error, next)) return false;
  } else {
    if (!o.has_server) {
      error = "a TV node relays one server's stream port";
      next = "--server=<host:port>";
      return false;
    }
    TvConfig tc;
    tc.name = o.name.empty() ? "tv" : o.name;
    tc.server_password = o.server_password;
    tc.password = o.password;
    // A server's stream port is live; a stream picked by its id is a relay's, held back already.
    tc.delay_s = tv_delay(o.delay_s, !o.stream.empty());
    tc.source = o.stream;
    if (!tv_open(n->tv, bind, o.server, tc, error)) {
      error = "the TV node did not open on " + gn::to_string(bind) + ": " + error;
      next = "pick a free --port";
      return false;
    }
    n->kind = Kind::relay;
    said = "tv on " + gn::to_string(n->tv.listener.local) + ", relaying " +
           (o.stream.empty() ? "" : "stream " + o.stream + " of ") + gn::to_string(o.server) +
           ", " + ge::core::num::to_fixed(tc.delay_s, 0) + " s behind" +
           (o.stream.empty() ? "" : " it");
    if (o.web_port > 0) {
      RelayWebConfig wc;
      if (!o.name.empty()) wc.name = o.name;
      wc.match_of = o.match_of;
      wc.web_port = static_cast<uint16_t>(o.web_port);
      wc.masters = masters;
      wc.seed = clock_seed();
      n->web = std::make_unique<RelayWeb>();
      if (!relay_web_open(*n->web, n->tv, n->tv.listener.local, wc, error)) {
        tv_close(n->tv);
        error = "the TV node's broadcast did not open on " + gn::to_string(n->tv.listener.local) +
                ": " + error;
        next = "pick a free --port (and --web)";
        return false;
      }
      said += ", on our TV wire too, browsers on tcp " + std::to_string(o.web_port) +
              (o.match_of.empty() ? "" : ", the match of " + o.match_of) +
              (masters.empty() ? "" : ", listed at the masters");
    }
  }
  out.node = n.release();
  out.update = &tv_update;
  out.status = &tv_status;
  out.close = &tv_close;
  return true;
}

void* q1_face_new() { return new QwFace(); }
void q1_face_attach(ge::forward::Forward& f, void* face) {
  qw_forward_attach(f, *static_cast<QwFace*>(face));
}
void q1_face_free(void* face) { delete static_cast<QwFace*>(face); }
std::string q1_face_counts(const void* face) {
  const QwFace& q = *static_cast<const QwFace*>(face);
  return "accepted " + std::to_string(q.counts.accepted) + ", refused " +
         std::to_string(q.counts.refused);
}

}  // namespace shooters_edge::net
