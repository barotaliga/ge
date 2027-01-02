// Tests: the classic server endpoint (games/shooters_edge/games/q1/net/qw_server.hpp) over
// engine/net's simulated network: a full signon of scripted clients under every condition preset,
// ending in play; the out-of-band answers and the rejects (full, kept slot, ruleset, lock, ip
// limit, idle, renames, challenges). tests/golden/shooters_edge_qw_server.txt holds each preset's
// digest, written by this test under GE_GOLDEN_WRITE=1 (a deliberate change rewrites it; the PR
// says why).
//
// Golden rows: <preset> <digest hex>.
//
// ge:summary Tests: classic signon under every preset, out-of-band answers, rejects
// ge:keywords test qw server signon presets out-of-band challenge reject vip ip-limit golden
// ge:skill net shooter testing

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include "check.hpp"
#include "golden.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "net/tcp_socket.hpp"
#include "net/tls_stream.hpp"
#include "quakec/file.hpp"
#include "server/web_files.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_endpoint_cfg.hpp"
#include "shooters_edge/games/q1/net/qw_trial.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge_front_env.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/partial.hpp"
#include "vfs/search.hpp"

namespace {

namespace cn = shooters_edge::net;

namespace gn = ge::net;

namespace sv = shooters_edge::server;

namespace sh = ge::shooter;

constexpr const char* kGolden = "tests/golden/shooters_edge_qw_server.txt";

bool env_set(const char* name) {
#ifdef _MSC_VER
  char* v = nullptr;
  size_t n = 0;
  const bool set = _dupenv_s(&v, &n, name) == 0 && v != nullptr;
  std::free(v);
  return set;
#else
  return std::getenv(name) != nullptr;
#endif
}

// A served arena on a clean simulated network, and a raw socket beside it.
struct Rig {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;  // over `qc`
  gn::SimNetwork net;
  gn::Transport st, raw[2];
  cn::QwServer server;
  int64_t now = 0;
  uint32_t second_node = 10;  // raw[1]'s node (9: raw[0]'s host, another port)
  double latency_ms = -1;     // the link's, one way (-1: the lan preset's)

