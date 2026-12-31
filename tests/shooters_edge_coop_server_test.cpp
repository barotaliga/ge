// Tests: the dedicated coop server (games/q1/net/qw_coop_game.hpp): with `sv_coop 1` the server
// runs our campaign in coop, a client who connects enters it on a free coop start, a browser's
// status query lists it as coop, and the server's table hands every call to it.
//
// ge:summary Tests: the dedicated coop server: the campaign, a client joining, listed as coop
// ge:keywords test coop co-op dedicated-coop sv_coop status server-browser
// ge:skill net shooter testing
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/sim_network.hpp"
#include "quakec/qc_compile.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_coop_game.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/server/baseline_mod.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace se = shooters_edge::net;
namespace gn = ge::net;
namespace gs = ge::server;

constexpr uint16_t kPort = 27500, kClientPort = 27001, kBrowserPort = 27002;

// Our campaign mod, compiled from its sources.
const ge::quakec::Progs& campaign_mod() {
  static const ge::quakec::Progs p = [] {
    ge::quakec::Progs out;
    std::string error;
    CHECK_MSG(shooters_edge::server::campaign_mod(out, error), error);
    return out;
  }();
  return p;
}

// The arena as a coop map: a start and three coop starts.
std::unique_ptr<cl::LoadedMap> coop_map(const std::string& name) {
  auto m = std::make_unique<cl::LoadedMap>();
  m->name = name;
  m->spec.name = name;
  m->spec.models = sv::arena_models(true);
  m->spec.entities = R"({
"classname" "worldspawn"
}
{
"classname" "info_player_start"
"origin" "-416 0 24"
}
{
"classname" "info_player_coop"
"origin" "-416 96 24"
}
{
"classname" "info_player_coop"
"origin" "-416 -96 24"
}
{
"classname" "info_player_coop"
"origin" "-320 0 24"
}
)";
  return m;
}

gs::ServerConfig coop_config() {
  gs::ServerConfig c;
  c.hostname = "coop test";
  c.map = "start";
  c.seed = 7;
  c.rules["sv_coop"] = "1";
  c.rules["skill"] = "2";
  return c;
}

// The coop server on a simulated network, a visitor and a browser's raw socket.
struct Rig {
  std::string error;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport port, client_port, browser;
  std::unique_ptr<se::CoopGame> g;
  se::QwClientEnd visitor;
  int64_t now = 0;
  Rig() {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
    gn::open_sim_transport(client_port, net, gn::sim_address(1, kClientPort));
    gn::open_sim_transport(browser, net, gn::sim_address(2, kBrowserPort));
    g = se::coop_open(coop_config(), error, &campaign_mod(), &coop_map);
    CHECK_MSG(g != nullptr, error);
    if (!g) return;
    CHECK_MSG(se::coop_serve(*g, port, error), error);
    se::ClientConfig cc;
    cc.name = "visitor";
    se::client_start(visitor, client_port, gn::sim_address(0, kPort), cc, 0);
  }
  void run(int n) {
    for (int f = 0; f < n && g; f++) {
      now += static_cast<int64_t>(sv::kCampaignStep * 1e6);
      gn::sim_advance(net, now);
      se::client_tick(visitor, now);
      se::coop_net_frame(*g, now);
    }
  }
  // The server's answer to a browser's status query.
  std::string status() {
    const std::string d = "\xff\xff\xff\xffstatus 23\n";
    gn::transport_send(browser, gn::sim_address(0, kPort),
                       reinterpret_cast<const uint8_t*>(d.data()), d.size(), now);
    run(10);
    uint8_t buf[2048];
    gn::Address from;
    std::string out;
    int n;
    while ((n = gn::transport_receive(browser, buf, sizeof buf, from, now)) >= 0)
      out.append(reinterpret_cast<const char*>(buf), static_cast<size_t>(n));
    return out;
  }
};

}  // namespace

// The console's `sv_cheats` is the campaign's: from the start, and as it moves.
TEST(the_console_s_sv_cheats_reaches_a_coop_campaign) {
  gs::ServerConfig c = coop_config();
  c.cheats = 1;
  std::string error;
  const std::unique_ptr<se::CoopGame> g = se::coop_open(c, error, &campaign_mod(), &coop_map);
  CHECK_MSG(g != nullptr, error);
  if (!g) return;
  CHECK(g->campaign.server->cvars.cheats());
  c.cheats = 0;
  CHECK_MSG(se::coop_configured(*g, c, error), error);
  CHECK(!g->campaign.server->cvars.cheats());
}

TEST(sv_coop_asks_for_the_coop_campaign) {
  CHECK(se::coop_asked(coop_config()));
  gs::ServerConfig match;
  CHECK(!se::coop_asked(match));
  match.rules["sv_coop"] = "0";
  CHECK(!se::coop_asked(match));
}

// Before anyone joins the campaign runs on its own, coop on at the server's skill, nobody seated
// (companions are sebot clients that join as players do).
TEST(the_coop_server_runs_the_campaign_before_anyone_joins) {
  std::string error;
  std::unique_ptr<se::CoopGame> g = se::coop_open(coop_config(), error, &campaign_mod(), &coop_map);
  CHECK_MSG(g != nullptr, error);
  if (!g) return;
  for (int f = 0; f < 3 * 72; f++) se::coop_frame(*g);
  const sv::RulesCommon& s = *g->campaign.server;
  CHECK(!s.clients[0].active && !s.clients[1].active);
  CHECK(s.cvars.find("coop")->on() && s.cvars.find("skill")->value == "2");
  CHECK(se::coop_seated(*g) == 0);
  const std::string line = se::coop_status(*g);
  CHECK_MSG(line.find("map=start coop=1 skill=2 joined=0") == 0, line);
  CHECK(sv::qc_of(g->campaign.server)->q.faults == 0);
}

