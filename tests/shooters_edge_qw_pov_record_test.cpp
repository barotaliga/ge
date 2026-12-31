// Tests: every player's own client recording written by the server (sv_demo_pov,
// games/shooters_edge/games/q1/net/qw_pov_record.hpp) over engine/net's simulated network: two
// scripted clients record their own games from before they connect while the server writes one file
// for each; with nothing lost, every packet's bytes in the server's file are the bytes in the
// client's own, in the same order, and so are the commands; each file plays to its end in the demo
// reader. Our client sends its clock (kGeClock), so the whole file is the client's own byte for
// byte, times too, and over a link that loses packets the lost ones are left out as the client
// never had them. A classic client sends none: over a lossy link its file holds more packets than
// the client's (what was lost on the way) and still as many commands as were sent, the lost ones
// taken from the next packet.
//
// ge:summary Tests: the server's per-player recordings against the clients' own, byte for byte
// ge:keywords test sv_demo_pov pov client-recording byte-identical commands packets lost
// ge:skill net shooter testing
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/upload.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_pov_record.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"

namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace gn = ge::net;
namespace sv = shooters_edge::server;

namespace {

constexpr int kClients = 2;
constexpr int kTicks = 900;  // 13 ms each: about 12 s

// A client recording's records: each packet's bytes (header and messages) and each command's.
struct Records {
  std::vector<std::vector<uint8_t>> packets, commands;
  bool whole = true;
};

Records records_of(const std::vector<uint8_t>& f) {
  Records r;
  size_t at = 0;
  while (at < f.size()) {
    if (at + 5 > f.size()) return r.whole = false, r;
    const uint8_t kind = f[at + 4];
    at += 5;
    if (kind == 0) {
      if (at + 36 > f.size()) return r.whole = false, r;
      r.commands.emplace_back(f.begin() + static_cast<std::ptrdiff_t>(at),
                              f.begin() + static_cast<std::ptrdiff_t>(at + 36));
      at += 36;
    } else if (kind == 1) {
      if (at + 4 > f.size()) return r.whole = false, r;
      uint32_t n = 0;
      std::memcpy(&n, f.data() + at, 4);
      at += 4;
      if (at + n > f.size()) return r.whole = false, r;
      r.packets.emplace_back(f.begin() + static_cast<std::ptrdiff_t>(at),
                             f.begin() + static_cast<std::ptrdiff_t>(at + n));
      at += n;
    } else if (kind == 2) {
      at += 8;
    } else {
      return r.whole = false, r;
    }
  }
  return r;
}

struct Session {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;
  gn::SimNetwork net;
  gn::Transport st, ct[kClients];
  cn::QwServer server;
  cn::QwClientEnd c[kClients];
  cn::ClientRecorder own[kClients];
  cn::PovRecorder pov;
  int64_t now = 0;
  bool classic = false;  // clients that name none of the game's own set: no clock

  bool run(const gn::LinkConditions& link) {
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
    if (!sv::load_map(*qc, map, error)) return false;
    net = gn::make_sim_network(7, link);
    gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
    cn::ServerConfig cfg;
    cfg.unix_time = [] { return int64_t{902491200}; };
    rules = sv::qc_runner_over(*qc);
    if (!cn::qw_start(server, rules, st, cfg, error)) return false;
    cn::pov_attach(server, &pov);
    for (int i = 0; i < kClients; i++) {
      gn::open_sim_transport(ct[i], net,
                             gn::sim_address(static_cast<uint32_t>(i + 1), cn::kPortClient));
      cn::ClientConfig cc;
      cc.name = "p" + std::to_string(i);
      cc.qport = static_cast<uint16_t>(100 + i);
      cc.seed = i + 1;
      if (classic) cc.ask[cn::ExtFamily::ge] = 0;
      cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc, 0);
      cn::record_start(own[i], false);  // before anything in band has come
      own[i].start_line = ge::classic::recorded_start_line(902491200);  // as the server dates its
      c[i].record = &own[i];
    }
    for (int f = 0; f < kTicks; f++) {
      now += 13000;
      gn::sim_advance(net, now);
      cn::qw_frame(server, now);
      for (cn::QwClientEnd& k : c) cn::client_tick(k, now);
    }
    for (int i = 0; i < kClients; i++) cn::record_stop(own[i]);
    for (int f = 0; f < 20; f++) {  // their last moves (and the clock in them) on the way in
      now += 13000;
      gn::sim_advance(net, now);
      cn::qw_frame(server, now);
    }
    cn::qw_shutdown(server, "server shutdown\n");
    return pov.files == kClients;
  }

