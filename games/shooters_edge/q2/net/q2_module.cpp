// Quake II's row of the game modules' network table (net/net_module.hpp): its own protocol's
// server game (q2_game.hpp), which the dedicated server runs on `fs_basegame q2`, and its TV node,
// which `setv +set fs_basegame q2` opens: a relay that watches one server (q2_tv_relay.hpp) or a
// recording played round and round (q2_tv_demo.hpp), each serving Quake II's clients on port
// 27911 unless told another.
//
// ge:summary Quake II's row of the network module table: its server game and its TV node
// ge:keywords net-module q2 module-row server-game fs_basegame q2-tv tv-relay tv-demo setv
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "net/transport.hpp"
#include "shooters_edge/net/client_stage.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/q2/net/q2_game.hpp"
#include "shooters_edge/q2/net/q2_tv_demo.hpp"
#include "shooters_edge/q2/net/q2_tv_relay.hpp"

namespace shooters_edge::net {

namespace {

constexpr int kTvPort = 27911;

struct Q2TvNode {
  gn::Transport watcher, face;
  Q2TvRelay relay;
  Q2TvFace demo_face;  // a recording's: the face fed from it, no watcher
  Q2TvDemo demo;
  bool playing = false;  // a recording rather than a server
  size_t relay_log = 0, face_log = 0;
};

void tv_update(void* node, int64_t now_us, std::vector<std::string>& log) {
  Q2TvNode& n = *static_cast<Q2TvNode*>(node);
  if (n.playing) {
    q2_tv_demo_update(n.demo, n.demo_face, now_us);
    q2_tv_frame(n.demo_face, now_us);
    for (; n.face_log < n.demo_face.log.size(); n.face_log++)
      log.push_back(n.demo_face.log[n.face_log]);
    return;
  }
  q2_tv_relay_update(n.relay, now_us);
  for (; n.relay_log < n.relay.log.size(); n.relay_log++) log.push_back(n.relay.log[n.relay_log]);
  for (; n.face_log < n.relay.face.log.size(); n.face_log++)
    log.push_back(n.relay.face.log[n.face_log]);
}

std::string tv_status(const void* node) {
  const Q2TvNode& n = *static_cast<const Q2TvNode*>(node);
  if (n.playing)
    return "Quake II tv: recording frames " + std::to_string(n.demo.frames) + ", rounds " +
           std::to_string(n.demo.rounds) + (n.demo.ended ? " (ended)" : "") + ", viewers " +
           std::to_string(q2_tv_viewers(n.demo_face)) + ". ";
  return "Quake II tv: watcher " + std::string(client_stage_name(n.relay.watcher.stage)) +
         ", frames " + std::to_string(n.relay.watcher.frames) + ", served blocks " +
         std::to_string(n.relay.face.blocks) + ", whole frames " +
         std::to_string(n.relay.face.whole_frames) + ", viewers " +
         std::to_string(q2_tv_viewers(n.relay.face)) + ". ";
}

void tv_close(void* node) {
  auto* n = static_cast<Q2TvNode*>(node);
  if (n->playing)
    q2_tv_stop(n->demo_face);
  else
    q2_tv_relay_close(n->relay);
  delete n;
}

bool tv_open(const TvOpen& o, ModuleTv& out, std::string& said, std::string& error,
             std::string& next) {
  auto n = std::make_unique<Q2TvNode>();
  gn::Address bind = o.bind;
  if (bind.port == 0) bind.port = kTvPort;
  const std::string name = o.name.empty() ? "Shooter's Edge TV" : o.name;
  if (!o.demo.empty()) {
    if (!q2_tv_demo_open(n->demo, o.demo_bytes, true, error)) {
      error = o.demo + ": " + error;
      next = "name a recording of Quake II (.dm2)";
      return false;
    }
  } else if (!o.has_server) {
    error = "a Quake II TV watches one server or plays one recording";
    next = "--server=<host:port> or --demo=<file.dm2>";
    return false;
  }
  if (!gn::open_udp_transport(n->face, bind, &error)) {
    error = "the TV's socket did not open on " + gn::to_string(bind) + ": " + error;
    next = "pick a free --port";
    return false;
  }
  if (!o.demo.empty()) {
    Q2TvConfig fc;
    fc.name = name;
    fc.password = o.password;
    q2_tv_start(n->demo_face, n->face, fc);
    n->playing = true;
    said = "Quake II tv on " + gn::to_string(bind) + ", playing " + o.demo + " round and round";
  } else {
    if (!gn::open_udp_transport(n->watcher, gn::ipv4(0, 0, 0, 0, 0), nullptr)) {
      error = "the watcher's socket did not open";
      next = "check the machine's sockets";
      return false;
    }
    Q2TvRelayConfig rc;
    rc.face.name = name;
    rc.face.password = o.password;
    rc.server_password = o.server_password;
    rc.delay_s = o.delay_s;
    q2_tv_relay_open(n->relay, n->watcher, n->face, o.server, rc, 0);
    char behind[32];
    std::snprintf(behind, sizeof(behind), "%.0f", o.delay_s);
    said = "Quake II tv on " + gn::to_string(bind) + ", watching " + gn::to_string(o.server) +
           ", " + behind + " s behind";
  }
  out.node = n.release();
  out.update = &tv_update;
  out.status = &tv_status;
  out.close = &tv_close;
  return true;
}

}  // namespace

extern const NetModule q2_net_module;
const NetModule q2_net_module{"q2", "Quake II", &q2_game, kTvPort, &tv_open};

}  // namespace shooters_edge::net
