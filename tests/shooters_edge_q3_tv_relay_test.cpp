// Our TV for Quake III Arena (games/q3/net/q3_tv_relay.hpp): a dedicated server's own TV port
// relayed with a further delay to a client of the game's own protocol, which sees the first player
// exactly where the live server had him at that time of the match, that far behind; and a
// finished recording played round and round to such a client; and our own game window on the
// node's engine wire, reading the match as one player's eye and changing it.
//
// ge:summary Tests of our TV for Quake III Arena: a server's broadcast and a recording relayed
// ge:keywords q3 tv relay delay stock-viewer server-tv recording round-and-round test wire
// ge:keywords live-eye se-tv own-window demo_track
// ge:skill net replay
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>

#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/packet.hpp"
#include "net/sim_network.hpp"
#include "replay/stream.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "server/spectators.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_demo_convert.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/games/q3/net/q3_tv_relay.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/tv_pages.hpp"
#include "temp_dir.hpp"
#include "tv/net_link.hpp"

using namespace shooters_edge::net;

namespace {
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace br = ge::bsp;

fs::path install(const char* name) {
  const fs::path base = fs::temp_directory_path() / name;
  ge::test::clear_dir(base);
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &map, &error), error);
  fs::create_directories(base / "baseq3" / "maps");
  std::ofstream(base / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(map.data()), std::streamsize(map.size()));
  return base;
}

// A dedicated server with two scripted players, its recording and its own TV node.
struct Match {
  fs::path base;
  gn::SimNetwork net = gn::make_sim_network(4, {});
  gn::Transport port, tv_port, ports[2];
  gs::Server server;
  gs::Recording rec;
  gs::ServerTv tv;
  std::unique_ptr<Q3Join> joins[2];
  // The first player's height at each time of the match, as the step that reached it left it
  // (his own commands move him again before the next), and the clock then.
  std::map<int32_t, float> where;
  std::map<int32_t, float> where_second;  // the second player's, the same way
  std::map<int32_t, int64_t> when;

  explicit Match(const char* name, double tv_delay_s = 2, int seats = 4) : base(install(name)) {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
    gn::open_sim_transport(tv_port, net, gn::sim_address(0, 27970));
    gs::ServerConfig c;
    c.root = base.string();
    c.map = "hall";
    c.maxclients = seats;
    c.tv_delay_s = tv_delay_s;
    std::string error;
    CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
    for (int i = 0; i < 2; i++) {
      gn::open_sim_transport(ports[i], net, gn::sim_address(uint32_t(i + 1), kPortQ3));
      joins[i] = std::make_unique<Q3Join>();
      Q3ClientConfig cc;
      cc.info = std::string("\\name\\Player") + char('A' + i) + "\\rate\\25000\\snaps\\20";
      cc.packs = serve().host.end.packs;
      q3_join_start(*joins[i], ports[i], cc, gn::sim_address(0, kPortQ3), true,
                    uint64_t{7} + uint64_t(i), server.now_us);
    }
    rec.keyframe_seconds = 2;
    CHECK_MSG(gs::record_begin(rec, server, error), error);
    gs::server_tv_open(tv, server, tv_port);
  }
  ~Match() {
    gs::server_close(server);
    ge::test::clear_dir(base);
  }
  Q3Serve& serve() { return q3_dedicated_serve(server.state); }
  // One pass of the server and its players; `others` runs whoever else is on the network.
  template <typename Others>
  void run(double seconds, Others others) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      gn::sim_advance(net, server.now_us);
      const int32_t now = int32_t(server.now_us / 1000);
      for (int i = 0; i < 2; i++) {
        Q3Join& j = *joins[i];
        q3_join_frame(j, server.now_us);
        j.end.events.clear();
        if (j.end.stage >= Q3ClientStage::primed)
          q3_client_move(j.end, q3_scripted_move(j.end, i, now, now, true), now);
        q3_join_flush(j, server.now_us);
      }
      gs::server_frame(server);
      gs::record_frame(rec, server);
      CHECK(gs::server_tv_frame(tv, gs::record_fresh(rec), server.now_us));
      if (serve().running &&
          where.emplace(serve().time, serve().game->clients[0].ps.origin[2]).second)
        when[serve().time] = server.now_us;
      if (serve().running)
        where_second.emplace(serve().time, serve().game->clients[1].ps.origin[2]);
      others(server.now_us);
    }
  }
};