  bool start(const cn::ServerConfig& cfg) {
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
    gn::LinkConditions lan;
    gn::conditions_preset("lan", lan);
    if (latency_ms >= 0) lan.latency_ms = latency_ms;
    net = gn::make_sim_network(1, lan);
    gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
    gn::open_sim_transport(raw[0], net, gn::sim_address(9, cn::kPortClient));
    gn::open_sim_transport(raw[1], net,
                           gn::sim_address(second_node, cn::kPortClient + (second_node == 9)));
    rules = sv::qc_runner_over(*qc);
    return cn::qw_start(server, rules, st, cfg, error);
  }
  void frame() {
    now += 13000;
    gn::sim_advance(net, now);
    cn::qw_frame(server, now);
  }
  void oob(const std::string& text, int from = 0) {
    std::string d = "\xff\xff\xff\xff" + text;
    gn::transport_send(raw[from], gn::sim_address(0, cn::kPortServer),
                       reinterpret_cast<const uint8_t*>(d.data()), d.size(), now);
  }
  // Every answer a raw socket got, the out-of-band marker stripped (the ping's has none).
  std::vector<std::string> answers(int at = 0) {
    std::vector<std::string> out;
    for (int f = 0; f < 20; f++) frame();
    uint8_t buf[2048];
    gn::Address from;
    int n;
    while ((n = gn::transport_receive(raw[at], buf, sizeof buf, from, now)) >= 0) {
      const auto size = static_cast<size_t>(n);
      const size_t skip = cn::is_out_of_band(buf, size) ? 4 : 0;
      out.emplace_back(reinterpret_cast<const char*>(buf) + skip, size - skip);
    }
    return out;
  }
};

bool any_has(const std::vector<std::string>& v, const std::string& what) {
  for (const std::string& s : v)
    if (s.find(what) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(scripted_clients_sign_on_and_play_under_every_preset) {
  std::vector<std::vector<uint64_t>> got;
  const std::vector<std::string>& presets = gn::preset_names();
  for (size_t p = 0; p < presets.size(); p++) {
    cn::TrialOptions o;
    o.preset = presets[p];
    o.clients = 3;
    o.seconds = 20;
    const cn::TrialReport r = cn::run_qw_trial(o);
    CHECK_MSG(r.ok, r.error);
    for (const cn::TrialClient& c : r.clients) {
      CHECK_MSG(c.stage == "active", o.preset + ": " + c.name + " (" + c.mode + ") ended at " +
                                         c.stage + (c.refused.empty() ? "" : ": " + c.refused) +
                                         "; next: make lab LAB=se-net ARGS=--preset=" + o.preset);
      CHECK_MSG(c.players_seen == 3, o.preset + ": " + c.name + " did not see every player");
      CHECK_MSG(c.full_frames + c.delta_frames > 0, o.preset + ": " + c.name + " got no frame");
    }
    // Every client fetched the skins it lacked of the players it knew at its skins step (lines and
    // pext agree on chunked downloads, the base-protocol client takes the classic transfer),
    // each one whole; the blue and red clients lack at least their own.
    for (const cn::TrialClient& c : r.clients)
      CHECK_MSG(c.downloads == c.files, o.preset + ": " + c.name + " fetched a damaged file");
    if (r.clients.size() == 3)
      CHECK_MSG(r.clients[1].downloads >= 1 && r.clients[2].downloads >= 1,
                o.preset + ": a skin was not downloaded");
    CHECK_MSG(r.moves > 0 && r.moves_unchecked == 0 && r.moves_bad_checksum == 0 &&
                  r.server.rejects == 0 && r.server.mod_bytes_dropped == 0,
              o.preset +
                  ": every move must be checked and right, no client refused, and every "
                  "byte the mod wrote must read as whole messages");
    got.push_back({p, r.digest});
    if (p == 0) {
      const cn::TrialReport again = cn::run_qw_trial(o);
      CHECK_MSG(again.digest == r.digest, "a classic session did not replay to the bit");
    }
  }
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream out(ge::test::root_path(kGolden));
    out << "# games/shooters_edge/games/q1/net/qw_trial.hpp's digest by preset (index into "
           "preset_names): 3 clients, 20 s, seed 1 (tests/shooters_edge_qw_server_test.cpp)\n";
    for (const auto& row : got) {
      char line[64];
      std::snprintf(line, sizeof line, "%llx %016llx\n", static_cast<unsigned long long>(row[0]),
                    static_cast<unsigned long long>(row[1]));
      out << line;
    }
    std::printf("wrote %s (%zu rows)\n", kGolden, got.size());
    return;
  }
  const auto rows = ge::test::golden_rows(kGolden);
  CHECK_MSG(rows.size() == got.size(), std::string(kGolden) + " has the wrong row count");
  for (size_t i = 0; i < rows.size() && i < got.size(); i++)
    CHECK_MSG(rows[i] == got[i], "the classic session moved off its digest under " + presets[i] +
                                     ": if meant, rewrite with GE_GOLDEN_WRITE=1 and say why; "
                                     "else compare make lab LAB=se-net runs before and after");
}

TEST(a_client_fetches_the_model_folder_it_wears_from_a_server_that_reads_it_on_demand) {
  // The first client wears `model cyborg`, `skin oni911`; the server holds that folder, the map's
  // .lit (beside the map) and .loc only on disk (read on demand) and nobody has them, so every
  // client fetches the figure, its skin, the light (as lits/arena.lit) and the place names.
  cn::TrialOptions o;
  o.clients = 2;
  o.seconds = 12;
  o.figures = true;
  const cn::TrialReport r = cn::run_qw_trial(o);
  CHECK_MSG(r.ok, r.error);
  for (const cn::TrialClient& c : r.clients) {
    CHECK_MSG(c.stage == "active", c.name + " ended at " + c.stage);
    CHECK_MSG(c.downloads == c.files, c.name + " fetched a damaged file");
    CHECK_MSG(c.downloads >= 4, c.name + " fetched " + std::to_string(c.downloads) +
                                    " files, short of the model folder, its skin and the map's "
                                    "light and place names; next: "
                                    "make lab LAB=se-net and read the downloads");
  }
}

TEST(out_of_band_answers_and_rejects) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.password = "secret";
  CHECK(rig.start(cfg));
  rig.oob("ping\n");
  rig.oob("status 23\n");
  rig.oob("getchallenge\n");
  std::vector<std::string> a = rig.answers();
  CHECK(std::find(a.begin(), a.end(), "l") != a.end());  // the ping's answer
  CHECK(any_has(a, "\\hostname\\Shooter's Edge"));       // the status
  std::string challenge;
  for (const std::string& s : a)
    if (!s.empty() && s[0] == 'c') challenge = std::string(s.c_str() + 1);
  CHECK(!challenge.empty());
  // A connect with no challenge for the address, then a wrong password.
  rig.oob("connect 28 1 12345 \"\\name\\x\"\n");
  rig.oob("connect 28 1 " + challenge + " \"\\name\\x\\password\\wrong\"\n");
  a = rig.answers();
  CHECK(any_has(a, "Bad challenge") || any_has(a, "No challenge"));
  CHECK(any_has(a, "password"));
  CHECK(rig.server.counts.rejects == 2);
  // The right password connects.
  rig.oob("connect 28 1 " + challenge + " \"\\name\\x\\password\\secret\"\n");
  a = rig.answers();
  CHECK(any_has(a, "j"));
  CHECK(cn::qw_count(rig.server, cn::ConnState::connected) == 1);
}

TEST(a_full_server_refuses_a_client) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  CHECK(rig.start(cfg));
  rig.qc->sv.set.maxclients = 1;
  for (int i = 0; i < 2; i++) {
    rig.oob("getchallenge\n", i);
    std::string challenge;
    for (const std::string& s : rig.answers(i))
      if (!s.empty() && s[0] == 'c') challenge = std::string(s.c_str() + 1);
    rig.oob("connect 28 " + std::to_string(10 + i) + " " + challenge + " \"\\name\\p" +
                std::to_string(i) + "\"\n",
            i);
    const std::vector<std::string> a = rig.answers(i);
    if (i == 1) CHECK(any_has(a, "server is full"));
  }
}