  const cn::PovFile* file_of(int slot) const {
    for (const cn::PovFile& f : pov.finished)
      if (f.slot == slot) return &f;
    return nullptr;
  }
};

}  // namespace

TEST(with_nothing_lost_the_server_s_file_holds_the_client_s_own_packets_and_commands) {
  auto s = std::make_unique<Session>();
  CHECK(s->run(gn::LinkConditions{}));
  for (int i = 0; i < kClients; i++) {
    // The client's slot, from the files' names: the server named each after its player.
    const cn::PovFile* f = nullptr;
    for (const cn::PovFile& p : s->pov.finished)
      if (p.name.find("_pov-p" + std::to_string(i) + ".qwd") != std::string::npos) f = &p;
    CHECK_MSG(f != nullptr, "no file for p" + std::to_string(i));
    if (f == nullptr) continue;
    const Records mine = records_of(s->own[i].bytes);
    const Records its = records_of(f->bytes);
    CHECK(mine.whole && its.whole);
    CHECK_MSG(mine.packets.size() > 200, "client packets: " + std::to_string(mine.packets.size()));
    // With the client's clock: the whole file, times included, is the client's own.
    CHECK(f->clocked);
    CHECK_MSG(f->bytes == s->own[i].bytes, "files differ: " + std::to_string(f->bytes.size()) +
                                               " bytes against the client's " +
                                               std::to_string(s->own[i].bytes.size()));
    CHECK(f->lost == 0 && f->late == 0);
    CHECK(its.packets.size() == mine.packets.size());
    size_t same = 0;
    for (size_t k = 0; k < mine.packets.size() && k < its.packets.size(); k++)
      same += mine.packets[k] == its.packets[k] ? 1 : 0;
    CHECK_MSG(same == mine.packets.size(), "packets alike: " + std::to_string(same) + " of " +
                                               std::to_string(mine.packets.size()));
    size_t cmds = 0;
    for (size_t k = 0; k < mine.commands.size() && k < its.commands.size(); k++)
      cmds += mine.commands[k] == its.commands[k] ? 1 : 0;
    CHECK_MSG(mine.commands.size() > 200,
              "client commands: " + std::to_string(mine.commands.size()));
    CHECK_MSG(cmds + 1 >= mine.commands.size(), "commands alike: " + std::to_string(cmds) + " of " +
                                                    std::to_string(mine.commands.size()));
    // It plays to its end.
    cl::Demo d;
    std::string error;
    CHECK_MSG(cl::open_demo(f->bytes, d, error), error);
    int64_t frames = 0;
    for (;;) {
      const cl::DemoRead st = cl::next_frame(d, error);
      CHECK_MSG(st != cl::DemoRead::error, error);
      if (st != cl::DemoRead::frame) break;
      frames++;
    }
    CHECK_MSG(frames > 200, "frames: " + std::to_string(frames));
  }
}

TEST(over_a_lossy_link_the_client_s_clock_leaves_out_what_never_came) {
  gn::LinkConditions bad;
  bad.loss = 0.05;
  auto s = std::make_unique<Session>();
  CHECK(s->run(bad));
  for (int i = 0; i < kClients; i++) {
    const cn::PovFile* f = nullptr;
    for (const cn::PovFile& p : s->pov.finished)
      if (p.name.find("_pov-p" + std::to_string(i) + ".qwd") != std::string::npos) f = &p;
    CHECK(f != nullptr);
    if (f == nullptr) continue;
    CHECK_MSG(f->lost > 10, "lost: " + std::to_string(f->lost));
    CHECK_MSG(f->bytes == s->own[i].bytes, "files differ: " + std::to_string(f->bytes.size()) +
                                               " bytes against the client's " +
                                               std::to_string(s->own[i].bytes.size()));
  }
}