// A client of the game's own protocol at a face.
struct Viewer {
  gn::Transport port;
  std::unique_ptr<Q3Join> join = std::make_unique<Q3Join>();
  int snapshots = 0, wrong = 0, checked = 0;
  int32_t newest_ms = 0;
  bool fire = false;  // held on the next moves

  Viewer(gn::SimNetwork& net, uint32_t host, const gn::Address& face, int64_t now_us) {
    gn::open_sim_transport(port, net, gn::sim_address(host, kPortQ3));
    Q3ClientConfig cc;
    cc.info = "\\name\\Viewer\\rate\\25000\\snaps\\20";
    q3_join_start(*join, port, cc, face, false, 3, now_us);
  }
  // One pass; each snapshot held against `where` when it is given.
  void frame(int64_t now_us, const std::map<int32_t, float>* where) {
    const int32_t now = int32_t(now_us / 1000);
    q3_join_frame(*join, now_us);
    for (const Q3ClientEvent& e : join->end.events) {
      if (e.kind != Q3ClientEvent::Kind::snapshot) continue;
      const Q3Snapshot& s = join->end.stream.newest;
      snapshots++;
      newest_ms = s.server_time;
      if (where == nullptr || s.player.client != 0) continue;
      const auto at = where->find(s.server_time);
      if (at == where->end()) continue;
      checked++;
      wrong += at->second != s.player.origin[2] ? 1 : 0;
    }
    join->end.events.clear();
    if (join->end.stage >= Q3ClientStage::primed && now % 10 == 0) {
      Q3Command move = {};
      move.server_time = now;
      move.buttons = fire ? ge::classic::kQ3ButtonAttack : 0;
      q3_client_move(join->end, move, now);
    }
    q3_join_flush(*join, now_us);
  }
};

// The server's TV sends nothing until its own delay has passed: a relay that came before waits, and
// does not take the wait for a source gone quiet.
TEST(a_relay_waits_out_a_servers_own_delay_on_one_link) {
  Match m("ge_q3_tv_relay_waits", 4);
  if (m.server.state == nullptr) return;
  gn::Transport up, face;
  gn::open_sim_transport(up, m.net, gn::sim_address(5, 27971));
  gn::open_sim_transport(face, m.net, gn::sim_address(5, 27961));
  Q3TvRelayConfig rc;
  rc.delay_s = 0;
  rc.quiet_s = 1.5;
  Q3TvRelay relay;
  q3_tv_relay_open(relay, up, face, m.tv_port.local, rc, m.server.now_us);
  m.run(3, [&](int64_t now_us) { q3_tv_relay_update(relay, now_us); });
  CHECK(relay.dials == 1 && !relay.started);
  m.run(5, [&](int64_t now_us) { q3_tv_relay_update(relay, now_us); });
  CHECK(relay.dials == 1 && relay.started);
}

// What the game's TV adds: nothing to a server's TV port, 45 s to a match watched live.
TEST(the_tv_adds_its_delay_only_to_a_live_match) {
  const NetModule* module = net_module("q3");
  if (module == nullptr) return;
  TvOpen open;
  open.bind = gn::loopback_v4(47962);
  open.server = open.watch = gn::loopback_v4(1);
  for (const bool live : {false, true}) {
    open.has_server = !live;
    open.has_watch = live;
    ModuleTv tv;
    std::string said, error, next;
    CHECK_MSG(module->tv_open(open, tv, said, error, next), error);
    CHECK_MSG(said.find(live ? ", 45 s behind" : ", 0 s behind") != std::string::npos, said);
    if (tv.node != nullptr) tv.close(tv.node);
  }
}

