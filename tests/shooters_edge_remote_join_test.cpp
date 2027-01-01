// Tests: the window joining a server. `record` begun late keeps the level from its server data and
// a match records itself; rate, colours and password changed while joined are told the server; a
// word the window does not know goes to the server; the console's foot and cover while files come;
// net_clientport; IPv6; a map of another version, a refused map, a refused join; connect reads the
// files as they are; a map the window lacks is fetched before it spawns, never dropping the join.
//
// ge:summary Tests: the remote client joining: recording, user info, IPv6, map versions, fetched
// ge:summary files
// ge:keywords test remote-client record match-record userinfo net_clientport ipv6 map-version
// ge:keywords download refused-join
// ge:skill net shooter testing

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "check.hpp"
#include "console/console.hpp"
#include "net/conditions.hpp"
#include "net/file_server.hpp"
#include "net/sim_network.hpp"
#include "quakec/file.hpp"
#include "shooter/map_repo.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/client/demos/match_auto.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/games/q1/client/q1_net_cvars.hpp"
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/games/q1/net/qw_mapsum.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/games/q2/client/q2_net_cvars.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/games/q3/client/q3_net_cvars.hpp"
#include "shooters_edge/net/download_cvars.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/server/messages.hpp"
#include "shooters_edge/server/rules_world.hpp"
#include "temp_dir.hpp"

namespace {

namespace cn = shooters_edge::net;

namespace gn = ge::net;

namespace sv = shooters_edge::server;

namespace sh = ge::shooter;

bool talk(int, int) { return true; }

// The test arena served on a LAN of the simulated network, and one remote client on it.
struct Rig {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;  // over `qc`
  gn::SimNetwork net;
  gn::Transport st, ct, bt;
  cn::QwClientEnd other;  // a scripted player beside the window (`with_other`)
  bool with_other = false;
  bool voice = false;  // the server relays voice to everyone; the window and the other ask for it
  std::string rcon;    // the server's rcon_password ("": none)
  // Each config made as the test asks, before the server starts and the window joins.
  std::function<void(cn::ServerConfig&)> serve;
  std::function<void(cn::ClientConfig&)> join_with;
  std::function<void(sv::MapSpec&)> map_with;  // the level changed before it loads
  cn::QwServer server;
  cn::Remote remote;
  std::vector<std::string> said;
  int64_t now = 0;