TEST(over_a_lossy_link_a_classic_client_s_file_keeps_every_command_sent) {
  gn::LinkConditions bad;
  bad.loss = 0.05;
  auto s = std::make_unique<Session>();
  s->classic = true;
  CHECK(s->run(bad));
  for (int i = 0; i < kClients; i++) {
    const cn::PovFile* f = nullptr;
    for (const cn::PovFile& p : s->pov.finished)
      if (p.name.find("_pov-p" + std::to_string(i) + ".qwd") != std::string::npos) f = &p;
    if (f == nullptr) continue;
    const Records mine = records_of(s->own[i].bytes);
    const Records its = records_of(f->bytes);
    CHECK(its.packets.size() > mine.packets.size());  // what never reached him is in it
    // Each command he sent is there (the file starts with his first move the server read).
    CHECK(its.commands.size() + 2 >= mine.commands.size());
    CHECK(f->commands_unknown < 10);
  }
}

TEST(sv_demo_pov_writes_each_player_s_file_into_the_demo_folder_s_pov_folder) {
  CHECK(cn::qw_game().demo_pov != nullptr);  // the server core's sv_demo_pov drives it
  cn::QwServer s;
  CHECK(s.pov == nullptr);  // off: nothing
  const std::filesystem::path root = std::filesystem::temp_directory_path() / "ge_pov_test_folder";
  std::filesystem::remove_all(root);
  cn::qw_pov_set(s, true, (root / "demos" / "pov").string());
  CHECK(s.pov != nullptr && s.pov->dir == (root / "demos" / "pov").string());
  if (s.pov == nullptr) return;
  // A connection's file, ended: on disk under demo_name_pov, the teams as they stand.
  s.cfg.unix_time = [] { return int64_t{902491200}; };  // 1998-08-07 12:00 UTC
  s.serverinfo = "\\teamplay\\2";
  const char* const people[][2] = {
      {"Mr. Fixit", "red"}, {"ann", "red"}, {"bob", "blue"}, {"cid", "blue"}};
  for (int k = 0; k < 4; k++) {
    cn::QwClient& c = s.clients[3 + k];
    c.state = cn::ConnState::connected;
    c.name = people[k][0];
    c.userinfo = std::string("\\team\\") + people[k][1];
    c.userid = 9 + k;
  }
  s.clients[7].state = cn::ConnState::connected;  // a spectator: on no side
  s.clients[7].name = "eye";
  s.clients[7].spectator = true;
  const uint8_t packet[10] = {1, 0, 0, 0, 0, 0, 0, 0, cn::svc::nop, cn::svc::nop};
  cn::pov_sent(*s.pov, s, 3, packet, sizeof packet);
  cn::pov_end(*s.pov, s, 3);
  CHECK(s.pov->files == 1 && s.pov->errors.empty());
  std::vector<std::string> names;
  for (const auto& e : std::filesystem::directory_iterator(root / "demos" / "pov"))
    if (e.path().extension() == ".qwd")  // the .ged beside it is the demo master's (M89b)
      names.push_back(e.path().filename().string());
  // The date is the server's local one: 1998-08-07, or a day either side far from UTC.
  const std::string tail = "_red_vs_blue_2on2_pov-Mr._Fixit.qwd";
  CHECK_MSG(names.size() == 1 && names[0].rfind("1998-08-0", 0) == 0 &&
                names[0].size() == 10 + tail.size() && names[0].compare(10, tail.size(), tail) == 0,
            names.empty() ? std::string() : names[0]);
  // The server's own template, and a taken name numbered.
  s.pov->name_template = "{mode}_{player}";
  for (int k = 0; k < 2; k++) {
    cn::pov_sent(*s.pov, s, 4, packet, sizeof packet);
    cn::pov_end(*s.pov, s, 4);
    s.clients[4].userid++;
  }
  CHECK(std::filesystem::exists(root / "demos" / "pov" / "2on2_ann.qwd"));
  CHECK(std::filesystem::exists(root / "demos" / "pov" / "2on2_ann_2.qwd"));
  // Turned off with a file open: that file ends there, and every file is still due to the master.
  cn::pov_sent(*s.pov, s, 5, packet, sizeof packet);
  cn::qw_pov_set(s, false, "");
  CHECK(s.pov == nullptr);
  CHECK(std::filesystem::exists(root / "demos" / "pov" / "2on2_bob.qwd"));
  int due = 0;
  for (std::string p; cn::qw_pov_take(&s, p);) due++;
  CHECK_MSG(due == 4, std::to_string(due));
  std::filesystem::remove_all(root);
}