TEST(a_servers_tv_port_is_relayed_to_a_stock_client_behind_both_delays_as_the_match_was) {
  Match m("ge_q3_tv_relay");
  if (m.server.state == nullptr) return;
  gn::Transport up, face;
  gn::open_sim_transport(up, m.net, gn::sim_address(5, 27971));
  gn::open_sim_transport(face, m.net, gn::sim_address(5, 27961));
  Q3TvRelayConfig rc;
  rc.delay_s = 1;
  Q3TvRelay relay;
  q3_tv_relay_open(relay, up, face, m.tv_port.local, rc, m.server.now_us);
  Viewer viewer(m.net, 6, face.local, m.server.now_us);
  int32_t least_behind = 1 << 30, most_behind = 0;
  m.run(12, [&](int64_t now_us) {
    q3_tv_relay_update(relay, now_us);
    const int before = viewer.snapshots;
    viewer.frame(now_us, &m.where);
    if (viewer.snapshots == before || viewer.newest_ms == 0) return;
    const auto told = m.when.find(viewer.newest_ms);
    if (told == m.when.end()) return;
    const int32_t behind = int32_t((now_us - told->second) / 1000);
    least_behind = std::min(least_behind, behind);
    most_behind = std::max(most_behind, behind);
  });
  CHECK_MSG(relay.error.empty() && relay.dials == 1, relay.error);
  CHECK(relay.started && relay.shows > 100);
  CHECK(viewer.join->end.stage == Q3ClientStage::active);
  const std::vector<std::string>& strings = viewer.join->end.stream.game.strings;
  CHECK(ge::gen3::packet_info_value(strings[kQ3CsServerInfo], "mapname") == "hall");
  CHECK_MSG(viewer.snapshots > 100, std::to_string(viewer.snapshots));
  // The server holds its TV back two seconds, the relay one more; a block is a second long.
  CHECK_MSG(least_behind >= 3000, std::to_string(least_behind));
  CHECK_MSG(most_behind < 6000, std::to_string(most_behind));
  CHECK_MSG(viewer.checked > 80 && viewer.wrong == 0,
            std::to_string(viewer.wrong) + " of " + std::to_string(viewer.checked));
  CHECK(q3_tv_relay_status(relay).find("hall") != std::string::npos);
  CHECK(q3_tv_relay_status(relay).find("1 viewers") != std::string::npos);
}

