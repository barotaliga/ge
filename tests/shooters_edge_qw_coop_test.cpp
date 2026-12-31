// Tests: coop over the network (games/q1/net/qw_coop.hpp): a client joins the window's coop
// campaign as a server's, sees the window's player, enters the campaign and is carried onto the
// next map with everyone; a coop game takes eight players; without coop or a port nobody may join.
//
// ge:summary Tests: a client joins the window's coop campaign and follows it to the next map
// ge:keywords test coop co-op coop-join campaign-door qw_coop sv_port most-players
// ge:skill net shooter testing
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "account/service.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "net/tunnel.hpp"
#include "quakec/qc_compile.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/client/q1_campaign.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_coop_game.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/server/baseline_mod.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::server;
namespace se = shooters_edge::net;
namespace gn = ge::net;

constexpr uint16_t kPort = 27500, kClientPort = 27001;
constexpr int64_t kUnix0 = 1794500000ll * 1000000;
int64_t g_unix = kUnix0;
int64_t unix_now() { return g_unix; }

std::unique_ptr<cl::LoadedMap> stub_map(const std::string& name) {
  auto m = std::make_unique<cl::LoadedMap>();
  m->name = name;
  m->spec.name = name;
  m->spec.models = sv::arena_models();
  m->spec.entities = sv::kStubEntities;
  return m;
}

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

// The arena as a coop map: a start and two coop starts.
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
)";
  return m;
}

// The window's coop game on the stub campaign, served on a simulated network, and a visitor.
struct Coop {
  ge::quakec::Progs stub;
  std::string error;
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  gn::Transport port, client_port;
  cl::Listen l;
  se::QwClientEnd visitor;
  std::vector<se::QwClientEnd*> others;  // more clients, ticked with the visitor
  explicit Coop(bool coop = true, bool ours = false, ge::account::Service* accounts = nullptr,
                bool native = false, std::vector<std::string> remix = {}) {
    if (!ours) CHECK_MSG(sv::build_campaign_stub(stub, error), error);
    gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
    gn::open_sim_transport(client_port, net, gn::sim_address(1, kClientPort));
    cl::ListenOptions opt = se::listen_options();
    opt.console = {"deathmatch 0", coop ? "coop 1" : "coop 0"};
    opt.transport = &port;
    opt.player = "host";
    opt.remix_info = std::move(remix);  // what the window's remix tells (remix_info_lines)
    if (accounts != nullptr) {
      opt.login.login = 1;
      opt.accounts = accounts;
      opt.unix_us = unix_now;
    }
    CHECK_MSG(ours ? cl::listen_start(l, campaign_mod(), coop_map("start"), opt, error)
                   : cl::listen_start(l, stub, stub_map("first"), opt, error),
              error);
    se::ClientConfig cc;
    cc.name = "visitor";
    cc.native = native;
    se::client_start(visitor, client_port, gn::sim_address(0, kPort), cc, 0);
    l.next = stub_map("second");  // the stub changes level half a second in
  }
  ~Coop() { cl::listen_stop(l); }
  // `n` frames of the window, the visitor ticking on the network's time.
  void run(int n) {
    for (int f = 0; f < n && l.server != nullptr; f++) {
      const auto now = static_cast<int64_t>((l.net_s + sv::kCampaignStep) * 1e6);
      g_unix = kUnix0 + now;
      gn::sim_advance(net, now);
      se::client_tick(visitor, now);
      for (se::QwClientEnd* o : others) se::client_tick(*o, now);
      cl::listen_frame(l, {});
    }
  }
};

}  // namespace

TEST(a_client_joins_the_windows_coop_game_and_enters_the_campaign) {
  Coop g;
  CHECK(g.l.door != nullptr);
  for (int f = 0; f < 400 && g.visitor.stage != se::ClientStage::active; f++) g.run(1);
  CHECK_MSG(g.visitor.stage == se::ClientStage::active, g.visitor.refused);
  // Slot 0 the host, 1 the visitor: both in the campaign's world.
  CHECK(g.l.server->clients[0].active && g.l.server->clients[1].active);
  CHECK(cl::q1_campaign(g.l)->players[1].active &&
        cl::q1_campaign(g.l)->players[1].name == "visitor");
  CHECK(se::info_get(g.visitor.userinfos[0], "name") == "host");
  CHECK(se::info_get(g.visitor.userinfos[0], "*bot").empty());
  CHECK(g.l.door_calls->joined(g.l.door) == 1);
}

