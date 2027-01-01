// Tests: our servers tell a spectator the commands of the player he follows (`kGeWatchedCommands`,
// Quake III Arena's `watch_commands`; replay/watched_wire.hpp), on the simulated network: what the
// rules ran of that player reaches him, in order, to the bit; nobody else's does, none reach a
// player in the match, none a client that did not ask, and none leave with `sv_demo_inputs 0`.
//
// ge:summary Tests: a spectator is told the followed player's commands, and nobody else any
// ge:keywords test watched-commands spectator follow sv_demo_inputs watch_commands ptrack
// ge:skill net replay testing
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

// First: its names would shadow functions the headers below declare.
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "replay/watched_wire.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/net/qw_watcher.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/games/q2/client/q2_demo_hidden.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_level.hpp"
#include "shooters_edge/net/ge_ext.hpp"
#include "shooters_edge/server/commands_ran.hpp"
#include "shooters_edge_q2_rig.hpp"

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gn = ge::net;
namespace sv = shooters_edge::server;
namespace gr = ge::replay;
using Commands = std::vector<gr::PlayerCommand>;

namespace {

// What a spectator was told, read as the client reads it.
struct Told {
  gr::WatchedReceiver receiver;
  uint64_t seen = 0;
  Commands got;
  int lost = 0;

  void packet(std::span<const uint8_t> bytes) {
    int gone = 0;
    std::string error;
    CHECK_MSG(receiver.read(bytes, got, gone, error), error);
    lost += gone;
  }
  void state(const cl::DemoWatched& w) {
    for (; seen < w.count; seen++) packet(w.packets[seen % w.packets.size()]);
  }
};

// `got` is a run of `ran`, command by command, near its end. The views are held apart: a
// server may tell them whole.
void check_a_run_of(const Commands& got, const Commands& ran) {
  CHECK_MSG(got.size() > 100, std::to_string(got.size()));
  if (got.empty() || got.size() > ran.size()) return;
  const auto same = [](const gr::PlayerCommand& a, const gr::PlayerCommand& b) {
    return a.msec == b.msec && a.buttons == b.buttons && a.move[0] == b.move[0] &&
           a.move[1] == b.move[1] && a.move[2] == b.move[2];
  };
  bool found = false;
  for (size_t late = 0; late <= ran.size() - got.size() && !found; late++)
    found = std::equal(got.begin(), got.end(), ran.end() - ptrdiff_t(late + got.size()), same);
  CHECK(found);
}

// ---- QuakeWorld ----

// Held on the heap: a whole server is too big for Windows' main-thread stack.
struct QwRig {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;
  gn::SimNetwork net;
  gn::Transport st, at, bt, wt;
  cn::QwServer server;
  cn::QwClientEnd a, b;
  cn::ClientRecorder heard_by_a;
  cn::QwWatcher watcher;
  int64_t now = 0;
  Commands ran;  // what the rules ran of player `a`