TEST(a_finished_recording_is_played_round_and_round_and_another_games_bytes_are_refused) {
  Match m("ge_q3_tv_relay_file");
  if (m.server.state == nullptr) return;
  m.run(4, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  gn::Transport face;
  gn::open_sim_transport(face, m.net, gn::sim_address(5, 27961));
  Q3TvRelay relay;
  std::string error;
  // Listed with a master of the game: a heartbeat when the face opens, another when its first
  // viewer is in, and the master's question answered as a server's.
  gn::Transport master;
  gn::open_sim_transport(master, m.net, gn::sim_address(7, kQ3MasterPort));
  Q3TvRelayConfig listed;
  listed.masters = {master.local};
  CHECK_MSG(q3_tv_relay_play(relay, face, m.rec.bytes, listed, error), error);
  int64_t now_us = m.server.now_us;
  Viewer viewer(m.net, 6, face.local, now_us);
  const int64_t until = now_us + 11'000'000;
  int beats = 0;
  std::string info;
  const auto hear = [&] {
    uint8_t bytes[2048];
    gn::Address from;
    for (int n; (n = gn::transport_receive(master, bytes, sizeof bytes, from, now_us)) > 0;) {
      if (n < 4) continue;
      const std::string text(reinterpret_cast<const char*>(bytes) + 4, size_t(n) - 4);
      if (text == ge::gen3::heartbeat_text(kQ3HeartbeatWord)) {
        CHECK(from == face.local);
        if (beats++ == 0) {
          const std::vector<uint8_t> ask = ge::gen3::oob_text("getinfo listed");
          gn::transport_send(master, from, ask.data(), ask.size(), now_us);
        }
      } else {
        (void)ge::gen3::read_info_answer(text, info);
      }
    }
  };
  while (now_us < until) {
    now_us += 5000;
    gn::sim_advance(m.net, now_us);
    q3_tv_relay_update(relay, now_us);
    viewer.frame(now_us, nullptr);
    hear();
  }
  CHECK_MSG(beats == 2, std::to_string(beats));
  CHECK_MSG(info.find("listed") != std::string::npos, info);
  q3_tv_relay_close(relay, now_us);  // going: the masters hear once more
  gn::sim_advance(m.net, now_us + 100'000);
  now_us += 100'000;
  hear();
  CHECK_MSG(beats == 3, std::to_string(beats));
  CHECK_MSG(relay.rounds >= 2, std::to_string(relay.rounds));
  CHECK(viewer.join->end.stage == Q3ClientStage::active);
  CHECK_MSG(viewer.join->end.game_states >= 3, std::to_string(viewer.join->end.game_states));
  CHECK_MSG(viewer.snapshots > 120, std::to_string(viewer.snapshots));
  CHECK(q3_tv_relay_status(relay).find("round") != std::string::npos);

  Q3TvRelay other;
  const std::vector<uint8_t> junk(4096, uint8_t{7});
  CHECK(!q3_tv_relay_play(other, face, junk, {}, error));
  CHECK_MSG(error.find("Quake III Arena") != std::string::npos, error);
}

// One player's own recording has one eye: the viewers ride with the recorder and are sent the
// match as the recorder was.
TEST(a_players_own_recording_is_played_as_a_match_of_that_one_player) {
  Match m("ge_q3_tv_relay_own");
  if (m.server.state == nullptr) return;
  m.run(4, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  std::vector<uint8_t> own;
  Q3ConvertNotes notes;
  std::string error;
  CHECK_MSG(q3_replay_to_demo(m.rec.bytes, 0, own, notes, error), error);
  CHECK(!ge::replay::is_stream(own));
  gn::Transport face;
  gn::open_sim_transport(face, m.net, gn::sim_address(5, 27961));
  Q3TvRelay relay;
  CHECK_MSG(q3_tv_relay_play(relay, face, own, {}, error), error);
  CHECK_MSG(q3_tv_players(relay.state) <= 1, std::to_string(q3_tv_players(relay.state)));
  int64_t now_us = m.server.now_us;
  Viewer viewer(m.net, 6, face.local, now_us);
  const int64_t until = now_us + 3'000'000;
  int others = 0, entities = 0;
  while (now_us < until) {
    now_us += 5000;
    gn::sim_advance(m.net, now_us);
    q3_tv_relay_update(relay, now_us);
    const int before = viewer.snapshots;
    viewer.frame(now_us, &m.where);
    if (viewer.snapshots == before) continue;
    const Q3Snapshot& s = viewer.join->end.stream.newest;
    others += s.player.client != 0 ? 1 : 0;
    entities += s.entity_count;
  }
  CHECK(viewer.join->end.stage == Q3ClientStage::active);
  CHECK_MSG(viewer.snapshots > 30, std::to_string(viewer.snapshots));
  CHECK_MSG(others == 0, std::to_string(others));  // nobody else to ride with
  CHECK_MSG(
      viewer.checked > 20 && viewer.wrong == 0,
      std::to_string(viewer.checked) + " checked, " + std::to_string(viewer.wrong) + " wrong");
  CHECK_MSG(entities > 0, "the other player, as the recorder saw them");
  // Fire asks for the next player; there is none, so the view stays.
  CHECK_MSG(q3_tv_relay_status(relay).find("hall") != std::string::npos, q3_tv_relay_status(relay));
}

// A server of the game itself has no TV port: the relay sits on it as a spectator, asks to ride
// with a player, and shows its viewers what it is sent.
TEST(a_server_of_the_game_is_watched_as_a_spectator_and_shown_behind_the_delay) {
  Match m("ge_q3_tv_relay_seat");
  if (m.server.state == nullptr) return;
  m.run(1, [](int64_t) {});  // the two players seated first: slots 0 and 1
  gn::Transport up, face;
  gn::open_sim_transport(up, m.net, gn::sim_address(8, kPortQ3));
  gn::open_sim_transport(face, m.net, gn::sim_address(5, 27961));
  Q3TvRelay relay;
  Q3TvRelayConfig rc;
  rc.delay_s = 1;
  q3_tv_relay_watch(relay, up, face, gn::sim_address(0, kPortQ3), rc, m.server.now_us);
  Viewer viewer(m.net, 6, face.local, m.server.now_us);
  int rode_nobody = 0, late = 0, checked = 0, wrong = 0;
  int empty_sent = 0, empty_told = 0;  // the server's empty snapshots, and any passed on
  m.run(10, [&](int64_t now_us) {
    const int64_t told = relay.eye_snapshots;
    q3_tv_relay_update(relay, now_us);
    const Q3Snapshot& eye = relay.watch->end.stream.newest;
    if (eye.valid && (eye.flags & ge::gen3::kSnapNotActive)) {
      empty_sent++;
      empty_told += int(relay.eye_snapshots - told);
      CHECK(relay.steps.empty() && !relay.started);
    }
    const int before = viewer.snapshots;
    viewer.frame(now_us, nullptr);
    if (viewer.snapshots == before) return;
    const Q3Snapshot& s = viewer.join->end.stream.newest;
    if (m.serve().time < 6000) return;  // the seat taken, a player asked for and the delay run
    rode_nobody += s.player.client > 1 ? 1 : 0;
    const int32_t behind = m.serve().time - s.server_time;
    late += behind < 1000 || behind > 1400 ? 1 : 0;
    const auto& where = s.player.client == 0 ? m.where : m.where_second;
    const auto at = where.find(s.server_time);
    if (at == where.end()) return;
    checked++;
    wrong += at->second != s.player.origin[2] ? 1 : 0;
  });
  CHECK_MSG(empty_sent > 0, "the server sent the seat no empty snapshot: the test shows nothing");
  CHECK_MSG(empty_told == 0, std::to_string(empty_told) + " empty matches passed on");
  CHECK_MSG(relay.eye_snapshots > 100, std::to_string(relay.eye_snapshots));
  CHECK_MSG(relay.follow_asks >= 1 && relay.follow_asks <= 2, std::to_string(relay.follow_asks));
  CHECK(viewer.join->end.stage == Q3ClientStage::active);
  CHECK_MSG(viewer.snapshots > 60, std::to_string(viewer.snapshots));
  CHECK_MSG(rode_nobody == 0, std::to_string(rode_nobody));
  CHECK_MSG(late == 0, std::to_string(late));
  CHECK_MSG(checked > 60 && wrong == 0,
            std::to_string(checked) + " checked, " + std::to_string(wrong) + " wrong");
  CHECK_MSG(q3_tv_relay_status(relay).find("a spectator on") == 0, q3_tv_relay_status(relay));
  // A viewer's fire asks for the next player: the node's own ride moves on, and the viewer with it.
  const int rode = viewer.join->end.stream.newest.player.client;
  const int64_t asks = relay.follow_asks;
  viewer.fire = true;
  m.run(3, [&](int64_t now_us) {
    q3_tv_relay_update(relay, now_us);
    viewer.frame(now_us, nullptr);
  });
  const int rides = viewer.join->end.stream.newest.player.client;
  CHECK_MSG(relay.follow_asks == asks + 1, std::to_string(relay.follow_asks - asks));
  CHECK_MSG(rides != rode && rides <= 1, std::to_string(rode) + " then " + std::to_string(rides));
  // Three in the match's seats: two players and the relay; the seat is given back at the close.
  const auto seated = [&m] {
    int n = 0;
    for (const auto& c : m.serve().game->clients)
      n += c.pers.connected != decltype(c.pers.connected)::no ? 1 : 0;
    return n;
  };
  const int with_relay = seated();
  q3_tv_relay_close(relay, m.server.now_us);
  m.run(0.5, [](int64_t) {});
  CHECK_MSG(seated() == with_relay - 1,
            std::to_string(with_relay) + " then " + std::to_string(seated()));
}

// Our own game window on the node's engine wire (q3_tv_wire.hpp, client/tv/tv_live.hpp): the match
// read as the first player's eye as the blocks come, held to where the server had him, behind
// both delays; then `demo_track 1` and the next blocks are the second player's.
TEST(our_own_window_watches_the_node_on_our_wire_and_changes_the_eye_it_rides) {
  namespace cl = shooters_edge::client;
  Match m("ge_q3_tv_relay_wire");
  if (m.server.state == nullptr) return;
  gn::Transport up, face, wire, window;
  gn::open_sim_transport(up, m.net, gn::sim_address(5, 27971));
  gn::open_sim_transport(face, m.net, gn::sim_address(5, 27961));
  gn::open_sim_transport(wire, m.net, gn::sim_address(5, 27962));
  gn::open_sim_transport(window, m.net, gn::sim_address(9, 27900));
  Q3TvRelayConfig rc;
  rc.delay_s = 1;
  Q3TvRelay relay;
  q3_tv_relay_open(relay, up, face, m.tv_port.local, rc, m.server.now_us);
  q3_tv_relay_serve_wire(relay, wire, 4);
  ge::tv::TvClient client;
  ge::tv::tv_client_init(client, window, wire.local, "window", false, 5, m.server.now_us);
  cl::TvLive live;
  cl::Timedemo t;
  int frames = 0, checked = 0, wrong = 0, of_first = 0, of_second = 0;
  int32_t least_behind = 1 << 30;
  std::string failed;
  const auto watch = [&](int64_t now_us) {
    q3_tv_relay_update(relay, now_us);
    ge::tv::tv_client_update(client, now_us);
    std::string line, error;
    if (cl::tv_live_take(live, client.watch, t, line, error) == cl::TvLiveTake::failed)
      failed = line + " " + error;
    if (!live.open) return;
    while (cl::next_frame(t.demo, error) == cl::DemoRead::frame) {
      const Q3ServerStream* stream = cl::q3_demo_stream(t.demo);
      if (stream == nullptr) break;
      const Q3Snapshot& s = stream->newest;
      frames++;
      (s.player.client == 0 ? of_first : of_second)++;
      const auto& where = s.player.client == 0 ? m.where : m.where_second;
      const auto at = where.find(s.server_time);
      if (at == where.end()) continue;
      checked++;
      wrong += at->second != s.player.origin[2] ? 1 : 0;
      if (const auto told = m.when.find(s.server_time); told != m.when.end())
        least_behind = std::min(least_behind, int32_t((now_us - told->second) / 1000));
    }
  };
  m.run(12, watch);
  CHECK_MSG(failed.empty(), failed);
  CHECK(live.eye != nullptr && live.open && t.demo.growing && !t.demo.ended);
  CHECK_MSG(relay.wire.keyframes >= 2 && relay.wire.blocks > 5,
            std::to_string(relay.wire.keyframes) + " keyframes, " +
                std::to_string(relay.wire.blocks) + " blocks");
  CHECK_MSG(frames > 100 && of_second == 0,
            std::to_string(frames) + " frames, " + std::to_string(of_second) + " of the second");
  CHECK_MSG(checked > 80 && wrong == 0,
            std::to_string(wrong) + " of " + std::to_string(checked) + " wrong");
  // The server holds its TV back two seconds and the node one more.
  CHECK_MSG(least_behind >= 3000, std::to_string(least_behind));
  CHECK_MSG(q3_tv_relay_status(relay).find("1 windows") != std::string::npos,
            q3_tv_relay_status(relay));
  // The viewer asks for the second player's eye: the blocks still to come are his.
  t.demo.track = 1;
  const int second_before = of_second, wrong_before = wrong;
  m.run(5, watch);
  CHECK_MSG(failed.empty(), failed);
  CHECK(live.eye->following() == 1 && t.demo.state.player == 1);
  CHECK_MSG(of_second - second_before > 40, std::to_string(of_second - second_before));
  CHECK_MSG(wrong == wrong_before, std::to_string(wrong - wrong_before) + " wrong");
}

// `setv --web`: the same broadcast on the node pages join (net/tv_pages.hpp), which holds the match
// back itself: its record names the server under the hub's protocol, a viewer is told how long is
// left, then reads the match as one player's eye.
TEST(a_page_is_told_how_long_is_left_and_then_shown_the_match) {
  namespace cl = shooters_edge::client;
  Match m("ge_q3_tv_relay_pages");
  if (m.server.state == nullptr) return;
  gn::Transport up, face, window;
  gn::open_sim_transport(up, m.net, gn::sim_address(5, 27971));
  gn::open_sim_transport(window, m.net, gn::sim_address(9, 27900));
  auto pages = std::make_unique<TvPages>();
  gn::open_sim_transport(pages->port, m.net, gn::sim_address(5, 27962));
  TvPagesConfig pc;
  pc.source = "192.0.2.4:27960";
  pc.delay_s = 3;
  tv_pages_start(*pages, pc);
  Q3TvRelayConfig rc;
  rc.delay_s = 0;
  Q3TvRelay relay;
  q3_tv_relay_open(relay, up, face, m.tv_port.local, rc, m.server.now_us);
  gen3_tv_relay_serve_pages(relay, *pages);
  ge::tv::TvClient client;
  ge::tv::tv_client_init(client, window, pages->port.local, "page", false, 5, m.server.now_us);
  cl::TvLive live;
  cl::Timedemo t;
  std::string failed;
  bool counted = false;
  int frames = 0;
  m.run(14, [&](int64_t now_us) {
    q3_tv_relay_update(relay, now_us);
    ge::tv::tv_client_update(client, now_us);
    std::string line, error;
    if (cl::tv_live_take(live, client.watch, t, line, error) == cl::TvLiveTake::failed)
      failed = line + " " + error;
    if (!live.open) {
      const ge::tv::StartWait wait = ge::tv::watch_starts(client.watch, now_us / 1000);
      counted = counted || (wait.waiting && wait.left_ms > 0 && wait.left_ms <= 5000);
      return;
    }
    while (cl::next_frame(t.demo, error) == cl::DemoRead::frame) frames++;
  });
  CHECK_MSG(failed.empty(), failed);
  CHECK(counted);
  CHECK_MSG(frames > 60, std::to_string(frames) + " frames");
  const gn::Status said = ge::tv::tv_host_status(pages->host);
  CHECK(said.protocol == gn::protocol_id("shooters_edge", 1));
  CHECK(said.phase == gn::StatusPhase::playing && !said.map.empty());
  std::string source;
  for (const auto& [key, value] : said.keys)
    if (key == ge::tv::kSourceKey) source = value;
  CHECK_MSG(source == pc.source, source);
  tv_pages_close(*pages, m.server.now_us);
}

// A full server gives the relay no seat, and no match: who waits on a page or in a window of ours
// reads why, not that the match has not started.
TEST(a_page_waiting_on_a_full_server_is_told_so) {
  namespace cl = shooters_edge::client;
  Match m("ge_q3_tv_relay_full", 2, 2);
  if (m.server.state == nullptr) return;
  m.run(1, [](int64_t) {});  // both seats taken
  gn::Transport up, face, window;
  gn::open_sim_transport(up, m.net, gn::sim_address(8, kPortQ3));
  gn::open_sim_transport(window, m.net, gn::sim_address(9, 27900));
  auto pages = std::make_unique<TvPages>();
  gn::open_sim_transport(pages->port, m.net, gn::sim_address(5, 27962));
  tv_pages_start(*pages, {});
  Q3TvRelay relay;
  q3_tv_relay_watch(relay, up, face, gn::sim_address(0, kPortQ3), {}, m.server.now_us);
  gen3_tv_relay_serve_pages(relay, *pages);
  ge::tv::TvClient client;
  ge::tv::tv_client_init(client, window, pages->port.local, "page", false, 5, m.server.now_us);
  cl::TvLive live;
  std::string line;
  m.run(8, [&](int64_t now_us) {
    q3_tv_relay_update(relay, now_us);
    ge::tv::tv_client_update(client, now_us);
    line = cl::tv_waiting_line(live, client.watch, now_us / 1000);
  });
  CHECK_MSG(relay.dials >= 2, std::to_string(relay.dials));
  CHECK_MSG(line.find("The server is full") == 0, line);
  tv_pages_close(*pages, m.server.now_us);
}

TEST(what_a_server_says_turning_a_watcher_away_is_put_in_a_players_words) {
  CHECK(tv_turned_away("Server is full.\nConnection refused.\n").find("The server is full,") == 0);
  const std::string other = tv_turned_away("Invalid\n password.\n");
  CHECK_MSG(
      other == "The server did not let us in to show the match: Invalid password. Trying again",
      other);
}

// The game's row of the module table, which `setv +set fs_basegame q3` asks.
TEST(the_modules_tv_opens_on_a_recording_and_says_what_it_needs_otherwise) {
  const NetModule* module = net_module("q3");
  CHECK(module != nullptr);
  if (module == nullptr) return;
  Match m("ge_q3_tv_relay_module");
  if (m.server.state == nullptr) return;
  m.run(3, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  ModuleTv tv;
  std::string said, error, next;
  CHECK(!module->tv_open(TvOpen{}, tv, said, error, next));
  CHECK(next.find("--server=") != std::string::npos && next.find(".ged") != std::string::npos);
  TvOpen open;
  open.bind = gn::loopback_v4(47961);
  open.demo = "match.ged";
  open.demo_bytes = {1, 2, 3, 4};
  CHECK(!module->tv_open(open, tv, said, error, next) && tv.node == nullptr);
  CHECK(error.find("match.ged") == 0);
  open.demo_bytes = m.rec.bytes;
  CHECK_MSG(module->tv_open(open, tv, said, error, next), error);
  if (tv.node == nullptr) return;
  CHECK(said.find("round and round") != std::string::npos);
  std::vector<std::string> log;
  for (int64_t now_us = 0; now_us < 1'500'000; now_us += 5000) tv.update(tv.node, now_us, log);
  const std::string status = tv.status(tv.node);
  CHECK_MSG(
      status.find("hall") != std::string::npos && status.find("0 viewers") != std::string::npos,
      status);
  tv.close(tv.node);
}

}  // namespace