TEST(a_joined_client_is_carried_onto_the_next_map_with_everyone) {
  Coop g;
  int frames = 0;
  while (!g.l.map_changed && frames < 400) {
    g.run(1);
    frames++;
  }
  CHECK_MSG(g.l.map_changed && g.l.failed.empty(), g.l.failed);
  CHECK(cl::q1_campaign(g.l)->history.back() == "change second");
  CHECK(g.l.server->clients[1].active);  // the campaign carried him, before he signed on again
  g.run(120);
  CHECK_MSG(g.visitor.stage == se::ClientStage::active, g.visitor.refused);
  CHECK(g.visitor.models.size() > 1 && g.visitor.models[1] == "maps/second.bsp");
  CHECK(cl::q1_campaign(g.l)->players[1].active && g.l.server->clients[1].active);
  CHECK(g.l.door_calls->joined(g.l.door) == 1);
}

// The door is on sv_protocol hybrid: our client joins through the node, takes the entities as
// snapshots and is carried onto the next map with everyone; a classic one joins plainly (above).
TEST(our_client_joins_the_coop_game_through_the_node_and_is_carried_on) {
  Coop g(true, false, nullptr, true);
  for (int f = 0; f < 400 && g.visitor.stage != se::ClientStage::active; f++) g.run(1);
  CHECK_MSG(g.visitor.stage == se::ClientStage::active, g.visitor.refused);
  CHECK(g.visitor.tunnel != nullptr && gn::tunnel_joined(*g.visitor.tunnel));
  CHECK(g.visitor.native_ents.on);
  int frames = 0;
  while (!g.l.map_changed && frames < 400) {
    g.run(1);
    frames++;
  }
  CHECK_MSG(g.l.map_changed && g.l.failed.empty(), g.l.failed);
  g.run(120);
  CHECK_MSG(g.visitor.stage == se::ClientStage::active, g.visitor.refused);
  CHECK(g.visitor.models.size() > 1 && g.visitor.models[1] == "maps/second.bsp");
  CHECK(g.visitor.tunnel != nullptr && gn::tunnel_joined(*g.visitor.tunnel));
  CHECK(cl::q1_campaign(g.l)->players[1].active && g.l.server->clients[1].active);
}

// A remixed campaign in coop tells everyone who joins its remix in the server info, as a match
// does, so our client plays it as the host does (`remix_told`), through the node or not.
TEST(a_remixed_coop_game_tells_its_remix_to_whoever_joins) {
  for (const bool native : {false, true}) {
    Coop g(true, false, nullptr, native,
           {"serverinfo cr_enabled 1", "serverinfo cr_items q2", "serverinfo cr_monsters q2"});
    for (int f = 0; f < 400 && g.visitor.stage != se::ClientStage::active; f++) g.run(1);
    CHECK_MSG(g.visitor.stage == se::ClientStage::active, g.visitor.refused);
    const std::string& info = g.visitor.serverinfo;
    CHECK_MSG(se::info_get(info, "cr_enabled") == "1", info);
    CHECK_MSG(se::info_get(info, "cr_items") == "q2", info);
    CHECK_MSG(se::info_get(info, "cr_monsters") == "q2", info);
  }
}

TEST(a_coop_game_takes_eight_players_and_refuses_the_ninth) {
  Coop g;  // the host, the visitor and seven more: one too many
  std::array<gn::Transport, 7> ports;
  std::array<se::QwClientEnd, 7> more;
  for (size_t k = 0; k < more.size(); k++) {
    gn::open_sim_transport(ports[k], g.net,
                           gn::sim_address(static_cast<uint16_t>(2 + k), kClientPort));
    se::ClientConfig cc;
    cc.name = "guest" + std::to_string(k);
    se::client_start(more[k], ports[k], gn::sim_address(0, kPort), cc, 0);
    g.others.push_back(&more[k]);
  }
  g.run(400);
  int in = g.visitor.stage == se::ClientStage::active ? 1 : 0, full = 0;
  for (const se::QwClientEnd& c : more) {
    in += c.stage == se::ClientStage::active ? 1 : 0;
    full += c.refused.find("full") != std::string::npos ? 1 : 0;
  }
  if (g.visitor.refused.find("full") != std::string::npos) full++;
  CHECK_MSG(in == 7 && full == 1,
            std::to_string(in) + " joined, " + std::to_string(full) + " told the game is full");
  CHECK(g.l.door_calls->joined(g.l.door) == 7);
  g.others.clear();
}