// sv_vipslots 1 on two slots: the second client is refused unless he gives a VIP password, and a
// VIP is asked no server password.
TEST(the_last_slot_is_kept_for_a_vip) {
  for (const bool vip : {false, true}) {
    auto owned = std::make_unique<Rig>();
    Rig& rig = *owned;
    rig.second_node = 9;
    cn::ServerConfig cfg;
    cfg.vip_slots = 1;
    cfg.vip_passwords = {"gold"};
    cfg.password = "door";
    CHECK(rig.start(cfg));
    rig.qc->sv.set.maxclients = 2;
    for (int i = 0; i < 2; i++) {
      rig.oob("getchallenge\n", i);
      std::string challenge;
      for (const std::string& s : rig.answers(i))
        if (!s.empty() && s[0] == 'c') challenge = std::string(s.c_str() + 1);
      const std::string pw = i == 1 && vip ? "gold" : "door";
      std::string line = "connect 28 " + std::to_string(10 + i);
      line += " " + challenge + " \"\\name\\p" + std::to_string(i);
      line += "\\password\\" + pw + "\"\n";
      rig.oob(line, i);
      const std::vector<std::string> a = rig.answers(i);
      if (i == 1) CHECK(vip != any_has(a, "server is full"));
    }
    CHECK(cn::qw_count(rig.server, cn::ConnState::connected) == (vip ? 2 : 1));
  }
}