TEST(a_client_joins_the_dedicated_coop_game_on_a_free_coop_start) {
  Rig r;
  if (!r.g) return;
  for (int f = 0; f < 400 && r.visitor.stage != se::ClientStage::active; f++) r.run(1);
  CHECK_MSG(r.visitor.stage == se::ClientStage::active, r.visitor.refused);
  r.run(72);
  const sv::RulesCommon& s = *r.g->campaign.server;
  // The visitor in slot 0, in the campaign's world and alive.
  CHECK(s.clients[0].active && r.g->campaign.players[0].name == "visitor");
  CHECK(s.sv.edicts[1].health == 100);
  CHECK(se::coop_seated(*r.g) == 1);
  CHECK(se::coop_status(*r.g).find("joined=1") != std::string::npos);
}

TEST(a_browsers_status_query_lists_the_game_as_coop) {
  Rig r;
  if (!r.g) return;
  const std::string info = r.status();
  CHECK_MSG(info.find("\\coop\\1") != std::string::npos, info);
  CHECK_MSG(info.find("\\deathmatch\\0") != std::string::npos, info);
  CHECK_MSG(info.find("\\skill\\2") != std::string::npos, info);
  CHECK_MSG(info.find("\\map\\start") != std::string::npos, info);
  CHECK_MSG(info.find("\\hostname\\coop test") != std::string::npos, info);
  CHECK_MSG(info.find("\\maxclients\\8") != std::string::npos, info);
}

TEST(a_password_typed_on_a_coop_server_locks_it) {
  Rig r;
  if (!r.g) return;
  gs::ServerConfig c = coop_config();
  c.hostname = "locked coop";
  c.password = "secret";
  CHECK_MSG(se::coop_configured(*r.g, c, r.error), r.error);
  const std::string told = r.status();
  CHECK_MSG(told.find("\\needpass\\1") != std::string::npos, told);
  CHECK_MSG(told.find("locked coop") != std::string::npos, told);
  r.run(400);
  CHECK(se::coop_seated(*r.g) == 0);  // the visitor gave no password
  c.password.clear();
  CHECK_MSG(se::coop_configured(*r.g, c, r.error), r.error);
  CHECK(r.status().find("needpass") == std::string::npos);
}

// The server's own console on a coop game: who plays, a setting, a word nobody knows, and a level
// typed: one that is not there is told and the level goes on, one that is there is played.
TEST(the_coop_servers_console_takes_its_words) {
  Rig r;
  if (!r.g) return;
  for (int f = 0; f < 400 && r.visitor.stage != se::ClientStage::active; f++) r.run(1);
  r.run(72);
  const auto told = [&] {
    std::vector<std::string> lines;
    se::coop_console_lines(*r.g, lines);
    std::string all;
    for (const std::string& l : lines) all += l + "\n";
    return all;
  };
  told();
  CHECK(se::coop_console(*r.g, "status"));
  const std::string status = told();
  CHECK_MSG(status.find("visitor") != std::string::npos, status);
  CHECK(told().empty());
  CHECK(!se::coop_console(*r.g, "nosuchword"));
  CHECK_MSG(told().empty(), "the caller says an unknown word is one");
  r.g->supply = [](const std::string& name) { return name == "nosuch" ? nullptr : coop_map(name); };
  CHECK(se::coop_console(*r.g, "changelevel nosuch"));
  r.run(72);
  CHECK(r.g->campaign.server->map_name == "start");
  CHECK_MSG(!told().empty(), "a map that is not there is told");
  CHECK(se::coop_console(*r.g, "changelevel second"));
  r.run(72);
  CHECK_MSG(r.g->campaign.server->map_name == "second", r.g->campaign.server->map_name);
}

TEST(a_coop_server_asked_for_the_remix_says_it_plays_none) {
  Rig r;
  if (!r.g) return;
  const auto told = [&] {
    std::vector<std::string> lines;
    se::coop_console_lines(*r.g, lines);
    size_t n = 0;
    for (const std::string& l : lines) n += l.find("Classic remix") != std::string::npos ? 1 : 0;
    return n;
  };
  CHECK(told() == 0);
  gs::ServerConfig c = r.g->settings;
  c.rules["cr_enabled"] = "1";
  CHECK_MSG(se::coop_configured(*r.g, c, r.error), r.error);
  CHECK(told() == 1);
  c.rules["fraglimit"] = "5";  // another setting moved: said once
  CHECK_MSG(se::coop_configured(*r.g, c, r.error), r.error);
  CHECK(told() == 0);
}

TEST(the_server_table_hands_a_coop_game_to_the_campaign) {
  // Without a game folder holding a single-player program the coop server is refused, naming it.
  gs::ServerConfig c = coop_config();
  c.root = "/nonexistent-coop-root";
  std::string error;
  void* g = se::qw_game().create(c, error);
  CHECK(g == nullptr);
  CHECK_MSG(!error.empty(), "no error for a missing folder");
}