  void start(bool demo_inputs, bool asks) {
    std::string error;
    CHECK_MSG(sv::build_test_mod(progs, error), error);
    sv::QcServerOptions so;
    so.loop.max_edicts = 1024;
    qc = sv::make_qc_server(progs, so, error);
    CHECK_MSG(qc != nullptr, error);
    sv::MapSpec map;
    map.name = "arena";
    map.models = sv::arena_models();
    map.entities = sv::kArenaEntities;
    CHECK_MSG(sv::load_map(*qc, map, error), error);
    gn::LinkConditions lan;
    gn::conditions_preset("lan", lan);
    net = gn::make_sim_network(1, lan);
    const gn::Address server_at = gn::sim_address(0, cn::kPortServer);
    gn::open_sim_transport(st, net, server_at);
    gn::open_sim_transport(at, net, gn::sim_address(1, cn::kPortClient));
    gn::open_sim_transport(bt, net, gn::sim_address(2, cn::kPortClient));
    gn::open_sim_transport(wt, net, gn::sim_address(3, cn::kPortClient));
    rules = sv::qc_runner_over(*qc);
    cn::ServerConfig cfg;
    cfg.demo_inputs = demo_inputs;
    CHECK_MSG(cn::qw_start(server, rules, st, cfg, error), error);
    cn::ClientConfig c;
    c.name = "runner", c.qport = 4242, c.seed = 3;
    cn::client_start(a, at, server_at, c, 0);
    heard_by_a.live = true;
    cn::record_start(heard_by_a, false);
    a.record = &heard_by_a;
    c.name = "circler", c.qport = 4243, c.seed = 9;
    cn::client_start(b, bt, server_at, c, 0);
    c.name = "watcher", c.qport = 4343, c.seed = 4;
    if (!asks) c.ask[cn::ExtFamily::ge] &= ~cn::kGeWatchedCommands;
    watcher.follow = false;
    cn::watcher_start(watcher, wt, server_at, c, {}, 0);
    watcher.recording.live = true;
  }
  void run(int ticks) {
    for (int i = 0; i < ticks; i++) {
      now += 13000;
      gn::sim_advance(net, now);
      cn::qw_frame(server, now);
      Commands all;
      sv::ran_commands(server.game->sv, all);
      for (const gr::PlayerCommand& r : all)
        if (r.player == uint32_t(a.playernum)) ran.push_back(r);
      cn::client_tick(a, now);
      cn::client_tick(b, now);
      cn::watcher_tick(watcher, now);
    }
  }
};

// Every told command of a client's bytes; how many packets there were.
uint64_t read_qw(const std::vector<uint8_t>& bytes, Told& told) {
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  d.named_effects = true;  // the live bytes, the game's own messages in them
  while (cl::next_frame(d, error) == cl::DemoRead::frame) told.state(d.state.watched);
  told.state(d.state.watched);
  return d.state.watched.count;
}

struct QwHeard {
  std::unique_ptr<QwRig> rig;
  Told watcher, player;
  uint64_t watcher_packets = 0, player_packets = 0;
};

QwHeard qw_heard(bool demo_inputs, bool asks) {
  QwHeard h;
  h.rig = std::make_unique<QwRig>();
  QwRig& r = *h.rig;
  r.start(demo_inputs, asks);
  r.run(300);
  cn::client_command(r.watcher.client, "ptrack " + std::to_string(r.a.playernum));
  cn::client_command(r.a, "ptrack " + std::to_string(r.b.playernum));  // a player: ignored
  r.run(300);
  cn::watcher_stop(r.watcher);
  cn::record_stop(r.heard_by_a);
  h.watcher_packets = read_qw(r.watcher.recording.bytes, h.watcher);
  h.player_packets = read_qw(r.heard_by_a.bytes, h.player);
  return h;
}

}  // namespace

TEST(a_quakeworld_spectator_is_told_what_the_player_he_tracks_did) {
  const QwHeard h = qw_heard(true, true);
  check_a_run_of(h.watcher.got, h.rig->ran);
  CHECK(h.watcher.lost == 0);
  CHECK(h.player_packets == 0);
}

TEST(a_quakeworld_server_tells_nobody_when_it_keeps_inputs_or_was_not_asked) {
  CHECK(qw_heard(false, true).watcher_packets == 0);
  CHECK(qw_heard(true, false).watcher_packets == 0);
}

// ---- Quake II ----

namespace {

struct Q2Heard {
  Told told;
  uint64_t packets = 0;
};

// A viewer joins as the window does, `plays` or watches; two players are in the match.
Q2Heard q2_heard(bool demo_inputs, bool plays) {
  cn::Q2NetConfig net;
  net.demo_inputs = demo_inputs;
  auto r = q2_rig::rig(net, "broadband");
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cfg.spectator = !plays;
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  Q2Heard h;
  std::vector<std::string> said;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      q2_rig::run(*r, 1);
      if (cn::remote_step(remote, 0.013, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
      h.told.state(remote.demo.state.watched);
    }
  };
  steps(300);
  for (const char* name : {"bob", "ann"}) {
    cn::Q2ClientConfig c;
    c.name = name;
    q2_rig::join(*r, c);
  }
  steps(900);
  h.packets = remote.demo.state.watched.count;
  return h;
}

}  // namespace

TEST(a_quake_ii_spectator_is_told_what_the_player_he_chases_did) {
  const Q2Heard h = q2_heard(true, false);
  CHECK(h.packets > 0);
  for (const gr::PlayerCommand& c : h.told.got)  // the one he chases, not himself nor the other
    CHECK(c.player == h.told.got[0].player && c.player != 0 && c.msec > 0);
  CHECK_MSG(h.told.got.size() > 100, std::to_string(h.told.got.size()));
  CHECK(h.told.lost == 0);
  // His own .dm2 keeps them where every other Quake II program passes over them.
  CHECK(cl::q2_own_message(shooters_edge::net::kSvcWatched));
}

