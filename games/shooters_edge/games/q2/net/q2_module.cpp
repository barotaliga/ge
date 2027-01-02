// Quake II's row of the game modules' network table (net/net_module.hpp): its own protocol's
// server game (q2_game.hpp), which the dedicated server runs on `fs_basegame q2`; the window
// joined to its servers (q2_remote.hpp: the start, the step, the user info, `download`,
// `pingservers`, the prediction's world); and its TV node,
// which `setv +set fs_basegame q2` opens: a relay that watches one server (q2_tv_relay.hpp) or a
// recording played round and round (q2_tv_demo.hpp), each serving Quake II's clients on port
// 27911 unless told another; with `--web` the watched server is shown to browsers instead
// (net/tv_pages.hpp).
//
// ge:summary Quake II's row of the network module table: its server game, the window's join
// ge:summary of its servers, and its TV node
// ge:keywords net-module q2 module-row server-game fs_basegame q2-tv tv-relay tv-demo setv
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "net/local_pipe.hpp"
#include "net/transport.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/games/q2/client/q2_record.hpp"
#include "shooters_edge/games/q2/defs/q2_hub_maps.hpp"
#include "shooters_edge/games/q2/defs/q2_masters.hpp"
#include "shooters_edge/games/q2/net/q2_browse.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/games/q2/net/q2_tv_demo.hpp"
#include "shooters_edge/games/q2/net/q2_tv_relay.hpp"
#include "shooters_edge/net/client_stage.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

constexpr int kTvPort = 27911;

struct Q2TvNode {
  gn::Transport watcher, face;
  TvPages pages;  // browsers' (`--web`), in the face's place
  Q2TvRelay relay;
  int64_t now_us = 0;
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
  n.now_us = now_us;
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
  const std::string watcher = "Quake II tv: watcher " +
                              std::string(client_stage_name(n.relay.watcher.stage)) + ", frames " +
                              std::to_string(n.relay.watcher.frames);
  if (n.relay.pages != nullptr) return watcher + ", " + tv_pages_status(n.pages) + ". ";
  return watcher + ", served blocks " + std::to_string(n.relay.face.blocks) + ", whole frames " +
         std::to_string(n.relay.face.whole_frames) + ", viewers " +
         std::to_string(q2_tv_viewers(n.relay.face)) + ". ";
}

void tv_close(void* node) {
  auto* n = static_cast<Q2TvNode*>(node);
  if (n->playing)
    q2_tv_stop(n->demo_face);
  else
    q2_tv_relay_close(n->relay);
  if (n->relay.pages != nullptr) tv_pages_close(n->pages, n->now_us);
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
  } else if (!o.has_server && !o.has_watch) {
    error = "a Quake II TV watches one server or plays one recording";
    next = "--server=<host:port> or --demo=<file.dm2>";
    return false;
  }
  // Quake II has no stream port: a server named either way is watched as a spectator.
  gn::Address server = o.has_watch ? o.watch : o.server;
  if (server.port == 0) server.port = kPortQ2;
  // For pages the port is our TV's own, where a hub asks what the node shows; Quake II's clients
  // have the face when no page is asked for.
  const bool to_pages = o.web_port > 0 && o.demo.empty();
  if (to_pages) {
    TvPagesConfig pc;
    pc.name = name;
    pc.source = !o.match_of.empty() ? o.match_of : gn::to_string(server);
    pc.delay_s = tv_delay(o.delay_s, false);
    pc.web_port = static_cast<uint16_t>(o.web_port);
    pc.masters = o.masters;
    pc.seed = tv_pages_seed();
    if (!tv_pages_open(n->pages, bind, pc, error)) {
      error = "the TV node did not open on " + gn::to_string(bind) + ": " + error;
      next = "pick a free --port (and --web)";
      return false;
    }
  } else if (!gn::open_udp_transport(n->face, bind, &error)) {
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
      if (to_pages) tv_pages_close(n->pages, 0);
      error = "the watcher's socket did not open";
      next = "check the machine's sockets";
      return false;
    }
    Q2TvRelayConfig rc;
    rc.face.name = name;
    rc.face.password = o.password;
    rc.server_password = o.server_password;
    rc.delay_s = tv_delay(o.delay_s, false);  // a spectator on a live server
    rc.first_qport = start_qport(gn::local_process_id(),
                                 std::chrono::system_clock::now().time_since_epoch().count());
    if (to_pages)
      q2_tv_relay_open_pages(n->relay, n->watcher, n->pages, server, rc, 0);
    else
      q2_tv_relay_open(n->relay, n->watcher, n->face, server, rc, 0);
    char behind[32];
    std::snprintf(behind, sizeof(behind), "%.0f", rc.delay_s);
    said = "Quake II tv on " + gn::to_string(bind) + ", watching " + gn::to_string(server) + ", " +
           behind + " s behind";
    if (to_pages)
      said += ", browsers on tcp " + std::to_string(o.web_port) +
              (o.masters.empty() ? "" : ", listed at the masters");
  }
  out.node = n.release();
  out.update = &tv_update;
  out.status = &tv_status;
  out.close = &tv_close;
  return true;
}