// sv_ruleset: a newcomer on another ruleset is refused a player's seat, one on it and a spectator
// are let in, and the server info names it.
TEST(a_competition_server_refuses_a_player_on_another_ruleset) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  rig.second_node = 9;
  cn::ServerConfig cfg;
  cfg.reconnect_wait_s = 0;
  cfg.ruleset = "smackdown";
  CHECK(rig.start(cfg));
  auto connect = [&](int i, const std::string& info) {
    rig.oob("getchallenge\n", i);
    std::string challenge;
    for (const std::string& s : rig.answers(i))
      if (!s.empty() && s[0] == 'c') challenge = std::string(s.c_str() + 1);
    rig.oob("connect 28 " + std::to_string(10 + i) + " " + challenge + " \"" + info + "\"\n", i);
    return rig.answers(i);
  };
  CHECK(any_has(connect(0, "\\name\\p0"), "This server requires the smackdown ruleset."));
  CHECK(any_has(connect(0, "\\name\\p0\\*rsn\\qcon"), "requires the smackdown ruleset"));
  CHECK(!any_has(connect(0, "\\name\\p0\\*rsn\\smackdown"), "requires"));
  CHECK(!any_has(connect(1, "\\name\\w1\\spectator\\1"), "requires"));
  CHECK(cn::qw_count(rig.server, cn::ConnState::connected) == 2);
  CHECK(ge::classic::protocol::info_get(rig.server.serverinfo, "ruleset") == "smackdown");
}

// sv_locked, set by the admin while the server runs: a newcomer is refused, a client taking back
// its own seat is let in.
TEST(a_locked_server_lets_only_its_own_clients_back) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  rig.second_node = 9;
  cn::ServerConfig cfg;
  cfg.reconnect_wait_s = 0;
  CHECK(rig.start(cfg));
  auto connect = [&](int i) {
    rig.oob("getchallenge\n", i);
    std::string challenge;
    for (const std::string& s : rig.answers(i))
      if (!s.empty() && s[0] == 'c') challenge = std::string(s.c_str() + 1);
    std::string line = "connect 28 " + std::to_string(10 + i);
    line += " " + challenge + " \"\\name\\p" + std::to_string(i) + "\"\n";
    rig.oob(line, i);
    return rig.answers(i);
  };
  connect(0);
  std::string out;
  CHECK(cn::qw_admin(rig.server, "sv_locked 1", out) && rig.server.cfg.locked);
  CHECK(any_has(connect(1), "server is locked"));
  CHECK(!any_has(connect(0), "server is locked"));  // the same address and port: its seat back
  CHECK(cn::qw_count(rig.server, cn::ConnState::connected) == 1);
  CHECK(cn::qw_admin(rig.server, "sv_locked", out) && out == "\"sv_locked\" is \"1\"\n");
  CHECK(cn::qw_admin(rig.server, "sv_locked 0", out) && !rig.server.cfg.locked);
  CHECK(!any_has(connect(1), "server is locked"));
}

// sv_iplimit: a second client from the same host is refused past the limit (server/admission).
TEST(an_address_past_sv_iplimit_is_refused) {
  for (const int limit : {1, 2}) {
    auto owned = std::make_unique<Rig>();
    Rig& rig = *owned;
    rig.second_node = 9;
    cn::ServerConfig cfg;
    cfg.ip_limit = limit;
    CHECK(rig.start(cfg));
    for (int i = 0; i < 2; i++) {
      rig.oob("getchallenge\n", i);
      std::string challenge;
      for (const std::string& s : rig.answers(i))
        if (!s.empty() && s[0] == 'c') challenge = std::string(s.c_str() + 1);
      rig.oob("connect 28 " + std::to_string(10 + i) + " " + challenge + " \"\\name\\p" +
                  std::to_string(i) + "\"\n",
              i);
      const std::vector<std::string> a = rig.answers(i);
      if (i == 1) CHECK((limit == 1) == any_has(a, "Too many connections from your IP address."));
    }
    CHECK(cn::qw_count(rig.server, cn::ConnState::connected) == limit);
  }
}

