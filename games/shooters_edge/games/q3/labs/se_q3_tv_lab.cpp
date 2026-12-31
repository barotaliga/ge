// THE se-q3-tv LAB: Quake III Arena's TV node watched by one of the game's own clients
// (games/shooters_edge/games/q3/net/q3_tv_relay.hpp, q3_tv_face.hpp). A dedicated server plays a
// match of scripted players and broadcasts it on its TV port, held back by its own delay; the node
// takes that broadcast, holds it back again, and a client of the game's own protocol joins the
// node's face, rides along with one player and presses fire halfway to change to the next. Every
// snapshot the viewer gets is held to the match: is the player it shows where the server had that
// player at that time, and how far behind the match is the viewer? Our own game window joins the
// node's engine wire beside it (q3_tv_wire.hpp, client/tv/tv_live.hpp), reads the match as the
// first player's eye and asks for the next player's at the half, held to the match the same way.
// Then the finished match's file is played round and round to a second viewer.
//
//   --basedir=<install> --map=<name>   one of the game's own maps out of the player's packs
//                                      instead of the fixture's hall
//
// ge:summary The se-q3-tv lab: a Quake III Arena match through our TV node to the game's client
// ge:keywords lab q3 tv relay face delay viewer follow stock-client recording round-and-round
// ge:keywords wire own-window live-eye se-tv demo_track
// ge:skill net replay labs
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "gen3/oob.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "server/spectators.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/games/q3/net/q3_tv_relay.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "tv/net_link.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gn = ge::net;
namespace gs = ge::server;
namespace fs = std::filesystem;
using ge::core::num::to_fixed;

// The fixture's hall as a map of the game's family in a scratch install, a place to start for each.
bool write_install(const fs::path& root, std::string& error) {
  namespace br = ge::bsp;
  br::Fixture hall = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64", "256 400 64", "600 120 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    hall.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  if (!br::write_bsp(hall, br::Family::v46, &bytes, &error)) return false;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "baseq3" / "maps", ec);
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

// A client of the game's own protocol at a face: what it was shown, snapshot by snapshot.
struct Viewer {
  struct Seen {
    int64_t now_us = 0;
    int32_t time_ms = 0;
    int client = 0;
    std::array<float, 3> at = {};
  };
  gn::Transport port;
  std::unique_ptr<cn::Q3Join> join = std::make_unique<cn::Q3Join>();
  std::vector<Seen> seen;
  int levels = 0;
  bool fire = false;

  void start(gn::SimNetwork& net, uint32_t host, const gn::Address& face, int64_t now_us) {
    gn::open_sim_transport(port, net, gn::sim_address(host, cn::kPortQ3));
    cn::Q3ClientConfig cc;
    cc.info = "\\name\\Viewer\\rate\\25000\\snaps\\20";
    cn::q3_join_start(*join, port, cc, face, false, 3, now_us);
  }
  void frame(int64_t now_us) {
    const int32_t now = int32_t(now_us / 1000);
    cn::q3_join_frame(*join, now_us);
    for (const cn::Q3ClientEvent& e : join->end.events) {
      if (e.kind == cn::Q3ClientEvent::Kind::game_state) levels++;
      if (e.kind != cn::Q3ClientEvent::Kind::snapshot) continue;
      const cn::Q3Snapshot& s = join->end.stream.newest;
      seen.push_back({now_us,
                      s.server_time,
                      s.player.client,
                      {s.player.origin[0], s.player.origin[1], s.player.origin[2]}});
    }
    join->end.events.clear();
    if (join->end.stage >= cn::Q3ClientStage::primed && now % 10 == 0) {
      gc::Q3Command move = {};
      move.server_time = now;
      move.buttons = fire ? gc::kQ3ButtonAttack : 0;
      cn::q3_client_move(join->end, move, now);
    }
    cn::q3_join_flush(*join, now_us);
  }
};