// THE WINDOW JOINED TO ITS SERVERS (q2_remote.hpp).

void* on_new() { return new Q2Remote(); }
void on_free(void* state) { delete static_cast<Q2Remote*>(state); }

void on_stop(Remote& r) {
  Q2Remote& q = q2_remote(r);
  if (!q.end) return;
  q2_client_stop(*q.end);  // its goodbye, sent at once
  q.end.reset();
}

JoinedEnd* on_end(Remote& r) { return q2_remote(r).end.get(); }

void on_command(Remote& r, const std::string& line) {
  if (Q2ClientEnd* c = q2_remote(r).end.get()) q2_client_command(*c, line);
}

std::string on_foot(const Remote& r, double& progress) {
  const Q2ClientEnd* c = q2_remote(r).end.get();
  if (c == nullptr || c->stage == ClientStage::active || c->stage == ClientStage::dropped)
    return {};
  if (std::string web = remote_coming_by_web(c->http, progress); !web.empty()) return web;
  if (!c->fetching.empty()) return remote_coming(c->fetching, c->fetched_percent, progress);
  if (c->stage != ClientStage::signon) return {};
  const std::string& map = r.demo.state.map;
  return map.empty() ? "Loading..." : "Loading " + map + "...";
}

bool on_fetching(const Remote& r, client::JoinShown& shown) {
  const Q2ClientEnd* c = q2_remote(r).end.get();
  if (c == nullptr || c->stage == ClientStage::active || c->stage == ClientStage::dropped)
    return false;
  if (ge::classic::content::WebProgress web; ge::classic::content::web_progress(c->http, web)) {
    remote_fetching_web(web, shown);
    return true;
  }
  if (c->fetching.empty()) return false;
  shown.file = c->fetching;
  shown.got = static_cast<int64_t>(c->fetched_bytes.size());
  shown.held = static_cast<int64_t>(c->fetched_from);
  shown.size = remote_size_by_share(shown.got, c->fetched_percent);
  return true;
}

bool on_live_mic(const Remote& r) {
  const Q2ClientEnd* c = q2_remote(r).end.get();
  return c != nullptr && c->cfg.live_mic && c->voice_on;
}

bool on_spectator(const Remote& r) {
  const Q2ClientEnd* c = q2_remote(r).end.get();
  return c != nullptr && c->cfg.spectator;
}

// Name, skin, hand, fov, msg, gender, rate and password, sent whole again when any moved.
void on_user_info(Remote& r) {
  Q2ClientEnd* c = q2_remote(r).end.get();
  if (c == nullptr || !r.setting) return;
  Q2ClientConfig& q = c->cfg;
  if (const std::string f = r.setting("cl_footsteps"); !f.empty()) {  // told on protocol 36
    q.no_footsteps = std::atoi(f.c_str()) == 0;
    q2_client_settings(*c);
  }
  if (q2_user_info_moved(q, r.setting)) q2_client_userinfo(*c);
}

double steady_now_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void on_commands(ge::console::Console& con, Remote& r) {
  add_q2_download_command(con, r);                                // download <file>
  add_pingservers_command(con, q2_remote(r).ping, steady_now_s);  // pingservers
  add_passive_command(con, q2_remote(r).passive);                 // passive
}

std::string on_frame(Remote& r, double wall_s, std::vector<std::string>& said) {
  Q2Remote& q = q2_remote(r);
  pingservers_step(q.ping, wall_s, r.now_us, said);          // `pingservers`' answers
  return passive_step(q.passive, r.active, r.now_us, said);  // `passive`
}