// sv_idlekick_time 2: a client that presses nothing is dropped and the others told; one that keeps
// moving stays.
TEST(an_idle_client_is_dropped) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.idle.limit_s = 2;
  CHECK(rig.start(cfg));
  gn::Transport ct[2];
  auto c = std::make_unique<cn::QwClientEnd[]>(2);
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(ct[i], rig.net,
                           gn::sim_address(static_cast<uint32_t>(i + 1), cn::kPortClient));
    cn::ClientConfig cc;
    cc.name = i == 0 ? "idler" : "busy";
    cc.qport = static_cast<uint16_t>(100 + i);
    cc.seed = i + 1;
    if (i == 0) cc.script = [](int, int) { return sh::MoveCmd{}; };
    cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc, 0);
  }
  for (int f = 0; f < 1200; f++) {
    rig.frame();
    for (int i = 0; i < 2; i++) cn::client_tick(c[i], rig.now);
  }
  CHECK(c[0].stage != cn::ClientStage::active);
  CHECK_MSG(c[1].stage == cn::ClientStage::active, c[1].refused);
  bool told = false;
  for (const std::string& l : c[1].prints) told = told || l == "idler was dropped for idling.\n";
  CHECK(told);
}

// sv_idlekick_time "3 2" and sv_talkdebt 2: the idle is warned before the drop, and a third line
// at once is refused to its sender alone.
TEST(an_idle_client_is_warned_and_a_talker_told_to_wait) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.idle = {3, 2, false};
  cfg.talk_debt.limit_s = 2;
  CHECK(rig.start(cfg));
  gn::Transport ct[2];
  auto c = std::make_unique<cn::QwClientEnd[]>(2);
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(ct[i], rig.net,
                           gn::sim_address(static_cast<uint32_t>(i + 1), cn::kPortClient));
    cn::ClientConfig cc;
    cc.name = i == 0 ? "idler" : "talker";
    cc.qport = static_cast<uint16_t>(100 + i);
    cc.seed = i + 1;
    if (i == 0) cc.script = [](int, int) { return sh::MoveCmd{}; };
    cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc, 0);
  }
  auto run = [&](int frames) {
    for (int f = 0; f < frames; f++) {
      rig.frame();
      for (int i = 0; i < 2; i++) cn::client_tick(c[i], rig.now);
    }
  };
  auto heard = [&](int i, const std::string& part) {
    int n = 0;
    for (const std::string& l : c[i].prints) n += l.find(part) != std::string::npos;
    return n;
  };
  run(120);
  CHECK(c[1].stage == cn::ClientStage::active);
  for (const char* line : {"say one", "say two", "say three"}) cn::client_command(c[1], line);
  run(1000);
  CHECK(heard(1, "one") == 1 && heard(1, "three") == 0);
  CHECK(heard(1, "You are talking too much. Wait ") == 1);
  CHECK(heard(0, "You are talking too much.") == 0);
  CHECK(heard(0, "You will be dropped for idling in 2 seconds.") == 1);
  CHECK(c[0].stage != cn::ClientStage::active);
}