TEST(the_last_to_leave_a_duel_is_not_named_as_if_he_played_alone) {
  cn::QwServer s;
  cn::qw_pov_set(s, true, "");  // kept in `finished`
  s.cfg.unix_time = [] { return int64_t{902491200}; };
  const char* const people[] = {"ann", "bob", "eye"};
  for (int k = 0; k < 3; k++) {
    s.clients[k].state = cn::ConnState::connected;
    s.clients[k].name = people[k];
    s.clients[k].userid = 9 + k;
    s.clients[k].spectator = k == 2;
  }
  const uint8_t packet[9] = {1, 0, 0, 0, 0, 0, 0, 0, cn::svc::nop};
  for (int k = 0; k < 3; k++) cn::pov_sent(*s.pov, s, k, packet, sizeof packet);
  for (const int k : {2, 0, 1}) {  // the server's stop: each gone before the next one's file ends
    cn::pov_end(*s.pov, s, k);
    s.clients[k].state = cn::ConnState::free;
  }
  const auto& f = s.pov->finished;
  CHECK(f.size() == 3);
  CHECK_MSG(f[1].name.find("_ann_vs_bob_") != std::string::npos, f[1].name);
  CHECK_MSG(f[2].name.find("_bob_vs_ann_") != std::string::npos &&
                f[2].name.find("1on1_pov-bob.qwd") != std::string::npos,
            f[2].name);
  // Another duel an hour later is its own two players'.
  s.cfg.unix_time = [] { return int64_t{902491200 + 3600}; };
  for (const int k : {0, 1}) {
    s.clients[k].state = cn::ConnState::connected;
    s.clients[k].name = k == 0 ? "cid" : "dan";
    s.clients[k].userid = 20 + k;
    cn::pov_sent(*s.pov, s, k, packet, sizeof packet);
  }
  cn::pov_end(*s.pov, s, 0);
  CHECK_MSG(f.back().name.find("_cid_vs_dan_") != std::string::npos, f.back().name);
}

TEST(each_player_s_file_is_packed_for_the_demo_master_and_answered_once) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_pov_test_master";
  std::filesystem::remove_all(dir);
  Session s;
  s.pov.dir = dir.string();
  CHECK(s.run(gn::LinkConditions{}));
  CHECK_MSG(s.pov.errors.empty(), s.pov.errors.empty() ? "" : s.pov.errors.front());
  std::vector<std::string> paths;
  for (std::string p; cn::qw_pov_take(&s.server, p);) paths.push_back(p);
  CHECK_MSG(paths.size() == kClients, std::to_string(paths.size()));
  std::string again;
  CHECK(!cn::qw_pov_take(&s.server, again));  // each one once
  for (const std::string& p : paths) {
    CHECK_MSG(std::filesystem::path(p).extension() == ".ged", p);
    std::filesystem::path qwd = p;
    CHECK_MSG(std::filesystem::exists(qwd.replace_extension(".qwd")), qwd.string());
    std::ifstream f(p, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
    std::string error;
    CHECK_MSG(ge::hub::upload_whole(bytes, error), error);
  }
  std::filesystem::remove_all(dir);
}

TEST(a_file_that_does_not_unpack_is_skipped_with_one_line) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_pov_test_refused";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  const std::string path = (dir / "broken.qwd.gz").string();
  std::ofstream(path, std::ios::binary) << "not gzip";
  shooters_edge::client::DemoDone done;
  std::string line;
  CHECK(!shooters_edge::client::demo_done_close(done, path, line));
  CHECK_MSG(line.rfind("Demo master: skipped " + path + ": ", 0) == 0, line);
  CHECK(done.refused == 1 && done.ready.empty());
  CHECK(!std::filesystem::exists(dir / "broken.ged"));
  std::filesystem::remove_all(dir);
}