TEST(a_quake_ii_player_is_told_nothing_and_nobody_when_the_server_keeps_inputs) {
  CHECK(q2_heard(true, true).packets == 0);
  CHECK(q2_heard(false, false).packets == 0);
}

// ---- Quake III Arena ----

namespace {

struct Q3Peer {
  gn::Transport socket;
  cn::Q3Join join;
  cn::Q3ServerStream read;  // the messages read a second time, for what stands behind their end
  Told told;
  uint64_t packets = 0;
};

struct Q3Heard {
  Told told;
  uint64_t watcher = 0, player = 0;
};

Q3Heard q3_heard(bool demo_inputs, bool asks) {
  Q3Heard h;
  std::string error;
  const std::unique_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK_MSG(hall != nullptr, error);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport socket;
  gn::open_sim_transport(socket, net, gn::sim_address(0, 27960));
  auto serve = std::make_unique<cn::Q3Serve>();
  cn::Q3ServeConfig config;
  config.host.server.max_clients = 4;
  CHECK_MSG(cn::q3_serve_open(*serve, socket, config, error), error);
  serve->tell_watched = demo_inputs;
  CHECK(cn::q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                           sv::q3_brush_collide(*hall->tracer), &hall->map));
  // Two players, then the one who watches.
  std::vector<std::unique_ptr<Q3Peer>> peers;
  for (int n = 0; n < 3; n++) {
    Q3Peer& p = *peers.emplace_back(std::make_unique<Q3Peer>());
    gn::open_sim_transport(p.socket, net, gn::sim_address(uint32_t(n + 1), 27960));
    cn::Q3ClientConfig cc;
    cc.qport = uint16_t(5000 + n);
    cc.info = "\\name\\P" + std::to_string(n) + "\\rate\\25000\\snaps\\20";
    if (asks) cc.info += "\\watch_commands\\1";
    cn::q3_join_start(p.join, p.socket, cc, gn::sim_address(0, 27960), false, uint64_t(n) + 3, 0);
    p.join.end.on_message = [&p](int32_t sequence, std::span<const uint8_t> message) {
      cn::Q3MessageNews news;
      std::string wrong;
      CHECK_MSG(cn::q3_read_server_message(p.read, sequence, message, news, wrong), wrong);
      if (news.watched.empty()) return;
      p.packets++;
      p.told.packet(news.watched);
    };
  }
  for (int32_t now = 0; now < 12'000; now += 5) {
    const int64_t now_us = int64_t(now) * 1000;
    gn::sim_advance(net, now_us);
    cn::q3_serve_frame(*serve, now_us);
    for (size_t n = 0; n < peers.size(); n++) {
      Q3Peer& p = *peers[n];
      cn::q3_join_frame(p.join, now_us);
      cn::Q3ClientEnd& end = p.join.end;
      end.events.clear();
      if (end.stage >= cn::Q3ClientStage::primed && now % 10 == 0) {
        cn::Q3Command move = {};
        move.server_time = now;
        move.angles[1] = int32_t((now * 7) & 65535);
        move.forward_move = int8_t((now / 300 + int32_t(n)) % 2 ? 127 : -127);
        cn::q3_client_move(end, move, now);
      }
      if (now == 4000 && n == 2) cn::q3_client_command(end, "team spectator");
      if (now == 5000 && n == 2) cn::q3_client_command(end, "follow 0");
      cn::q3_join_flush(p.join, now_us);
    }
  }
  h.told = peers[2]->told;
  h.watcher = peers[2]->packets;
  h.player = peers[0]->packets + peers[1]->packets;
  return h;
}

}  // namespace

TEST(a_quake_iii_spectator_is_told_what_the_player_he_follows_did) {
  const Q3Heard h = q3_heard(true, true);
  CHECK(h.watcher > 0 && h.player == 0);
  CHECK_MSG(h.told.got.size() > 400, std::to_string(h.told.got.size()));
  CHECK(h.told.lost == 0);
  // The moves are player 0's: he turns 70 units a move and changes his mind every 300 ms.
  int turns = 0;
  for (size_t i = 0; i < h.told.got.size(); i++) {
    CHECK(h.told.got[i].player == 0 && h.told.got[i].msec > 0);
    turns += i > 0 && h.told.got[i].view[1] != h.told.got[i - 1].view[1];
  }
  CHECK(turns > 300);
}

TEST(a_quake_iii_server_tells_nobody_when_it_keeps_inputs_or_was_not_asked) {
  CHECK(q3_heard(false, true).watcher == 0);
  CHECK(q3_heard(true, false).watcher == 0);
}