TEST(renames_past_the_limit_are_refused_and_the_rest_told) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.names = {2, 60, 1};  // two renames a minute, everyone told
  CHECK(rig.start(cfg));
  gn::Transport ct[2];
  auto c = std::make_unique<cn::QwClientEnd[]>(2);
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(ct[i], rig.net,
                           gn::sim_address(static_cast<uint32_t>(i + 1), cn::kPortClient));
    cn::ClientConfig cc;
    cc.name = i == 0 ? "renamer" : "watcher";
    cc.qport = static_cast<uint16_t>(100 + i);
    cc.seed = i + 1;
    cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc, 0);
  }
  auto run = [&](int frames) {
    for (int f = 0; f < frames; f++) {
      rig.frame();
      for (int i = 0; i < 2; i++) cn::client_tick(c[i], rig.now);
    }
  };
  run(300);
  CHECK(c[0].stage == cn::ClientStage::active && c[1].stage == cn::ClientStage::active);
  for (const char* name : {"one", "two", "three"}) {
    cn::client_command(c[0], std::string("setinfo name ") + name);
    run(40);
  }
  auto heard = [&](int i, const std::string& line) {
    for (const std::string& l : c[i].prints)
      if (l == line) return true;
    return false;
  };
  CHECK(heard(1, "renamer changed name to one.\n"));
  CHECK(heard(1, "one changed name to two.\n"));
  CHECK(!heard(1, "two changed name to three.\n"));
  CHECK(heard(0, "You can't change your name too often.\n"));
  bool kept = false;
  for (const cn::QwClient& k : rig.server.clients) kept = kept || k.name == "two";
  CHECK(kept);
}

TEST(clients_on_one_host_each_keep_their_own_challenge) {
  // Players behind one router (or bots from one machine): each asks for a challenge before any
  // connects, and each gets in.
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[3];
  auto c = std::make_unique<cn::QwClientEnd[]>(3);
  for (int i = 0; i < 3; i++) {
    gn::open_sim_transport(ct[i], rig.net,
                           gn::sim_address(1, static_cast<uint16_t>(cn::kPortClient + i)));
    cn::ClientConfig cc;
    cc.name = "p" + std::to_string(i);
    cc.qport = static_cast<uint16_t>(200 + i);
    cc.seed = i + 1;
    cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc, 0);
  }
  for (int f = 0; f < 600; f++) {
    rig.frame();
    for (int i = 0; i < 3; i++) cn::client_tick(c[i], rig.now);
  }
  for (int i = 0; i < 3; i++)
    CHECK_MSG(c[i].stage == cn::ClientStage::active,
              "client " + std::to_string(i) + ": " + c[i].refused);
  CHECK(rig.server.counts.rejects == 0);
}

TEST(an_address_that_asks_again_gets_the_same_challenge) {
  // A client that asked twice (its first answer read late) connects with either answer.
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  rig.oob("getchallenge\n");
  const std::vector<std::string> first = rig.answers();
  rig.oob("getchallenge\n");
  const std::vector<std::string> again = rig.answers();
  CHECK(first.size() == 1 && again.size() == 1);
  const auto value = [](const std::string& a) {
    return a.substr(0, a.find_first_not_of("c-0123456789"));
  };
  CHECK(!first.empty() && !again.empty() && value(first[0]) == value(again[0]));
  rig.oob("getchallenge\n", 1);  // another host: its own
  const std::vector<std::string> other = rig.answers(1);
  CHECK(other.size() == 1 && value(other[0]) != value(first[0]));
}