  double latency_ms = 0.25;  // one way, each direction
  bool start() {
    std::string error;
    if (!sv::build_test_mod(progs, error)) return false;
    sv::QcServerOptions so;
    so.loop.max_edicts = 1024;
    qc = sv::make_qc_server(progs, so, error);
    if (!qc) return false;
    sv::MapSpec map;
    map.name = "arena";
    map.models = sv::arena_models();
    map.entities = sv::kArenaEntities;
    if (map_with) map_with(map);
    if (!sv::load_map(*qc, map, error)) return false;
    gn::LinkConditions lan;
    gn::conditions_preset("lan", lan);
    lan.latency_ms = latency_ms;
    lan.jitter_ms = 0;
    net = gn::make_sim_network(1, lan);
    gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
    gn::open_sim_transport(ct, net, gn::sim_address(1, cn::kPortClient));
    rules = sv::qc_runner_over(*qc);
    cn::ServerConfig sc;
    sc.voice = voice;
    sc.rcon_password = rcon;
    sc.voice_route = cn::VoiceRoute::all;
    if (serve) serve(sc);
    if (!cn::qw_start(server, rules, st, sc, error)) return false;
    cn::ClientConfig cc;
    cc.name = "window";
    cc.voice = voice;
    cc.live_mic = true;  // as the window joins: its microphone, while +voip is held
    if (join_with) join_with(cc);
    cn::remote_start(remote, ct, gn::sim_address(0, cn::kPortServer), cc);
    if (with_other) {
      gn::open_sim_transport(bt, net, gn::sim_address(2, cn::kPortClient));
      cn::ClientConfig oc;
      oc.name = "runner";
      oc.ask[cn::ExtFamily::ge] = 0;  // as a classic client: the game's own set unknown
      oc.voice = voice;
      oc.talk = talk;  // talks from his first tick when the server has voice
      cn::client_start(other, bt, gn::sim_address(0, cn::kPortServer), oc, 0);
    }
    return true;
  }
  // One server frame and one window frame of the same length; the last step's result.
  cn::RemoteStep frame() {
    now += cn::kTickUs;
    gn::sim_advance(net, now);
    cn::qw_frame(server, now);
    if (with_other) cn::client_tick(other, now);
    return cn::remote_step(remote, cn::kTickUs * 1e-6, said);
  }
  // Frames until the client plays and has drawn a level; false if it never does.
  bool join() {
    bool level = false;
    for (int f = 0; f < 800 && !(level && shooters_edge::net::q1_join(remote).end.stage ==
                                              cn::ClientStage::active);
         f++)
      if (frame() == cn::RemoteStep::new_level) level = true;
    return level && shooters_edge::net::q1_join(remote).end.stage == cn::ClientStage::active;
  }
};

// A map file of the version-29 layout whose lumps are filled from `seed`: two seeds, two versions
// of one map, with other checksums.
std::vector<uint8_t> map_version(int seed) {
  std::vector<uint8_t> v(4 + 15 * 8, 0);
  const auto put32 = [&v](size_t at, uint32_t x) {
    for (int i = 0; i < 4; i++) v[at + static_cast<size_t>(i)] = static_cast<uint8_t>(x >> (8 * i));
  };
  put32(0, 29);
  for (uint32_t i = 0; i < 15; i++) {
    const auto ofs = static_cast<uint32_t>(v.size());
    const uint32_t len = 12 + 4 * i;
    for (uint32_t k = 0; k < len; k++)
      v.push_back(static_cast<uint8_t>((i * 31 + k + static_cast<uint32_t>(seed) * 7) & 255));
    put32(4 + 8 * i, ofs);
    put32(8 + 8 * i, len);
  }
  return v;
}

bool said_has(const std::vector<std::string>& said, const std::string& what) {
  for (const std::string& s : said)
    if (s.find(what) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(record_while_joined_keeps_the_level_from_its_start_and_a_match_records_itself) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_remote_record_test";
  ge::test::clear_dir(dir);
  Rig rig;
  CHECK(rig.start());
  ge::console::Console con{false};
  cn::Remote& r = rig.remote;
  cn::add_remote_commands(con, r);
  // NOLINTNEXTLINE(bugprone-exception-escape)
  r.joined_record.folder = [dir] { return dir.string(); };
  CHECK(rig.join());
  for (int f = 0; f < 60; f++) rig.frame();
  std::string error;
  CHECK_MSG(cn::remote_record_open(r, dir / "late.qwd", error), error);
  for (int f = 0; f < 60; f++) rig.frame();
  const std::string line = cn::remote_record_close(r, con, 0);
  CHECK_MSG(line.rfind("Recorded ", 0) == 0, line);
  // Begun late, the file still starts at the level's server data: it plays from the signon.
  std::ifstream in(dir / "late.qwd", std::ios::binary);
  std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  CHECK(bytes.size() > 1000);
  shooters_edge::client::Demo d;
  CHECK_MSG(shooters_edge::client::open_demo(bytes, d, error), error);
  int frames = 0;
  while (shooters_edge::client::next_frame(d, error) == shooters_edge::client::DemoRead::frame)
    frames++;
  CHECK_MSG(frames > 60 && d.state.map == "arena", error + " map " + d.state.map);
  // The match on its own: begun when the status leaves standby, saved 4 s into the intermission.
  con.cvars().set("match_auto_record", "2", ge::console::Source::local);
  con.cvars().set("demo_name_pov", "{mode}_{player}_{map}", ge::console::Source::local);
  cn::info_set(shooters_edge::net::q1_join(r).end.serverinfo, "status", "Standby");
  cn::remote_match_frame(r, con, 1);
  CHECK(!r.match.running);
  cn::info_set(shooters_edge::net::q1_join(r).end.serverinfo, "status", "Countdown");
  cn::remote_match_frame(r, con, 2);
  CHECK(r.match.running && !r.file.path.empty());
  for (int f = 0; f < 30; f++) rig.frame();
  r.demo.state.intermission = true;
  cn::remote_match_frame(r, con, 3);
  CHECK(r.match.running);  // the scores still to come
  cn::remote_match_frame(r, con, 7.5);
  CHECK(!r.match.running && r.file.path.empty());
  CHECK(fs::exists(dir / "solo_window_arena.qwd"));
  // Cut short under the shortest length: not saved, kept for match_save.
  r.demo.state.intermission = false;
  cn::info_set(shooters_edge::net::q1_join(r).end.serverinfo, "status", "Standby");
  cn::remote_match_frame(r, con, 10);
  cn::info_set(shooters_edge::net::q1_join(r).end.serverinfo, "status", "10 min left");
  cn::remote_match_frame(r, con, 11);
  CHECK(r.match.running);
  cn::info_set(shooters_edge::net::q1_join(r).end.serverinfo, "status", "Standby");
  cn::remote_match_frame(r, con, 12);
  CHECK(!r.match.running && r.match.waiting);
  CHECK(!fs::exists(dir / "solo_window_arena_2.qwd"));
  for (const std::string& said : shooters_edge::client::match_auto_save(r.match))  // match_save
    con.print(said);
  CHECK(fs::exists(dir / "solo_window_arena_2.qwd"));
  ge::test::clear_dir(dir);
}

TEST(rate_colours_and_password_changed_while_joined_are_told_the_server) {
  Rig rig;
  CHECK(rig.start());
  CHECK(rig.join());
  std::map<std::string, std::string> settings = {
      {"rate", "25000"}, {"topcolor", "0"}, {"bottomcolor", "0"}, {"password", ""}};
  rig.remote.setting = [&settings](const std::string& name) {
    const auto it = settings.find(name);
    return it == settings.end() ? std::string() : it->second;
  };
  for (int f = 0; f < 5; f++) rig.frame();
  settings["rate"] = "9000";
  settings["topcolor"] = "4";
  settings["bottomcolor"] = "12";
  settings["password"] = "door";
  for (int f = 0; f < 40; f++) rig.frame();
  const cn::QwClient* me = nullptr;
  for (const cn::QwClient& c : rig.server.clients)
    if (c.state == cn::ConnState::spawned) me = &c;
  CHECK(me != nullptr);
  if (me == nullptr) return;
  namespace ip = ge::classic::protocol;
  CHECK_MSG(ip::info_get(me->userinfo, "rate") == "9000", me->userinfo);
  CHECK_MSG(ip::info_get(me->userinfo, "topcolor") == "4", me->userinfo);
  CHECK_MSG(ip::info_get(me->userinfo, "bottomcolor") == "12", me->userinfo);
  CHECK(shooters_edge::net::q1_join(rig.remote).end.cfg.password == "door");
}

TEST(a_word_the_window_does_not_know_goes_to_the_quakeworld_server_joined) {
  Rig rig;
  CHECK(rig.start());
  CHECK(rig.join());
  CHECK(cn::remote_rules_word(rig.remote, "kill"));
  CHECK(cn::remote_rules_word(rig.remote, "pause"));
  CHECK(!cn::remote_rules_word(rig.remote, "nonsense"));  // Quake's client keeps an unknown word
  cn::remote_disconnect(rig.remote);
  CHECK(!cn::remote_rules_word(rig.remote, "kill"));  // not joined: the window says so itself
}

// The console's foot while joining: the file coming with its share and size, then the level
// loading, then nothing once playing (or never joined).
TEST(the_consoles_foot_says_what_is_coming_while_a_game_is_joined) {
  cn::Remote r;
  double share = 0;
  CHECK(cn::remote_foot(r, share).empty() && share < 0);  // not joined
  r.active = true;
  r.joined = &shooters_edge::net::q1_net_module;  // a QuakeWorld server joined
  shooters_edge::net::q1_join(r).end.stage = cn::ClientStage::signon;
  shooters_edge::net::q1_join(r).end.dl.active = true;
  shooters_edge::net::q1_join(r).end.dl.name = "maps/dm2.bsp";
  shooters_edge::net::q1_join(r).end.dl.percent = 40;
  shooters_edge::net::q1_join(r).end.dl.size = 90 * 1024;
  CHECK(cn::remote_foot(r, share) == "maps/dm2.bsp" && share == 0.4);
  shooters_edge::net::q1_join(r).end.dl.chunked = true;  // chunked: the share of the chunks held
  shooters_edge::net::q1_join(r).end.dl.have = {true, false, false, false};
  CHECK(cn::remote_foot(r, share) == "maps/dm2.bsp" && share == 0.25);
  shooters_edge::net::q1_join(r).end.dl.active = false;
  r.demo.state.map = "dm2";
  CHECK(cn::remote_foot(r, share) == "Loading dm2..." && share < 0);
  shooters_edge::net::q1_join(r).end.stage = cn::ClientStage::active;
  CHECK(cn::remote_foot(r, share).empty());
}

// While a server is joined and a file comes, the console covers the screen with the file and its
// share on the foot (the bar and the percentage drawn after the name); once in, it lets go.
TEST(the_console_covers_the_screen_while_a_joined_server_s_files_come) {
  ge::console::Console con;
  ge::console::ConsoleView view(con);
  cn::Remote r;
  r.active = true;
  r.joined = &shooters_edge::net::q1_net_module;  // a QuakeWorld server joined
  shooters_edge::net::q1_join(r).end.stage = cn::ClientStage::signon;
  shooters_edge::net::q1_join(r).end.dl.active = shooters_edge::net::q1_join(r).end.dl.chunked =
      true;
  shooters_edge::net::q1_join(r).end.dl.name = "maps/aerowalk.bsp";
  shooters_edge::net::q1_join(r).end.dl.have = {true, true, false, false, false};
  cn::remote_console_foot(r, view);
  CHECK_MSG(
      view.full() && view.foot() == "maps/aerowalk.bsp" && view.foot_progress() == 0.4,
      view.foot() + " " + std::to_string(view.foot_progress()) + " " + std::to_string(view.full()));
  view.set_full(false);  // the game's own start ends meanwhile and lets the console go
  cn::remote_console_foot(r, view);
  CHECK(view.full());
  shooters_edge::net::q1_join(r).end.dl.active = false;
  shooters_edge::net::q1_join(r).end.stage = cn::ClientStage::active;
  cn::remote_console_foot(r, view);
  CHECK(!view.full() && view.foot().empty() && view.foot_progress() < 0);
}

// The file coming is kept with its bytes, its size and the time since it was first seen, for the
// words drawn over the console, in a QuakeWorld and a Quake II join alike.
TEST(a_file_coming_while_joining_is_told_with_its_bytes_and_how_long_it_has_taken) {
  ge::console::Console con;
  ge::console::ConsoleView view(con);
  cn::Remote r;
  r.active = true;
  r.server_name = "arena";
  r.joined = &cn::q1_net_module;
  cn::QwClientEnd& qw = cn::q1_join(r).end;
  qw.stage = cn::ClientStage::signon;
  r.now_us = 5'000'000;
  cn::remote_console_foot(r, view);
  CHECK(!r.coming);
  qw.dl.active = true;
  qw.dl.name = "maps/dm2.bsp";
  qw.dl.bytes.resize(20480);
  qw.dl.percent = 25;  // blocks tell a share, no size
  cn::remote_console_foot(r, view);
  CHECK(r.coming && r.coming->for_s == 0 && r.coming->server == "arena");
  r.now_us += 3'000'000;
  qw.dl.bytes.resize(40960);
  qw.dl.percent = 50;
  cn::remote_console_foot(r, view);
  CHECK(r.coming && r.coming->file == "maps/dm2.bsp" && r.coming->for_s == 3);
  CHECK(r.coming && r.coming->got == 40960 && r.coming->size == 81108);
  qw.dl.name = "progs/v_nail.mdl";  // the next file has its own clock
  qw.dl.chunked = true;
  qw.dl.size = 3000;
  qw.dl.have = {true, true, true};
  cn::remote_console_foot(r, view);
  CHECK(r.coming && r.coming->for_s == 0 && r.coming->got == 3000 && r.coming->size == 3000);
  qw.stage = cn::ClientStage::active;
  cn::remote_console_foot(r, view);
  CHECK(!r.coming);

  cn::Remote two;
  two.active = true;
  two.joined = cn::net_module("q2");
  cn::Q2Remote& q2 = cn::q2_remote(two);
  q2.end = std::make_unique<cn::Q2ClientEnd>();
  q2.end->stage = cn::ClientStage::signon;
  q2.end->fetching = "maps/q2dm1.bsp";
  q2.end->fetched_bytes.resize(30000);
  q2.end->fetched_from = 10000;
  q2.end->fetched_percent = 10;
  cn::remote_console_foot(two, view);
  CHECK(two.coming && two.coming->file == "maps/q2dm1.bsp" && two.coming->got == 30000);
  CHECK(two.coming && two.coming->held == 10000 && two.coming->size == 285714);
}

TEST(net_clientport_binds_the_client_s_socket_and_moves_it_at_once) {
  // Two free ports, found by opening and closing a socket on each.
  const auto free_port = [] {
    gn::Transport probe;
    std::string why;
    if (!gn::open_udp_transport(probe, gn::ipv4(0, 0, 0, 0, 0), &why)) return uint16_t{0};
    const uint16_t port = probe.local.port;
    gn::close_transport(probe);
    return port;
  };
  const uint16_t first = free_port();
  CHECK(first != 0);
  if (first == 0) return;
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  std::string port = std::to_string(first);
  remote.setting = [&port](const std::string& name) {
    return name == "net_clientport" ? port : std::string();
  };
  std::string error;
  CHECK_MSG(cn::remote_connect(remote, "127.0.0.1:9", cn::JoinConfig{}, error), error);
  CHECK(remote.own.local.port == first && remote.port_note.empty());
  // Another program holds the next port asked for: any free port, and the player told.
  gn::Transport held;
  CHECK(gn::open_udp_transport(held, gn::ipv4(0, 0, 0, 0, 0), &error));
  port = std::to_string(held.local.port);
  std::vector<std::string> said;
  cn::remote_step(remote, 0.01, said);
  CHECK(remote.own.local.port != held.local.port && remote.own.local.port != 0);
  CHECK(std::find(said.begin(), said.end(), remote.port_note) != said.end());
  CHECK(remote.port_note.find("Couldn't open port") == 0);
  // -1: any free port, opened again at once.
  port = "-1";
  said.clear();
  cn::remote_step(remote, 0.01, said);
  CHECK(remote.own_port == -1 && remote.port_note.empty());
  cn::remote_disconnect(remote);
  gn::close_transport(held);
}

TEST(an_ipv6_server_is_joined_from_an_ipv6_socket) {
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  std::string enable = "0";  // Quake II's net_ipv6 0: IPv4 only, refused before any socket
  remote.setting = [&enable](const std::string& name) {
    return name == "net_ipv6" ? enable : std::string();
  };
  std::string error;
  CHECK(!cn::remote_connect(remote, "[::1]:27911", cn::JoinConfig{}, error));
  CHECK(error == "IPv6 is turned off; set net_ipv6 to 1 to join [::1]:27911.");
  CHECK(
      !cn::remote_connect(remote, "::1", cn::JoinConfig{}, error));  // a bare address read as IPv6
  CHECK(error == "IPv6 is turned off; set net_ipv6 to 1 to join ::1.");
  enable = "1";
  {
    gn::Transport probe;  // the rest needs IPv6 on this machine (a container may have none)
    gn::Address any;
    any.family = gn::Family::ipv6;
    if (!gn::open_udp_transport(probe, any, &error)) return;
    gn::close_transport(probe);
  }
  CHECK_MSG(cn::remote_connect(remote, "::1", cn::JoinConfig{}, error),
            error);  // the game's port added
  CHECK(remote.own_v6 && remote.own.local.family == gn::Family::ipv6);
  CHECK(remote.server.family == gn::Family::ipv6 && remote.server.port == 27910);
  CHECK_MSG(cn::remote_connect(remote, "[::1]:27911", cn::JoinConfig{}, error), error);
  CHECK(remote.server.port == 27911 && remote.own_v6);
  CHECK_MSG(cn::remote_connect(remote, "127.0.0.1:9", cn::JoinConfig{}, error),
            error);  // IPv4 again
  CHECK(!remote.own_v6 && remote.own.local.family == gn::Family::ipv4);
  cn::remote_disconnect(remote);
}

TEST(a_server_with_another_version_of_its_map_is_joined_with_its_version_kept_beside_ours) {
  // The server plays version 1 of arena and checks the map; the window holds version 2. It is
  // dropped with the server's reason, joins again at once, fetches the server's version, keeps it
  // hidden beside its own (never over it), draws it and plays. The next join to that server sends
  // the kept version first and is let in at once.
  const std::vector<uint8_t> theirs = map_version(1), ours = map_version(2);
  const std::string map = "maps/arena.bsp";
  std::map<std::string, std::vector<uint8_t>> kept;  // the window's hidden versions
  std::string drawn = "-";
  std::optional<uint32_t> took;
  const auto setup = [&](Rig& rig) {
    rig.serve = [&](cn::ServerConfig& sc) {
      sc.map_check = true;
      sc.read_file = [&](const std::string& path, std::vector<uint8_t>* out) {
        if (path != map) return false;
        *out = theirs;
        return true;
      };
    };
    rig.join_with = [&](cn::ClientConfig& cc) {
      cc.read_file = [&](const std::string&, const std::string& path) {
        return path == map ? ours : std::vector<uint8_t>{};
      };
      cc.fetch_content = false;  // only the map's versions here
      cc.map_versions = [&](const std::string&) {
        return std::vector<std::pair<std::string, std::vector<uint8_t>>>(kept.begin(), kept.end());
      };
      cc.keep_version = [&](const std::string& m, uint32_t sum, const std::vector<uint8_t>& b) {
        const std::string path = "maps/versions/arena." + std::to_string(sum) + ".bsp";
        CHECK(m == map);
        kept[path] = b;
        return path;
      };
      cc.use_map = [&](const std::string&, const std::string& version) { drawn = version; };
      cc.remembered = [&](const std::string&) { return took; };
      cc.keep_choice = [&](const std::string&, const std::string&, uint32_t sum) { took = sum; };
    };
  };
  {
    Rig rig;
    setup(rig);
    CHECK(rig.start());
    CHECK_MSG(rig.join(), "the window never played on the server");
    CHECK_MSG(said_has(rig.said, "plays another version of arena"), "no word of the version");
    CHECK(kept.size() == 1 && kept.begin()->second == theirs);
    CHECK(!kept.empty() && drawn == kept.begin()->first);
    const cn::MapChecksums sums = cn::map_checksums(theirs);
    CHECK(took && *took == cn::sent_checksum(map, sums));
  }
  {
    Rig rig;
    setup(rig);
    CHECK(rig.start());
    CHECK_MSG(rig.join(), "the window never played on the server the second time");
    CHECK_MSG(!said_has(rig.said, "plays another version"), "joined again a second time");
    CHECK(kept.size() == 1 && drawn == kept.begin()->first);  // size first: never read empty
  }
}

TEST(a_refused_map_with_no_other_version_to_fetch_is_told_in_plain_words) {
  // The server will not hand out its map (none to read for a download): the window stops after the
  // refusal and says why in a player's words, the server's own reason kept.
  Rig rig;
  rig.serve = [&](cn::ServerConfig& sc) {
    sc.map_check = true;
    sc.allow_download = false;
    sc.read_file = [&](const std::string& path, std::vector<uint8_t>* out) {
      if (path != "maps/arena.bsp") return false;
      *out = map_version(1);
      return true;
    };
  };
  rig.join_with = [&](cn::ClientConfig& cc) {
    cc.read_file = [](const std::string&, const std::string& path) {
      return path == "maps/arena.bsp" ? map_version(2) : std::vector<uint8_t>{};
    };
    cc.fetch_content = false;
  };
  CHECK(rig.start());
  for (int f = 0; f < 800 && rig.remote.active; f++) rig.frame();
  CHECK(!rig.remote.active);
  CHECK_MSG(said_has(rig.said, "plays another version of arena than yours"), "no plain words");
  CHECK_MSG(said_has(rig.said, "ask the people who run the server"), "nothing he can do about it");
}

TEST(a_version_the_server_does_not_hand_out_comes_from_the_players_map_sites) {
  // The server plays version 1 and hands nothing out; the first site holds version 3, the second
  // the server's. The first is passed over, the second kept beside the window's own and played.
  // The sites are only asked where a loopback socket opens.
  const std::vector<uint8_t> theirs = map_version(1);
  gn::FileServer sites;
  std::string error;
  const auto site_file = [&](const std::string& path, std::vector<uint8_t>& out) {
    if (path == "old/arena.bsp") out = map_version(3);
    if (path == "new/arena.bsp") out = theirs;
    return !out.empty();
  };
  if (!gn::file_server_open(sites, gn::loopback_v4(0), {}, site_file, error))
    ge::test::skip("no loopback TCP socket here: " + error);
  const std::string host = "http://127.0.0.1:" + std::to_string(sites.listener.local.port) + "/";
  for (const bool have_own : {true, false}) {
    Rig rig;
    std::map<std::string, std::vector<uint8_t>> kept;
    rig.serve = [&](cn::ServerConfig& sc) {
      sc.map_check = true;
      sc.allow_download = false;
      sc.read_file = [&](const std::string& path, std::vector<uint8_t>* out) {
        if (path != "maps/arena.bsp") return false;
        *out = theirs;
        return true;
      };
    };
    rig.join_with = [&](cn::ClientConfig& cc) {
      cc.map_sources = host;
      cc.map_sources.append("old/ ").append(host).append("new/");
      cc.read_file = [&](const std::string&, const std::string& path) {
        if (path != "maps/arena.bsp") return std::vector<uint8_t>{};
        return have_own ? map_version(2) : kept[path];  // else what a site gave
      };
      cc.keep_version = [&](const std::string&, uint32_t, const std::vector<uint8_t>& b) {
        kept["version"] = b;
        return std::string("maps/versions/arena.1.bsp");
      };
      cc.keep_file = [&](const std::string&, const std::string& path, const std::vector<uint8_t>& b,
                         const ge::vfs::ArchiveOrigin*) { kept[path] = b; };
    };
    CHECK(rig.start());
    const auto playing = [&] {
      return shooters_edge::net::q1_join(rig.remote).end.stage == cn::ClientStage::active;
    };
    for (int f = 0; f < 4000 && rig.remote.active && !playing(); f++) {
      rig.frame();
      gn::file_server_step(sites, static_cast<double>(rig.now) * 1e-6);
    }
    std::string all;
    for (const std::string& line : rig.said) all += line + "\n";
    CHECK_MSG(rig.remote.active && playing(), all);
    CHECK_MSG(said_has(rig.said, "another version"), all);
    CHECK(kept["version"] == theirs);
    CHECK(kept["maps/arena.bsp"].empty() == have_own);  // his own copy is never written over
  }
  gn::file_server_close(sites);
}

TEST(a_page_asks_its_hub_for_the_version_a_refusal_named) {
  Rig rig;
  const std::vector<uint8_t> theirs = map_version(1);
  std::string asked;
  rig.serve = [&](cn::ServerConfig& sc) {
    sc.map_check = true;
    sc.allow_download = false;
    sc.read_file = [&](const std::string& path, std::vector<uint8_t>* out) {
      if (path != "maps/arena.bsp") return false;
      *out = theirs;
      return true;
    };
  };
  rig.join_with = [&](cn::ClientConfig& cc) {
    cc.read_file = [](const std::string&, const std::string& path) {
      return path == "maps/arena.bsp" ? map_version(2) : std::vector<uint8_t>{};
    };
    cc.version_from = [&](const std::string& map, uint32_t want) {
      asked = map;  // the hub knows it by its second checksum only
      const bool known = want == shooters_edge::net::map_checksums(theirs).played;
      return known ? theirs : std::vector<uint8_t>{};
    };
  };
  CHECK(rig.start());
  for (int f = 0; f < 800 && rig.remote.active && !said_has(rig.said, "playing on"); f++)
    rig.frame();
  CHECK_MSG(rig.remote.active && said_has(rig.said, "playing on"), "never joined");
  std::string all;
  for (const std::string& line : rig.said) all.append(line).append("\n");
  CHECK_MSG(asked == "arena", "asked for '" + asked + "'\n" + all);
}

TEST(each_game_has_its_own_map_sites_from_the_start) {
  const auto sites = [](void (*own)(ge::console::Console&)) {
    ge::console::Console con;
    shooters_edge::net::add_download_cvars(con);
    if (own != nullptr) {
      con.cvars().set_layer("game");
      own(con);
    }
    const ge::console::Cvar* v = con.cvars().find("cl_map_sources");
    CHECK(v != nullptr);
    return v != nullptr ? ge::shooter::read_map_repos(v->value)
                        : std::vector<ge::shooter::MapRepo>{};
  };
  CHECK(sites(nullptr).empty());  // a game that names none asks nobody
  CHECK(sites(shooters_edge::client::add_q1_net_cvars).size() == 3);
  CHECK(sites(shooters_edge::client::add_q2_net_cvars).size() == 3);
  const auto q3 = sites(shooters_edge::client::add_q3_net_cvars);
  CHECK(q3.size() == 1 && q3[0].by_name);
}

// A server that turns the window away before it ever joined (here: a password it was not given)
// is told as a join that failed, never as a drop.
TEST(a_server_that_refuses_the_join_is_told_as_one_never_joined) {
  Rig rig;
  rig.serve = [](cn::ServerConfig& sc) { sc.password = "door"; };
  CHECK(rig.start());
  for (int f = 0;
       f < 400 && shooters_edge::net::q1_join(rig.remote).end.stage != cn::ClientStage::dropped;
       f++)
    rig.frame();
  rig.frame();
  std::string all;
  for (const std::string& line : rig.said) all += line + "\n";
  CHECK_MSG(said_has(rig.said, "couldn't join") && said_has(rig.said, "requires a password"), all);
  CHECK_MSG(!said_has(rig.said, "dropped by"), all);
}

TEST(connect_reads_the_windows_files_as_they_are_when_the_join_needs_them) {
  // `+connect` on the command line joins before the window has wired its files: the join reads
  // them at the moment it needs them, not as they were when it began.
  ge::console::Console con;
  cn::Remote r;
  cn::add_remote_commands(con, r);
  con.execute("connect 127.0.0.1:27599", ge::console::Source::local);
  CHECK(r.active);
  r.read_file = [](const std::string&, const std::string& path) {
    return path == "progs/player.mdl" ? std::vector<uint8_t>{1, 2, 3} : std::vector<uint8_t>{};
  };
  CHECK(shooters_edge::net::q1_join(r).end.cfg.read_file &&
        shooters_edge::net::q1_join(r).end.cfg.read_file("", "progs/player.mdl").size() == 3);
  cn::remote_disconnect(r);
}

TEST(observe_joins_to_watch_and_leaves_the_players_own_setting) {
  ge::console::Console con;
  std::string spectator;
  con.cvars().bind(
      {.name = "spectator", .fallback = "", .help = "", .kind = ge::console::CvarKind::text},
      &spectator);
  cn::Remote r;
  cn::add_remote_commands(con, r);
  std::vector<std::string> alone;
  con.set_unknown([&](const ge::console::Args& a) {
    alone.push_back(a.raw);
    return true;
  });
  const auto run = [&](const std::string& line) {
    con.execute(line, ge::console::Source::local);
    return shooters_edge::net::q1_join(r).end.cfg.spectator;
  };
  CHECK(!run("connect 127.0.0.1:27599"));
  CHECK(run("observe 127.0.0.1:27599"));
  CHECK(r.asked == std::string("observe 127.0.0.1:27599"));
  CHECK(spectator.empty());
  CHECK(run("reconnect"));                // comes back to watch
  CHECK(!run("spectator 0; reconnect"));  // to play, as asked since
  CHECK(run("observe 127.0.0.1:27599"));
  CHECK(!run("spectator 0; reconnect"));
  CHECK(run("observe 127.0.0.1:27599"));
  CHECK(!run("connect 127.0.0.1:27599"));
  // A password for the spectators, kept in the setting, is still sent.
  CHECK(run("spectator hush; observe 127.0.0.1:27599"));
  CHECK(shooters_edge::net::q1_join(r).end.cfg.spectator_password == std::string("hush"));
  // Alone it is the server's own word.
  run("observe");
  CHECK(alone == std::vector<std::string>{"observe"});
  cn::remote_disconnect(r);
}

TEST(a_map_the_window_lacks_is_fetched_before_it_asks_to_spawn) {
  // The server's map is not in the window's files: the window fetches it after the lists and
  // before `prespawn`, so the map's checksum it sends is the server's and it is let in.
  Rig rig;
  rig.serve = [](cn::ServerConfig& sc) {
    sc.map_check = true;
    sc.read_file = [](const std::string& path, std::vector<uint8_t>* out) {
      if (path != "maps/arena.bsp") return false;
      *out = map_version(1);
      return true;
    };
  };
  std::vector<std::string> fetched;
  rig.join_with = [&](cn::ClientConfig& cc) {
    cc.read_file = [&](const std::string&, const std::string& path) {
      for (const std::string& f : fetched)
        if (f == path) return map_version(1);
      return std::vector<uint8_t>{};
    };
    cc.keep_file = [&](const std::string&, const std::string& path, const std::vector<uint8_t>&,
                       const ge::vfs::ArchiveOrigin*) { fetched.push_back(path); };
  };
  CHECK(rig.start());
  CHECK_MSG(rig.join(), "the window never played on the server");
  CHECK(shooters_edge::net::q1_join(rig.remote).end.downloaded.count("maps/arena.bsp") == 1);
  CHECK(!said_has(rig.said, "another version"));
}

// A file fetched out of one of the server's archives: the server tells its archive first (svc 123,
// the client's alone) and the window's reader, which draws the stream, never sees it, so the join
// goes on to the map instead of dropping at sign-on on a message it does not know.
TEST(a_file_fetched_out_of_the_server_s_archive_never_drops_the_join) {
  Rig rig;
  rig.serve = [](cn::ServerConfig& sc) {
    sc.map_check = true;
    sc.read_file = [](const std::string& path, std::vector<uint8_t>* out) {
      if (path != "maps/arena.bsp") return false;
      *out = map_version(1);
      return true;
    };
    sc.file_origin = [](const std::string&, ge::vfs::ArchiveOrigin* o) {
      *o = {"pak1.pak", "id1", 3, 1, 4096, 12, 4000};
      return true;
    };
  };
  std::vector<std::string> fetched;
  bool told_origin = false;
  rig.join_with = [&](cn::ClientConfig& cc) {
    cc.read_file = [&](const std::string&, const std::string& path) {
      for (const std::string& f : fetched)
        if (f == path) return map_version(1);
      return std::vector<uint8_t>{};
    };
    cc.keep_file = [&](const std::string&, const std::string& path, const std::vector<uint8_t>&,
                       const ge::vfs::ArchiveOrigin* origin) {
      fetched.push_back(path);
      told_origin = told_origin || (origin != nullptr && origin->archive == "pak1.pak");
    };
  };
  CHECK(rig.start());
  CHECK_MSG(rig.join(), "the window never played on the server");
  CHECK(shooters_edge::net::q1_join(rig.remote).end.downloaded.count("maps/arena.bsp") == 1);
  CHECK(told_origin);
  CHECK(!said_has(rig.said, "not one this reader knows"));
}

// The server changes map while the window plays: it is told the map is changing, signs on again
// and draws the new level, and its prediction and the correction it smooths start over on that
// level, nothing predicted through the old one: walking there, each prediction
// lands where the server later puts the player, and the first one is not eased in from the old
// level's place.
TEST(a_map_change_on_the_server_joined_starts_the_window_s_prediction_over) {
  Rig rig;
  rig.latency_ms = 50;
  CHECK(rig.start());
  CHECK(rig.join());
  const std::vector<sh::BrushModel> models = sv::arena_models();
  cn::remote_world(rig.remote, &models);
  rig.remote.view = {0, 30, 0};
  for (int f = 0; f < 77; f++) {  // a second's run on the first level
    rig.remote.hands.forward = 400;
    rig.frame();
  }
  CHECK(rig.remote.predicted);
  const int levels_before = rig.remote.levels;

  // The next map, made as a server makes it, and the endpoint moved onto it.
  std::string error;
  sv::QcServerOptions so;
  so.loop.max_edicts = 1024;
  std::unique_ptr<sv::QcServer> next = sv::make_qc_server(rig.progs, so, error);
  CHECK_MSG(next != nullptr, error);
  if (next == nullptr) return;
  sv::MapSpec map;
  map.name = "arena";
  map.models = models;
  map.entities = sv::kArenaEntities;
  CHECK_MSG(sv::load_map(*next, map, error), error);
  const sv::RulesRunner next_rules = sv::qc_runner_over(*next);
  CHECK_MSG(cn::qw_change(rig.server, next_rules, error), error);

  // Until the window has the new level, no frame of it is predicted through the old one.
  bool level = false, predicted_between = false;
  for (int f = 0; f < 800 && !(level && shooters_edge::net::q1_join(rig.remote).end.stage ==
                                            cn::ClientStage::active);
       f++) {
    if (rig.frame() == cn::RemoteStep::new_level) {
      level = true;
      cn::remote_world(rig.remote, &models);  // as the window hands the level it loaded
    } else if (!level && rig.remote.predicted) {
      predicted_between = rig.remote.demo.state.levels != rig.remote.levels;
    }
  }
  CHECK_MSG(level, "the window never drew the server's next level");
  CHECK(shooters_edge::net::q1_join(rig.remote).end.stage == cn::ClientStage::active);
  CHECK(rig.remote.levels > levels_before);
  CHECK_MSG(!predicted_between, "a frame of the new level was predicted through the old one");

  // On the new level: the eye starts at the server's place and each prediction meets the server.
  const int slot = shooters_edge::net::q1_join(rig.remote).end.playernum;
  std::vector<sh::Vec3f> predicted(1 << 16);
  std::vector<bool> kept(1 << 16, false);
  int compared = 0;
  float worst = 0, first_gap = -1;
  for (int f = 0; f < 2 * 77; f++) {
    rig.remote.hands.forward = 400;
    rig.remote.hands.side = f % 77 < 30 ? 200 : 0;
    rig.frame();
    if (!rig.remote.predicted) continue;
    const cn::QwClientEnd& c = shooters_edge::net::q1_join(rig.remote).end;
    if (first_gap < 0) first_gap = sh::length(rig.remote.demo.state.eye - rig.remote.prediction);
    const uint32_t newest = c.ch.outgoing_sequence - 1;
    predicted[newest & 0xffff] = rig.remote.prediction;
    kept[newest & 0xffff] = true;
    const uint32_t acked = c.ch.incoming_acknowledged;
    if (kept[acked & 0xffff]) {
      worst = std::fmax(worst, sh::length(predicted[acked & 0xffff] - c.players[slot].origin));
      compared++;
    }
  }
  CHECK_MSG(compared > 60, "predictions compared on the new level: " + std::to_string(compared));
  CHECK_MSG(worst < 1, "a prediction on the new level missed by " + std::to_string(worst));
  // The eye is the prediction raised to the view's height: no correction carried over the change.
  CHECK_MSG(first_gap >= 0 && first_gap < 40, "the first drawn eye on the new level was " +
                                                  std::to_string(first_gap) +
                                                  " units off the prediction");
}

TEST(a_join_that_brings_no_reader_sends_the_checksum_of_the_remotes_own_map) {
  // The caller wires its files to the Remote alone. The map's checksum still goes to the server,
  // which here plays another version and says so; a client that sends 0 is dropped by most servers
  // that check maps, and let in by ours, so only a server told a real checksum answers this.
  Rig rig;
  rig.serve = [](cn::ServerConfig& sc) {
    sc.map_check = true;
    sc.allow_download = false;
    sc.read_file = [](const std::string& path, std::vector<uint8_t>* out) {
      if (path != "maps/arena.bsp") return false;
      *out = map_version(1);
      return true;
    };
  };
  rig.join_with = [](cn::ClientConfig& cc) { cc.fetch_content = false; };
  rig.remote.read_file = [](const std::string&, const std::string& path) {
    return path == "maps/arena.bsp" ? map_version(2) : std::vector<uint8_t>{};
  };
  CHECK(rig.start());
  for (int f = 0; f < 800 && rig.remote.active; f++) rig.frame();
  CHECK_MSG(said_has(rig.said, "plays another version of arena than yours"), "no checksum sent");
}