void on_status(const Remote& r, std::vector<std::string>& lines) {
  const Q2Remote& s = q2_remote(r);
  if (!s.end) return;
  const Q2ClientEnd& q = *s.end;
  lines.push_back("  in " + std::to_string(q.datagrams_in) + " packets, " +
                  std::to_string(q.bytes_in) + " bytes; out " + std::to_string(q.bytes_out) +
                  " bytes; " + std::to_string(q.frames) + " frames; " + std::to_string(r.lerped) +
                  " things drawn between frames");
  lines.push_back(s.ahead.predicted
                      ? "  predicting " + std::to_string(s.ahead.replayed) +
                            " moves ahead of the server"
                      : (!r.predict ? "  not predicting (cl_predict 0)"
                                    : "  not predicting yet (no level loaded or not playing)"));
}

void on_teleporters(Remote& r, const ge::bsp::Map* level) {
  Q2Predict& ahead = q2_remote(r).ahead;
  ahead.tele =
      level != nullptr && level->family == ge::bsp::Family::v38 ? r.tele : sh::TeleTables{};
  ahead.guess = {};
}

void on_world(Remote& r, const ge::bsp::Map* brushes) {
  q2_predict_map(q2_remote(r).ahead, brushes);
}

std::vector<uint8_t> record_tail() { return {0xff, 0xff, 0xff, 0xff}; }  // a block of length -1

std::string record_stopped(const std::string&, int64_t bytes) {
  return "Stopped demo (" + client::q2_demo_size(bytes) + ").";
}

void on_bindings(Remote& r, client::GameBindings& b) {
  Q2Remote& q = q2_remote(r);
  b.crouch = &q.ahead.crouch;
  b.show_misses = &q.ahead.show_misses;
  b.shownet = &q.shownet;
  b.showpackets = &q.showpackets;
  b.moves = &q.maxfps;
}

// The window's listen server: Quake II's matches on Quake II's own server and protocol.
void listen(client::ListenOptions& out) {
  out = client::ListenOptions{};
  out.game = &q2_game();
}

}  // namespace

extern const NetModule q2_net_module;
const NetModule q2_net_module{
    .id = "q2",
    .name = "Quake II",
    .server_game = &q2_game,
    .scale = &q2_scale,
    .tv_port = kTvPort,
    .tv_open = &tv_open,
    .tv_watch_web = true,
    .port = kPortQ2,
    .rcon_unjoined = "You must be connected, or set rcon_address, to send rcon commands.",
    .connect_second =
        "The second argument to connect is ignored. Set the protocol with "
        "cl_protocol.",
    .record_ext = "dm2",
    .base_folder = "baseq2",
    .ladder = "baseq2",  // the seats its servers offer (q2_login.hpp's `game`)
    .record_tail = &record_tail,
    .record_stopped = &record_stopped,
    .login_by_message = true,
    .stuffed_local = true,
    .proxy_chain = false,
    .rulesets = &ge::classic::q2_rulesets,
    .remote_new = &on_new,
    .remote_free = &on_free,
    .remote_start = &q2_remote_start,
    .remote_step = &q2_remote_step,
    .remote_stop = &on_stop,
    .remote_end = &on_end,
    .remote_command = &on_command,
    .remote_foot = &on_foot,
    .remote_live_mic = &on_live_mic,
    .remote_spectator = &on_spectator,
    .remote_user_info = &on_user_info,
    .weapon_command = &q2_weapon_command,
    .remote_commands = &on_commands,
    .remote_settings = &q2_remote_settings,
    .remote_frame = &on_frame,
    .remote_status = &on_status,
    .remote_teleporters = &on_teleporters,
    .remote_world = &on_world,
    .asks = {.query = &q2_query,
             .lan_first = kQ2LanFirstPort,
             .lan_last = kQ2LanLastPort,
             .master_port = kQ2MasterPort,
             .rcon = &pack_rcon,
             .read_rcon = &read_print_packet,
             .watchable = [](const ge::net::ServerInfo& s) { return s.max_spectators > 0; },
             .shipped = q2::kShippedMasters},
    .popular_maps = q2::kPopularMaps,
    .built_in_maps = q2::kBuiltInMaps,
    .remote_bindings = &on_bindings,
    .remote_fetching = &on_fetching,
    .listen = {.options = &listen, .commands = nullptr, .seats_host = true},
};

}  // namespace shooters_edge::net