void run(gl::Lab& lab) {
  std::string error;
  std::string root = lab.arg("basedir");
  std::string map = lab.arg("map");
  const int players = std::clamp(int(lab.arg_num("players")), 2, 8);
  const double seconds = lab.arg_num("seconds");
  const double server_delay_s = lab.arg_num("server-delay");
  const double delay_s = lab.arg_num("delay");
  fs::path scratch;
  if (root.empty()) {
    scratch = fs::temp_directory_path() / "ge_lab_se_q3_tv";
    if (!write_install(scratch, error)) {
      lab.fail("se-q3-tv: the fixture's map was not written: " + error,
               "next: read kits/bsp/write.hpp's `write_bsp`; skill: bsp");
      return;
    }
    root = scratch.string();
    map = "hall";
  }

  gs::ServerConfig c;
  c.root = root;
  c.map = map;
  c.hostname = "The lab's";
  c.maxclients = 8;
  c.seed = uint32_t(lab.arg_num("seed"));
  c.tv_delay_s = server_delay_s;
  gn::SimNetwork net = gn::make_sim_network(c.seed, {});
  gn::Transport port, tv_port, up_port, face_port, file_port, wire_port, window_port;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ3));
  gn::open_sim_transport(tv_port, net, gn::sim_address(0, 27970));
  gn::open_sim_transport(up_port, net, gn::sim_address(20, 27971));
  gn::open_sim_transport(face_port, net, gn::sim_address(20, 27961));
  gn::open_sim_transport(file_port, net, gn::sim_address(21, 27961));
  gn::open_sim_transport(wire_port, net, gn::sim_address(20, 27962));
  gn::open_sim_transport(window_port, net, gn::sim_address(32, 27900));
  gs::Server server;
  const gs::ServerGame& game = cn::q3_dedicated_game();
  if (!gs::server_open(server, game, c, &port, nullptr, error) || server.state == nullptr) {
    lab.fail("se-q3-tv: the server did not open: " + error,
             "next: point --basedir at the folder that holds the game's base folder and name "
             "one of its maps in --map; skill: classic");
    return;
  }
  cn::Q3Serve& serve = cn::q3_dedicated_serve(server.state);
  game.console(server.state, "fraglimit 0");
  game.console(server.state, "timelimit 0");
  std::vector<gn::Transport> ports(static_cast<size_t>(players));
  std::vector<std::unique_ptr<cn::Q3Join>> joins;
  std::vector<int32_t> snapshot_ms(size_t(players), 0);
  for (int i = 0; i < players; i++) {
    gn::open_sim_transport(ports[size_t(i)], net, gn::sim_address(uint32_t(i + 1), cn::kPortQ3));
    joins.push_back(std::make_unique<cn::Q3Join>());
    cn::Q3ClientConfig cc;
    cc.info = std::string("\\name\\Player") + char('A' + i) + "\\rate\\25000\\snaps\\20";
    cc.packs = serve.host.end.packs;
    cn::q3_join_start(*joins.back(), ports[size_t(i)], cc, gn::sim_address(0, cn::kPortQ3), true,
                      uint64_t{7} + uint64_t(i), server.now_us);
  }
  gs::Recording rec;
  rec.keyframe_seconds = 2;
  gs::ServerTv tv;
  if (!gs::record_begin(rec, server, error)) {
    lab.fail("se-q3-tv: the broadcast did not start: " + error,
             "next: run make test T=shooters_edge_q3_tv; skill: net");
    return;
  }
  gs::server_tv_open(tv, server, tv_port);

  cn::Q3TvRelayConfig rc;
  rc.face.name = "The lab's TV";
  rc.delay_s = delay_s;
  cn::Q3TvRelay relay;
  cn::q3_tv_relay_open(relay, up_port, face_port, tv_port.local, rc, server.now_us);
  Viewer viewer;
  viewer.start(net, 30, face_port.local, server.now_us);
  // Our own window on the node's engine wire: the match as one player's eye, as it comes.
  cn::q3_tv_relay_serve_wire(relay, wire_port, 4);
  ge::tv::TvClient window;
  ge::tv::tv_client_init(window, window_port, wire_port.local, "window", false, 5, server.now_us);
  cl::TvLive live;
  cl::Timedemo watched;
  std::vector<Viewer::Seen> window_seen;
  std::string window_failed;

  // The match as the server had it: each player at each step of the rules (as that step left
  // them), and the clock then.
  struct Told {
    int64_t now_us = 0;
    std::vector<std::array<float, 3>> at;
  };
  std::map<int32_t, Told> match;
  const int64_t until = int64_t(seconds * 1e6);
  bool broadcast = true;
  while (server.now_us < until) {
    gn::sim_advance(net, server.now_us);
    const int32_t now = int32_t(server.now_us / 1000);
    for (int i = 0; i < players; i++) {
      cn::Q3Join& j = *joins[size_t(i)];
      cn::q3_join_frame(j, server.now_us);
      for (const cn::Q3ClientEvent& e : j.end.events)
        if (e.kind == cn::Q3ClientEvent::Kind::snapshot) snapshot_ms[size_t(i)] = now;
      j.end.events.clear();
      if (j.end.stage >= cn::Q3ClientStage::primed)
        cn::q3_client_move(j.end,
                           cn::q3_scripted_move(j.end, i, now, snapshot_ms[size_t(i)], false), now);
      cn::q3_join_flush(j, server.now_us);
    }
    gs::server_frame(server);
    gs::record_frame(rec, server);
    broadcast = gs::server_tv_frame(tv, gs::record_fresh(rec), server.now_us) && broadcast;
    if (serve.running && match.find(serve.time) == match.end()) {
      Told told{server.now_us, {}};
      for (int p = 0; p < players; p++) {
        const float* o = serve.game->clients[size_t(p)].ps.origin;
        told.at.push_back({o[0], o[1], o[2]});
      }
      match.emplace(serve.time, std::move(told));
    }
    cn::q3_tv_relay_update(relay, server.now_us);
    // Fire pressed for a moment at the half: the next player's eyes.
    viewer.fire = server.now_us > until / 2 && server.now_us < until / 2 + 300'000;
    viewer.frame(server.now_us);
    ge::tv::tv_client_update(window, server.now_us);
    std::string line;
    if (cl::tv_live_take(live, window.watch, watched, line, error) == cl::TvLiveTake::failed)
      window_failed = line.append(" ").append(error);
    if (!live.open) continue;
    if (server.now_us > until / 2 && watched.demo.track < 0)  // the window asks for the next eye
      watched.demo.track = live.eye != nullptr ? (live.eye->following() + 1) % players : 1;
    while (cl::next_frame(watched.demo, error) == cl::DemoRead::frame) {
      const cn::Q3ServerStream* stream = cl::q3_demo_stream(watched.demo);
      if (stream == nullptr) break;
      const cn::Q3Snapshot& s = stream->newest;
      window_seen.push_back({server.now_us,
                             s.server_time,
                             s.player.client,
                             {s.player.origin[0], s.player.origin[1], s.player.origin[2]}});
    }
  }
  const std::string live_status = cn::q3_tv_relay_status(relay);
  const int64_t switches = relay.face.switches;

  // Every snapshot the viewer got against the match at that time.
  int checked = 0, wrong = 0;
  int32_t least_ms = 1 << 30, most_ms = 0;
  std::vector<int> seen_of(size_t(players), 0);
  std::vector<double> t_s, behind_s, eyes;
  std::vector<std::vector<double>> vx{size_t(players)}, vy{size_t(players)};
  for (const Viewer::Seen& s : viewer.seen) {
    const auto told = match.find(s.time_ms);
    if (told == match.end() || s.client < 0 || s.client >= players) continue;
    checked++;
    wrong += told->second.at[size_t(s.client)] != s.at ? 1 : 0;
    const int32_t behind = int32_t((s.now_us - told->second.now_us) / 1000);
    least_ms = std::min(least_ms, behind);
    most_ms = std::max(most_ms, behind);
    seen_of[size_t(s.client)]++;
    t_s.push_back(double(s.now_us) / 1e6);
    behind_s.push_back(double(behind) / 1000.0);
    eyes.push_back(double(s.client));
    vx[size_t(s.client)].push_back(s.at[0]);
    vy[size_t(s.client)].push_back(s.at[1]);
  }
  if (checked == 0) least_ms = 0;
  int eyes_used = 0;
  for (const int n : seen_of) eyes_used += n > 0 ? 1 : 0;
  // Every frame our window read against the match the same way.
  int window_checked = 0, window_wrong = 0;
  int32_t window_least = 1 << 30;
  std::vector<int> window_of(size_t(players), 0);
  for (const Viewer::Seen& s : window_seen) {
    const auto told = match.find(s.time_ms);
    if (told == match.end() || s.client < 0 || s.client >= players) continue;
    window_checked++;
    window_wrong += told->second.at[size_t(s.client)] != s.at ? 1 : 0;
    window_least = std::min(window_least, int32_t((s.now_us - told->second.now_us) / 1000));
    window_of[size_t(s.client)]++;
  }
  if (window_checked == 0) window_least = 0;
  int window_eyes = 0;
  for (const int n : window_of) window_eyes += n > 0 ? 1 : 0;
  const std::vector<std::string>& strings = viewer.join->end.stream.game.strings;
  const std::string viewer_map =
      strings.empty() ? std::string()
                      : ge::gen3::packet_info_value(strings[cn::kQ3CsServerInfo], "mapname");
  const std::string viewer_host =
      strings.empty() ? std::string()
                      : ge::gen3::packet_info_value(strings[cn::kQ3CsServerInfo], "sv_hostname");

  // The finished match's file, played round and round to a second viewer.
  gs::record_finish(rec, server);
  cn::Q3TvRelay file_relay;
  Viewer second;
  const double file_s = double(rec.bytes.empty() ? 0 : until) / 1e6;
  const bool file_open = cn::q3_tv_relay_play(file_relay, file_port, rec.bytes, rc, error);
  int file_wrong = 0, file_checked = 0;
  if (file_open) {
    int64_t now_us = server.now_us;
    second.start(net, 31, file_port.local, now_us);
    const int64_t file_until = now_us + int64_t(lab.arg_num("rounds") * file_s * 1e6);
    for (; now_us < file_until; now_us += 5000) {
      gn::sim_advance(net, now_us);
      cn::q3_tv_relay_update(file_relay, now_us);
      second.frame(now_us);
    }
    for (const Viewer::Seen& s : second.seen) {
      const auto told = match.find(s.time_ms);
      if (told == match.end() || s.client < 0 || s.client >= players) continue;
      file_checked++;
      file_wrong += told->second.at[size_t(s.client)] != s.at ? 1 : 0;
    }
  }

  gl::LabTable table{
      "the match through the TV node, as one of the game's own clients got it",
      {"what", "value"},
      {{"the server holds its broadcast back (s)", to_fixed(server_delay_s, 1)},
       {"the node holds it back again (s)", to_fixed(delay_s, 1)},
       {"the viewer behind the match, least to most (s)",
        to_fixed(double(least_ms) / 1000.0, 2) + " to " + to_fixed(double(most_ms) / 1000.0, 2)},
       {"snapshots the viewer got", std::to_string(viewer.seen.size())},
       {"of them held to the match", std::to_string(checked)},
       {"where the player shown is not where the server had him", std::to_string(wrong)},
       {"players whose eyes the viewer had", std::to_string(eyes_used)},
       {"times fire changed the player", std::to_string(switches)},
       {"the map the viewer was told", viewer_map},
       {"the server's name the viewer was told", viewer_host},
       {"the broadcast's bytes a second",
        to_fixed(seconds > 0 ? double(rec.bytes.size()) / seconds : 0, 0)},
       {"our window's frames (the match as one player's eye, on our wire)",
        std::to_string(window_seen.size())},
       {"of them held to the match, wrong",
        std::to_string(window_checked) + ", " + std::to_string(window_wrong)},
       {"our window behind the match, least (s)", to_fixed(double(window_least) / 1000.0, 2)},
       {"players whose eyes our window had", std::to_string(window_eyes)},
       {"the node says", live_status},
       {"the file played: rounds begun", std::to_string(file_relay.rounds + (file_open ? 1 : 0))},
       {"the file played: levels the second viewer loaded", std::to_string(second.levels)},
       {"the file played: snapshots held to the match",
        std::to_string(file_checked) + ", " + std::to_string(file_wrong) + " wrong"}}};
  lab.table(table);
  lab.metric("snapshots", double(viewer.seen.size()), "count");
  lab.metric("checked", double(checked), "count");
  lab.metric("wrong", double(wrong + file_wrong + window_wrong), "count");
  lab.metric("window-frames", double(window_seen.size()), "count");
  lab.metric("window-checked", double(window_checked), "count");
  lab.metric("window-eyes", double(window_eyes), "count");
  lab.metric("behind-least", double(least_ms), "ms");
  lab.metric("behind-most", double(most_ms), "ms");
  lab.metric("eyes", double(eyes_used), "count");
  lab.metric("file-rounds", double(file_relay.rounds), "count");
  lab.metric("file-checked", double(file_checked), "count");

  const double wanted_ms = (server_delay_s + delay_s) * 1000.0;
  if (!broadcast || !relay.error.empty() || relay.dials != 1 || checked < 40 || wrong != 0 ||
      viewer_map != map || !serve.fault.empty())
    lab.fail("se-q3-tv: the viewer did not get the match as it was (" + std::to_string(wrong) +
                 " of " + std::to_string(checked) + " snapshots wrong, " +
                 std::to_string(relay.dials) + " dials" +
                 (relay.error.empty() ? "" : ": " + relay.error) + ")",
             "next: run make test T=shooters_edge_q3_tv_relay, then read "
             "games/shooters_edge/games/q3/net/q3_tv_relay.cpp's `play`; skill: net");
  else if (double(least_ms) < wanted_ms || double(most_ms) > wanted_ms + 3000.0)
    lab.fail("se-q3-tv: the viewer is " + std::to_string(least_ms) + " to " +
                 std::to_string(most_ms) + " ms behind the match, not the two delays (" +
                 to_fixed(wanted_ms, 0) + " ms and at most a block more)",
             "next: read games/shooters_edge/games/q3/net/q3_tv_relay.cpp's anchor in `play`; "
             "skill: net");
  else if (eyes_used < 2 || switches < 1)
    lab.fail("se-q3-tv: fire did not change the player the viewer rides with",
             "next: read games/shooters_edge/games/q3/net/q3_tv_face.cpp's `q3_tv_face_frame`; "
             "skill: net");
  else if (!window_failed.empty() || window_checked < 40 || window_wrong != 0 || window_eyes < 2 ||
           double(window_least) < wanted_ms)
    lab.fail(
        "se-q3-tv: our own window on the node's wire did not get the match as it was (" +
            std::to_string(window_wrong) + " of " + std::to_string(window_checked) +
            " frames wrong, " + std::to_string(window_eyes) + " eyes" +
            (window_failed.empty() ? "" : ": " + window_failed) + ")",
        "next: run make test T=shooters_edge_q3_tv_relay, then read "
        "games/shooters_edge/games/q3/net/q3_tv_wire.cpp and q3_demo_convert.cpp's `Q3LiveEye`; "
        "skill: net");
  else if (!file_open || file_relay.rounds < 1 || second.levels < 2 || file_checked < 40 ||
           file_wrong != 0)
    lab.fail("se-q3-tv: the match's file did not play round and round (" + error + ")",
             "next: read games/shooters_edge/games/q3/net/q3_tv_relay.cpp's `rewind`; skill: net");

  if (!t_s.empty()) {
    const std::string sub = map + ", " + std::to_string(players) + " players, the server " +
                            to_fixed(server_delay_s, 0) + " s and the node " +
                            to_fixed(delay_s, 0) + " s behind";
    gl::LineChart above;
    above.frame = {"WHERE THE VIEWER RODE, OVER WHERE THE PLAYERS WENT", sub, "x (units)",
                   "y (units)"};
    above.frame.height = 720;
    above.points = true;
    above.spikes = false;
    for (int p = 0; p < players; p++) {
      std::vector<double> x, y;
      for (const auto& [time, told] : match) {
        x.push_back(told.at[size_t(p)][0]);
        y.push_back(told.at[size_t(p)][1]);
      }
      if (seen_of[size_t(p)] == 0) continue;
      above.traces.push_back(
          {std::string("Player") + char('A' + p) + " in the match", std::move(x), std::move(y)});
      above.traces.push_back({std::string("the viewer in Player") + char('A' + p) + "'s eyes",
                              vx[size_t(p)], vy[size_t(p)]});
    }
    lab.shot({"ride",
              above.frame.title,
              "Seen from above: each player the viewer rode with, as the server had that player "
              "at every step, and under the viewer's own dots where the game's client was told "
              "its eye stood. The viewer starts some seconds into the match (the two delays) "
              "and changes player at the half.",
              "the viewer's dots lie on the player's own, for the first player and then the next",
              {{"map", map}, {"snapshots", std::to_string(checked)}}},
             gl::to_picture(gl::line_chart(above).plot));
    gl::LineChart behind;
    behind.frame = {"HOW FAR BEHIND THE MATCH THE VIEWER IS", sub, "seconds on the clock",
                    "seconds behind"};
    behind.spikes = false;
    behind.traces = {{"the viewer's newest snapshot behind the match (s)", t_s, behind_s},
                     {"the player the viewer rides with (slot)", t_s, eyes}};
    behind.rules = {server_delay_s + delay_s};
    behind.marks.push_back({double(until) / 2e6, "fire"});
    lab.shot({"behind",
              behind.frame.title,
              "The age of each snapshot when the viewer got it: the server's delay, the node's "
              "delay, and the part of a block that was still being filled. The second line is "
              "the slot of the player shown, stepping when the viewer presses fire.",
              "a band just above the dashed sum of the two delays, never under it; the slot "
              "steps once at the mark",
              {{"map", map}}},
             gl::to_picture(gl::line_chart(behind).plot));
  }
  gs::server_close(server);
  if (!scratch.empty()) {
    std::error_code ec;
    fs::remove_all(scratch, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-tv",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net/q3_tv_relay (Quake III Arena's TV node): a server's "
    "broadcast "
    "held back and shown to the game's own client and to our own window on our wire through a "
    "player's eyes, a file played round",
    "net",
    "Do one of the game's own clients and our own window, joined to our TV node, get the match "
    "as the server had it, behind by the two delays, through the eyes of the player each chooses?",
    {
        {"seed", "1", "the server's and the network's seed"},
        {"players", "4", "scripted players in the match (2 to 8)"},
        {"seconds", "30", "the match's length"},
        {"server-delay", "2", "seconds the server holds its broadcast back"},
        {"delay", "3", "seconds the node holds it back again"},
        {"rounds", "1.5", "how long the finished file is played, in matches"},
        {"basedir", "", "an install whose packs hold --map (empty: the fixture's hall)"},
        {"map", "", "with --basedir: the map served"},
    },
    "--seconds=14",
    run,
};
GE_LAB(kSpec);

}  // namespace