TEST(a_campaign_without_coop_lets_nobody_join) {
  Coop g(false);
  CHECK(g.l.door == nullptr);
  g.run(30);
  CHECK(g.visitor.stage != se::ClientStage::active);
}

TEST(a_client_joins_our_campaign_in_coop_on_a_free_coop_start) {
  Coop g(true, true);
  for (int f = 0; f < 400 && g.visitor.stage != se::ClientStage::active; f++) g.run(1);
  CHECK_MSG(g.visitor.stage == se::ClientStage::active, g.visitor.refused);
  g.run(72);
  const sv::RulesCommon& s = *g.l.server;
  CHECK(s.clients[1].active && s.sv.edicts[2].health == 100);
  // The visitor on a coop start of his own, not on the host's start.
  const auto apart = [&](int a, int b, float by) {
    const ge::shooter::Vec3f p = s.sv.edicts[static_cast<size_t>(a)].origin,
                             q = s.sv.edicts[static_cast<size_t>(b)].origin;
    const float dx = p.x - q.x, dy = p.y - q.y;
    return dx * dx + dy * dy > by * by;
  };
  CHECK(apart(1, 2, 40));
  CHECK(sv::qc_of(cl::q1_campaign(g.l)->server)->q.faults == 0);
}

TEST(a_client_logs_in_on_the_windows_coop_game) {
  namespace ga = ge::account;
  g_unix = kUnix0;
  gn::SimNetwork accounts_net = gn::make_sim_network(2, gn::LinkConditions{});
  gn::Transport own_port;
  gn::open_sim_transport(own_port, accounts_net, gn::sim_address(8, ga::kAccountPort));
  ga::Store store;
  ga::store_init(store, ga::HashCost{8, 1});
  ga::Fresh f{};
  ga::create(store, "Niclas", "correct horse", g_unix, f);
  ga::Service own;
  uint64_t fresh_n = 1;
  ga::service_init(
      own, ga::ServiceConfig{}, std::move(store), own_port,
      [](void* ctx, uint8_t* out, size_t size) {
        auto* n = static_cast<uint64_t*>(ctx);
        for (size_t i = 0; i < size; i++) out[i] = static_cast<uint8_t>(*n * 131 + i * 17);
        (*n)++;
      },
      &fresh_n);
  f[0] = 7;
  const std::string code = ga::make_code(own.store, 1, g_unix, f).code;
  Coop g(true, false, &own);
  CHECK(g.l.door != nullptr);
  for (int f2 = 0; f2 < 400 && g.visitor.stage != se::ClientStage::active; f2++) g.run(1);
  CHECK_MSG(g.visitor.stage == se::ClientStage::active, g.visitor.refused);
  // The login is the campaign's server's too: told how, and taken before the campaign sees it.
  g.run(20);
  bool told = false;
  for (const std::string& line : g.visitor.prints)
    told = told || line.find("login <name> <code>") != std::string::npos;
  CHECK(told);
  se::client_command(g.visitor, "login niclas " + code);
  g.run(60);
  CHECK(g.visitor.playernum >= 0);
  if (g.visitor.playernum < 0) return;
  CHECK(se::info_get(g.visitor.userinfos[g.visitor.playernum], "*auth") == "Niclas");
}

// Settings that ask for coop the original's way start a match; the server says what starts it.
TEST(a_match_asked_for_as_coop_says_how_the_campaign_starts) {
  ge::server::ServerConfig c;
  CHECK(se::coop_hint(c).empty());
  c.rules = {{"deathmatch", "0"}, {"coop", "1"}};
  CHECK(se::coop_hint(c).find("sv_coop to 1") != std::string::npos);
  c.rules["sv_coop"] = "1";
  CHECK(se::coop_hint(c).empty());
}