// sv_join_minping, sv_join_maxping: a newcomer's ping is the time from the challenge sent to the
// connect that brings it back. One out of the limits is told so and given no seat; a spectator
// and a VIP are let in from anywhere; with none set anyone is.
TEST(a_newcomer_whose_ping_is_out_of_the_limits_is_refused) {
  struct Case {
    double latency_ms;
    int min, max;
    const char* info;
    const char* refused;  // "": let in
  };
  const Case cases[] = {
      {100, 0, 0, "", ""},
      {100, 0, 150, "", "takes players with a ping of 150 ms or less."},
      {100, 0, 250, "", ""},
      {100, 0, 150, "\\spectator\\1", ""},
      {100, 0, 150, "\\password\\friend", ""},
      {5, 50, 0, "", "takes players with a ping of 50 ms or more."},
      {5, 0, 150, "", ""},
  };
  for (const Case& k : cases) {
    auto owned = std::make_unique<Rig>();
    Rig& rig = *owned;
    rig.latency_ms = k.latency_ms;
    cn::ServerConfig cfg;
    cfg.vip_passwords = {"friend"};
    cfg.join_ping = {k.min, k.max};
    CHECK(rig.start(cfg));
    // As a client does: the connect goes out on the frame the challenge comes in.
    rig.oob("getchallenge\n");
    std::string challenge;
    for (int f = 0; f < 60 && challenge.empty(); f++) {
      rig.frame();
      uint8_t buf[2048];
      gn::Address from;
      while (gn::transport_receive(rig.raw[0], buf, sizeof buf, from, rig.now) > 5)
        if (buf[4] == 'c') challenge = reinterpret_cast<const char*>(buf + 5);
    }
    CHECK(!challenge.empty());
    rig.oob("connect 28 10 " + challenge + " \"\\name\\x" + k.info + "\"\n");
    const std::vector<std::string> a = rig.answers();
    const std::string at = std::to_string(k.latency_ms) + " ms one way, " + std::to_string(k.min) +
                           ".." + std::to_string(k.max) + k.info;
    const bool in = cn::qw_count(rig.server, cn::ConnState::connected) == 1;
    CHECK_MSG(in == (k.refused[0] == '\0'), at);
    if (k.refused[0] != '\0') CHECK_MSG(any_has(a, k.refused), at);
  }
}

// Our client asked for a token that never comes waits, then asks for the challenge again before its
// classic connect, so the wait is no part of the ping sv_join_maxping reads.
TEST(a_token_that_never_comes_is_no_part_of_the_join_ping) {
  ge::account::JoinKey jk;
  jk.host_id = 42;
  jk.tag = "0123456789abcdef";
  jk.ready = true;
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.native = true;
  cfg.join_key = &jk;
  cfg.unix_us = [] { return int64_t{0}; };
  cfg.join_ping.max = 200;
  CHECK(rig.start(cfg));
  gn::Transport ct;
  auto c = std::make_unique<cn::QwClientEnd>();
  gn::open_sim_transport(ct, rig.net, gn::sim_address(1, cn::kPortClient));
  cn::ClientConfig cc;
  cc.native = true;
  cn::client_start(*c, ct, gn::sim_address(0, cn::kPortServer), cc, 0);
  bool waited = false;
  for (int f = 0; f < 900 && c->stage != cn::ClientStage::active; f++) {
    rig.frame();
    cn::client_tick(*c, rig.now);
    waited = waited || c->join.waiting;
  }
  CHECK(waited);
  CHECK_MSG(c->stage == cn::ClientStage::active, c->refused);
  CHECK(c->tunnel == nullptr);
}

// A server that a sleeping port woke never saw the number its client joins with: the port gave it.
// Who comes by the link is let in; who comes around it, or with no port in front, is not.
TEST(a_server_behind_a_front_lets_in_who_comes_by_the_link_with_the_fronts_number) {
  for (const bool behind : {true, false})
    for (const bool native : {true, false}) {
      const BehindFront front(behind);
      auto owned = std::make_unique<Rig>();
      Rig& rig = *owned;
      cn::ServerConfig cfg;
      cfg.native = true;
      CHECK(rig.start(cfg));
      gn::Transport ct;
      auto c = std::make_unique<cn::QwClientEnd>();
      gn::open_sim_transport(ct, rig.net, gn::sim_address(1, cn::kPortClient));
      cn::ClientConfig cc;
      cc.native = native;
      cn::client_start(*c, ct, gn::sim_address(0, cn::kPortServer), cc, 0);
      for (int f = 0; f < 600 && c->stage != cn::ClientStage::active; f++) {
        rig.server.challenges.entries.clear();
        rig.frame();
        cn::client_tick(*c, rig.now);
      }
      const std::string at = std::string(behind ? "behind a front" : "alone") +
                             (native ? ", by the link: " : ", plainly: ") + c->refused;
      CHECK_MSG((c->stage == cn::ClientStage::active) == (behind && native), at);
      if (behind && native) CHECK_MSG(c->tunnel && gn::tunnel_joined(*c->tunnel), at);
    }
}

// sv_download_maxrate: a file goes down to a client at no more bytes a second than it says, in
// chunks and in blocks alike, and the client plays at its own rate again once the file is there.
TEST(a_file_goes_down_at_no_more_than_sv_download_maxrate) {
  constexpr size_t kSize = 40000;
  for (const cn::ClientExtMode mode : {cn::ClientExtMode::lines, cn::ClientExtMode::none}) {
    double took[2] = {};
    for (const int capped : {0, 1}) {
      auto owned = std::make_unique<Rig>();
      Rig& rig = *owned;
      cn::ServerConfig cfg;
      cfg.download_maxrate = capped ? 5000 : 0;
      cfg.read_file = [](const std::string& path, std::vector<uint8_t>* out) {
        if (path != "skins/blue.pcx") return false;
        out->assign(kSize, 7);
        return true;
      };
      CHECK(rig.start(cfg));
      gn::Transport ct;
      auto c = std::make_unique<cn::QwClientEnd>();
      gn::open_sim_transport(ct, rig.net, gn::sim_address(1, cn::kPortClient));
      cn::ClientConfig cc;
      cc.skin = "blue";
      cc.mode = mode;
      cn::client_start(*c, ct, gn::sim_address(0, cn::kPortServer), cc, 0);
      double began = 0, ended = 0;
      const double plain = 1.0 / 25000;
      for (int f = 0; f < 1500 && c->stage != cn::ClientStage::active; f++) {
        rig.frame();
        cn::client_tick(*c, rig.now);
        const cn::QwClient& held = rig.server.clients[0];
        const double now = static_cast<double>(rig.now) / 1e6;
        if (began == 0 && held.dl.active) {
          began = now;
          CHECK(held.ch.rate_s_per_byte == (capped ? 1.0 / 5000 : plain));
        }
        if (ended == 0 && c->downloaded.count("skins/blue.pcx") == 1) ended = now;
      }
      CHECK_MSG(c->stage == cn::ClientStage::active && began > 0 && ended > began, c->refused);
      CHECK(c->downloaded["skins/blue.pcx"] == std::vector<uint8_t>(kSize, 7));
      CHECK(rig.server.clients[0].ch.rate_s_per_byte == plain);
      took[capped] = ended - began;
    }
    const std::string at = (mode == cn::ClientExtMode::none ? "blocks: " : "chunks: ") +
                           std::to_string(took[0]) + " s, capped " + std::to_string(took[1]) + " s";
    CHECK_MSG(took[1] >= 0.95 * kSize / 5000, at);  // no faster than the cap
    CHECK_MSG(took[1] < 2.0 * kSize / 5000, at);    // and not starved by it
    CHECK_MSG(took[0] < took[1] / 2, at);
  }
}

// The settings by their names, and what they are when nobody set them.
TEST(the_join_ping_and_download_settings_are_read_from_the_rules) {
  ge::server::ServerConfig c;
  cn::ServerConfig cfg;
  std::string error;
  CHECK_MSG(cn::endpoint_settings(c, cfg, error), error);
  CHECK(cfg.join_ping.min == 0 && cfg.join_ping.max == 0 && cfg.download_maxrate == 0);
  c.rules["sv_join_minping"] = "20";
  c.rules["sv_join_maxping"] = "150";
  c.rules["sv_download_maxrate"] = "20000";
  CHECK_MSG(cn::endpoint_settings(c, cfg, error), error);
  CHECK(cfg.join_ping.min == 20 && cfg.join_ping.max == 150 && cfg.download_maxrate == 20000);
}
