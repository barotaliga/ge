// games/shooters_edge/q1/net/qw_game: Shooter's Edge's playable dedicated server on the engine's
// server core. Offline and on the network with nobody connected it is one digest; it is listed at
// the rendezvous and joined behind a router; a classic client connects and plays; the settings
// reach the endpoint; a whole session replays to the bit; the mod's own rules come in as settings
// and every setting explains itself, each game's names for them; sv_entities_max and sv_protocol;
// with only bots on, the match rests until a person joins.
//
// ge:summary Test: Shooter's Edge's dedicated server on the core: one digest, a client plays, its
// ge:summary settings
// ge:keywords test classic-game dedicated-server classic-client simulated-network serve net_frame
// ge:keywords rendezvous settings sv_protocol sv_bots_rest rest people
// ge:skill net shooter testing

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "console/cfg_tidy.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "net/directory.hpp"
#include "net/rendezvous.hpp"
#include "net/sim_network.hpp"
#include "progs/assembler.hpp"
#include "progs/layout.hpp"
#include "server/config.hpp"
#include "server/main.hpp"
#include "server/server.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/q1/net/qw_browse.hpp"
#include "shooters_edge/q1/net/qw_client.hpp"
#include "shooters_edge/q1/net/qw_endpoint_cfg.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q1/net/qw_server.hpp"
#include "shooters_edge/q1/server/test_mod.hpp"
#include "shooters_edge/q2/net/q2_game.hpp"
#include "shooters_edge/server/chat_rules.hpp"
#include "shooters_edge/server/rjump_rules.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "shooters_edge/server/shot_help.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

using namespace ge::server;

namespace gn = ge::net;

namespace se = shooters_edge::net;

constexpr uint16_t kPort = 27500, kClientPort = 27001;

ServerConfig arena(uint32_t seed = 1) {
  ServerConfig c;
  c.hostname = "Arena Night";
  c.map = "arena";
  c.maxclients = 8;
  c.seed = seed;
  return c;
}

struct Session {
  gn::SimNetwork net;
  gn::Transport server_port, client_port;
  Server s;
  se::QwClientEnd client;
  std::string error;
  bool opened = false;
  uint64_t digest = 1469598103934665603ull;
  int look_at = -1;    // a frame whose status is kept
  std::string looked;  // its status
};

// The core's server on the simulated network, one classic client joining at once, `frames`
// frames; the digest folds every frame's hash and the client's end.
// The client says `ready` at frame `ready_at` (-1: never), and each of `lines` at its frame.
void run_session(Session& r, const ServerConfig& c, int frames, const std::string& password = "",
                 int ready_at = -1, const std::vector<std::pair<int, std::string>>& lines = {}) {
  gn::LinkConditions lan;
  r.net = gn::make_sim_network(c.seed, lan);
  gn::open_sim_transport(r.server_port, r.net, gn::sim_address(0, kPort));
  gn::open_sim_transport(r.client_port, r.net, gn::sim_address(1, kClientPort));
  r.opened = server_open(r.s, se::qw_game(), c, &r.server_port, nullptr, r.error);
  if (!r.opened) return;
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.files = {"skins/base.pcx"};
  cc.password = password;
  se::client_start(r.client, r.client_port, gn::sim_address(0, kPort), cc, 0);
  for (int f = 0; f < frames; f++) {
    const int64_t now = r.s.now_us;
    gn::sim_advance(r.net, now);
    if (f == ready_at) se::client_command(r.client, "ready");
    for (const auto& [at, line] : lines)
      if (f == at) se::client_command(r.client, line);
    se::client_tick(r.client, now);
    server_frame(r.s);
    if (f == r.look_at) r.looked = server_status(r.s);
    r.digest = (r.digest ^ server_digest(r.s)) * 1099511628211ull;
  }
  r.digest = (r.digest ^ static_cast<uint64_t>(r.client.stage)) * 1099511628211ull;
}

// A match behind a home router that lets no stranger in: the browser finds it at the rendezvous,
// a classic ask to its listed address never answers, and our client joins it through the
// rendezvous by its session and plays.
void joined_through_the_rendezvous(gn::NatKind kind) {
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  for (uint32_t node : {0u, 1u}) {
    gn::NatConfig nat;
    nat.kind = kind;
    nat.public_node = node + 10;
    nat.inside = {node};
    gn::sim_add_nat(net, nat);
  }
  const gn::Address rv_at = gn::sim_address(9, gn::kRendezvousPort);
  gn::Transport rv_port, port, browser_port, client_port;
  gn::open_sim_transport(rv_port, net, rv_at);
  gn::Rendezvous rv;
  gn::rendezvous_init(rv, {}, rv_port);
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  ServerConfig c = arena();
  c.rendezvous = gn::to_string(rv_at);
  c.visibility = "listed";
  Server s;
  std::string error;
  CHECK_MSG(server_open(s, se::qw_game(), c, &port, nullptr, error), error);
  gn::open_sim_transport(browser_port, net, gn::sim_address(1, kClientPort + 1));
  gn::DirectoryConfig dc;
  dc.protocol = se::qw_query().listing;
  dc.rendezvous = rv_at;
  dc.seed = 5;
  gn::Directory d;
  gn::directory_init(d, dc, browser_port);
  gn::open_sim_transport(client_port, net, gn::sim_address(1, kClientPort));
  se::QwClientEnd client;
  bool started = false;
  for (int f = 0; f < 900; f++) {
    const int64_t now = s.now_us;
    gn::sim_advance(net, now);
    gn::rendezvous_update(rv, now);
    server_frame(s);
    gn::directory_update(d, now);
    if (f == 150) gn::directory_refresh(d, now);
    if (f == 300 && d.entries.size() == 1) {
      se::ClientConfig cc;
      cc.name = "visitor";
      cc.files = {"skins/base.pcx"};
      cc.native = true;
      cc.reach_session = d.entries[0].advert.session;
      cc.rendezvous = rv_at;
      se::client_start(client, client_port, d.entries[0].internet, cc,
                       static_cast<double>(now) / 1e6);
      started = true;
    }
    if (started) se::client_tick(client, now);
  }
  CHECK_MSG(d.entries.size() == 1, std::to_string(d.entries.size()));
  CHECK(d.entries.size() == 1 && d.entries[0].ping_ms < 0);  // the router lets no ping in
  CHECK(started && client.tunnel && client.tunnel->reach);
  if (!client.tunnel || !client.tunnel->reach) return;
  CHECK_MSG(client.tunnel->reach->state == gn::ReachState::connected,
            gn::reach_state_name(client.tunnel->reach->state));
  CHECK(client.tunnel->reach->path ==
        (kind == gn::NatKind::symmetric ? gn::ReachPath::relay : gn::ReachPath::direct));
  CHECK_MSG(client.stage == se::ClientStage::active,
            client.refused.empty() ? "not active" : client.refused);
  CHECK(server_status(s).find("seated=1") != std::string::npos);
  server_close(s);
}

}  // namespace

TEST(classic_game_offline_and_networked_alone_are_one_digest) {
  Server off;
  std::string error;
  CHECK(server_open(off, se::qw_game(), arena(), nullptr, nullptr, error));
  CHECK(error.empty());
  gn::LinkConditions lan;
  gn::SimNetwork net = gn::make_sim_network(1, lan);
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  Server on;
  CHECK(server_open(on, se::qw_game(), arena(), &port, nullptr, error));
  CHECK(on.own_protocol);
  CHECK(off.frame_s > 0.012 && off.frame_s < 0.014);  // the mod's 13 ms
  for (int f = 0; f < 600; f++) {
    gn::sim_advance(net, on.now_us);
    server_frame(off);
    server_frame(on);
    if (server_digest(off) != server_digest(on)) {
      CHECK(false);
      break;
    }
  }
  CHECK(server_banner(on).find("the game's own protocol") != std::string::npos);
}

// sv_rendezvous with sv_visibility listed: the server's native node registers at the rendezvous
// and lists the game there (net/hosting.hpp with no session), so a browser on the internet finds
// it with its name and slots and pings it; stopped, it is unlisted. Visibility lan: not listed.
TEST(classic_game_is_listed_at_the_rendezvous_on_its_native_node) {
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  const gn::Address rv_at = gn::sim_address(9, gn::kRendezvousPort);
  gn::Transport rv_port, port, quiet_port, browser_port;
  gn::open_sim_transport(rv_port, net, rv_at);
  gn::Rendezvous rv;
  gn::rendezvous_init(rv, {}, rv_port);
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  gn::open_sim_transport(quiet_port, net, gn::sim_address(2, kPort));
  ServerConfig c = arena();
  c.rendezvous = gn::to_string(rv_at);
  c.visibility = "listed";
  Server s;
  std::string error;
  CHECK_MSG(server_open(s, se::qw_game(), c, &port, nullptr, error), error);
  CHECK(s.listing);
  ServerConfig quiet = arena(2);
  quiet.hostname = "Not Listed";
  quiet.rendezvous = c.rendezvous;  // sv_visibility lan, the default
  Server q;
  CHECK_MSG(server_open(q, se::qw_game(), quiet, &quiet_port, nullptr, error), error);
  CHECK(!q.listing);
  gn::open_sim_transport(browser_port, net, gn::sim_address(1, kClientPort));
  gn::DirectoryConfig dc;
  dc.protocol = se::qw_query().listing;  // what JOIN A GAME asks for, QuakeWorld's alone
  dc.rendezvous = rv_at;
  dc.seed = 5;
  gn::Directory d;
  gn::directory_init(d, dc, browser_port);
  const auto run = [&](int64_t until) {
    while (s.now_us < until) {
      gn::sim_advance(net, s.now_us);
      gn::rendezvous_update(rv, s.now_us);
      server_frame(s);
      server_frame(q);
      gn::directory_update(d, s.now_us);
    }
  };
  run(2000000);
  gn::directory_refresh(d, s.now_us);
  run(5000000);
  CHECK(gn::directory_done(d, s.now_us));
  CHECK_MSG(d.entries.size() == 1, std::to_string(d.entries.size()));
  if (d.entries.size() == 1) {
    CHECK(std::string(d.entries[0].advert.name) == "Arena Night");
    CHECK(d.entries[0].advert.max_players == 8 && d.entries[0].ping_ms >= 0);
  }
  server_close(s);
  CHECK(!s.listing);
}

TEST(classic_game_behind_a_router_is_joined_through_the_rendezvous) {
  // Straight through both routers after the punches; through the relay where both routers give
  // each far end its own port.
  for (const gn::NatKind kind : {gn::NatKind::port_restricted, gn::NatKind::symmetric})
    joined_through_the_rendezvous(kind);
}

// A listing whose match has ended: the rendezvous knows no such session, and the client gives up
// with that said in the player's words instead of asking a router that answers nobody forever.
TEST(classic_game_a_reach_to_a_match_no_longer_listed_says_so) {
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  const gn::Address rv_at = gn::sim_address(9, gn::kRendezvousPort);
  gn::Transport rv_port, client_port;
  gn::open_sim_transport(rv_port, net, rv_at);
  gn::Rendezvous rv;
  gn::rendezvous_init(rv, {}, rv_port);
  gn::open_sim_transport(client_port, net, gn::sim_address(1, kClientPort));
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.native = true;
  cc.reach_session = 0x5eed;  // a session the rendezvous never had
  cc.rendezvous = rv_at;
  se::QwClientEnd client;
  se::client_start(client, client_port, gn::sim_address(0, kPort), cc, 0);
  for (int64_t now = 0; now < 15000000 && client.stage != se::ClientStage::dropped; now += 13000) {
    gn::sim_advance(net, now);
    gn::rendezvous_update(rv, now);
    se::client_tick(client, now);
  }
  CHECK_MSG(client.stage == se::ClientStage::dropped, "the client still waits for the match");
  CHECK_MSG(client.refused == "the match is no longer listed, it may have ended", client.refused);
}

TEST(classic_game_a_client_connects_and_plays) {
  Session r;
  run_session(r, arena(), 600);  // 7.8 s
  CHECK(r.opened);
  CHECK(r.error.empty());
  CHECK(r.client.stage == se::ClientStage::active);
  CHECK(server_status(r.s).find("seated=1") != std::string::npos);
  CHECK(server_status(r.s).find("connects=1") != std::string::npos);
  const auto* game_state = r.s.state;
  CHECK(game_state != nullptr);
}

// Only bots on a server people can join (`sv_bots_rest`, the core's): the match rests (the rules'
// state stands still) while the port is still read, and a person connecting wakes it.
TEST(classic_game_with_only_bots_rests_until_a_person_joins) {
  ServerConfig c = arena();
  c.bots = 2;
  gn::SimNetwork net = gn::make_sim_network(c.seed, gn::LinkConditions{});
  gn::Transport port, client_port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
  gn::open_sim_transport(client_port, net, gn::sim_address(1, kClientPort));
  Server s;
  std::string error;
  CHECK_MSG(server_open(s, se::qw_game(), c, &port, nullptr, error), error);
  if (!s.state) return;
  CHECK(s.game->game_speed && s.game->people != nullptr);
  for (int f = 0; f < 40; f++) {
    gn::sim_advance(net, s.now_us);
    server_frame(s);
  }
  CHECK(s.resting);
  CHECK(s.game->people(s.state) == 0 && s.game->seated(s.state) == 2);
  const uint64_t still = s.game->hash(s.state);
  for (int f = 0; f < 60; f++) {
    gn::sim_advance(net, s.now_us);
    server_frame(s);
  }
  CHECK(s.game->hash(s.state) == still);  // no rules frame ran
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.files = {"skins/base.pcx"};
  se::QwClientEnd client;
  se::client_start(client, client_port, gn::sim_address(0, kPort), cc,
                   static_cast<double>(s.now_us) / 1e6);
  for (int f = 0; f < 400; f++) {
    gn::sim_advance(net, s.now_us);
    se::client_tick(client, s.now_us);
    server_frame(s);
  }
  CHECK(client.stage == se::ClientStage::active);
  CHECK(!s.resting && s.game->people(s.state) == 1);
  CHECK(s.game->hash(s.state) != still);  // the match runs again
  server_close(s);
}

TEST(classic_game_the_settings_reach_the_endpoint) {
  {
    ServerConfig c = arena();
    c.password = "secret";
    Session wrong;
    run_session(wrong, c, 300, "guess");
    CHECK(wrong.client.stage != se::ClientStage::active);
    Session right;
    run_session(right, c, 600, "secret");
    CHECK(right.client.stage == se::ClientStage::active);
  }
  {
    ServerConfig c = arena();
    c.bots = 8;  // every slot: none left for a player
    Server s;
    std::string error;
    CHECK(!server_open(s, se::qw_game(), c, nullptr, nullptr, error));
    CHECK_MSG(error.find("keep the bots under sv_maxclients") != std::string::npos, error);
  }
  {
    ServerConfig c = arena();
    c.map = "nowhere";
    c.root = "no-such-folder";
    Server s;
    std::string error;
    CHECK(!server_open(s, se::qw_game(), c, nullptr, nullptr, error));
    CHECK_MSG(!error.empty() && error.find("next:") == std::string::npos, error);
  }
}

TEST(classic_game_a_session_replays_to_the_bit) {
  Session a, b;
  run_session(a, arena(7), 500);
  run_session(b, arena(7), 500);
  CHECK(a.client.stage == se::ClientStage::active);
  CHECK(a.digest == b.digest);
}

TEST(classic_game_the_mod_s_rules_are_settings) {
  ge::console::Console con{true};
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(
      server_configure(con, {"--map=arena", "+set", "fraglimit", "20", "+set", "timelimit", "10"},
                       c, cfg, se::qw_game(), error),
      error);
  CHECK(c.rules["fraglimit"] == "20");
  CHECK(c.rules["teamplay"].empty());  // unset: the mod's own default
  CHECK(explain(con, cfg, "fraglimit").find("command line") != std::string::npos);
  Server s;
  CHECK_MSG(server_open(s, se::qw_game(), c, nullptr, nullptr, error), error);
  const std::string status = server_status(s);
  CHECK_MSG(status.find("deathmatch=1 fraglimit=20 timelimit=10") != std::string::npos, status);
  ServerConfig bad = arena();
  bad.rules["fraglimit"] = "lots";
  Server refused;
  CHECK(!server_open(refused, se::qw_game(), bad, nullptr, nullptr, error));
  CHECK_MSG(error.find("fraglimit \"lots\" is not a number") != std::string::npos, error);
}

// Every setting a server owner can set says what it does in one sentence and what each value
// does (console/words.hpp): the server's own, the game's rules and the mod's table.
TEST(classic_game_every_server_setting_explains_itself) {
  ge::console::Console con{true};
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con, {"--map=arena"}, c, cfg, se::qw_game(), error), error);
  int count = 0;
  for (const ge::console::Cvar* v : con.cvars().sorted()) {
    CHECK_MSG(ge::console::words_fault(*v).empty(), v->name + ": " + ge::console::words_fault(*v));
    CHECK_MSG(!v->values.empty() || v->kind == ge::console::CvarKind::text, v->name);
    count++;
  }
  CHECK(count > 100);
  auto mod = std::make_unique<shooters_edge::server::RulesCommon>();
  shooters_edge::server::add_mod_settings(*mod, {});
  shooters_edge::server::add_rjump_settings(mod->cvars);
  shooters_edge::server::add_chat_settings(mod->cvars);
  shooters_edge::server::add_aim_help(*mod);
  for (const ge::console::Cvar* v : mod->cvars.sorted()) {
    CHECK_MSG(ge::console::words_fault(*v).empty(), v->name + ": " + ge::console::words_fault(*v));
    CHECK_MSG(!v->values.empty() || v->kind == ge::console::CvarKind::text, v->name);
  }
  // A server.cfg setting any of the mod's own settings to its default checks clean: the server
  // knows every one (but sv_progs, which only a test match reads).
  std::string cfg_text;
  for (const ge::console::Cvar* v : mod->cvars.sorted())
    if (v->name != "sv_progs") cfg_text += v->name + " \"" + v->fallback + "\"\n";
  for (const ge::console::CfgFinding& f : ge::console::check_cfg(con, cfg_text))
    CHECK_MSG(false, std::to_string(f.line) + ": " + f.what);
}

TEST(classic_game_the_shooter_s_and_the_endpoint_s_settings) {
  ge::console::Console con{true};
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con,
                             {"--map=arena", "+set", "pm_ktjump", "0", "+set", "sv_maxrate", "8000",
                              "+set", "sv_floodprot", "2 5 3", "+set", "sv_floodprot_msg", "hush",
                              "+set", "maxfps", "100"},
                             c, cfg, se::qw_game(), error),
            error);
  CHECK(c.rules["pm_ktjump"] == "0");
  CHECK(c.floodprot == "2 5 3");
  CHECK(explain(con, cfg, "pm_ktjump").find("command line") != std::string::npos);
  // The client is told the changed switch and the move rate; its third line in a burst is
  // refused (to it alone) and the silence holds the fourth.
  Session r;
  run_session(r, c, 700, "", -1,
              {{500, "say one"}, {502, "say two"}, {504, "say three"}, {506, "say four"}});
  CHECK(r.client.stage == se::ClientStage::active);
  CHECK_MSG(r.client.serverinfo.find("\\pm_ktjump\\0") != std::string::npos, r.client.serverinfo);
  CHECK_MSG(r.client.serverinfo.find("\\maxfps\\100") != std::string::npos, r.client.serverinfo);
  int said = 0, hushed = 0, silenced = 0;
  for (const std::string& p : r.client.prints) {
    said += p.find(": one") != std::string::npos || p.find(": two") != std::string::npos;
    said += p.find(": three") != std::string::npos ? 100 : 0;
    hushed += p == "FloodProt: hush\n";
    silenced += p.find("You can't talk for") != std::string::npos;
  }
  CHECK_MSG(said == 2 && hushed == 1 && silenced == 1, std::to_string(said));
  // The client's rate of 25000 is past sv_maxrate's 8000: it is told, once, at its begin.
  int too_high = 0;
  for (const std::string& p : r.client.prints)
    too_high += p == "\nYour rate setting is too high for this server.\nRate set to 8000\n";
  CHECK_MSG(too_high == 1, std::to_string(too_high));
  // Out of range: refused with the range and the next step.
  for (const auto& [name, value] : {std::pair<std::string, std::string>{"sv_mintic", "0.5"},
                                    {"pm_airstep", "2"},
                                    {"sv_download_chunks", "99"}}) {
    ServerConfig bad = arena();
    bad.rules[name] = value;
    Server refused;
    CHECK(!server_open(refused, se::qw_game(), bad, nullptr, nullptr, error));
    CHECK_MSG(error.find(name) != std::string::npos && error.find("--explain") != std::string::npos,
              error);
  }
  ServerConfig bad = arena();
  bad.floodprot = "lots";
  Server refused;
  CHECK(!server_open(refused, se::qw_game(), bad, nullptr, nullptr, error));
  CHECK_MSG(error.find("sv_floodprot") != std::string::npos, error);
}

// Each classic game's names for the server's settings: a server.cfg in either game's words sets
// ours, and Quake II's own rule is left alone on a classic map.
TEST(classic_game_each_game_s_names_for_the_server_s_settings) {
  ge::console::Console con{true};
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con, {"--map=arena", "+set", "maxclients",
                                   "12",          "+set", "hostname",
                                   "Old Names",   "+set", "flood_persecond",
                                   "7",           "+set", "sv_maplist",
                                   "dm2 dm3",     "+set", "spectator_password",
                                   "look",        "+set", "maxspectators",
                                   "3",           "+set", "dmflags",
                                   "16"},
                             c, cfg, se::qw_game(), error),
            error);
  CHECK(c.maxclients == 12);
  CHECK(c.hostname == "Old Names");
  CHECK_MSG(c.floodprot == "10 7 1", c.floodprot);
  CHECK(c.maprotation == "dm2 dm3");
  CHECK(c.spectator_password == "look");
  CHECK(c.max_spectators == 3);
  CHECK(c.rules["dmflags"] == "16");
  // Our names set the same settings, read back by the game's.
  CHECK(con.cvars().find("maxclients") == con.cvars().find("sv_maxclients"));
  CHECK(con.cvars().find("maxplayers") == con.cvars().find("sv_maxclients"));  // Quake's words
  CHECK(con.cvars().find("net_messagetimeout") == con.cvars().find("sv_timeout"));
  // Every game name is a synonym, none a setting of its own: the two never disagree.
  for (const ge::console::Synonym& n : con.cvars().synonyms())
    CHECK_MSG(n.target != nullptr && n.target->name != n.name, n.name);
  CHECK_MSG(
      con.cvars().synonyms().size() == 64,
      std::to_string(
          con.cvars().synonyms().size()));  // sv_port among them (server.cpp); qtv_ the relay's
  Server s;                                 // a classic map leaves Quake II's dmflags alone
  CHECK_MSG(server_open(s, se::qw_game(), c, nullptr, nullptr, error), error);
}

// A map's entity capacity is `sv_entities_max` (QuakeWorld's `sv_maxedicts`): 1024 unless set,
// 512 to 2048 (the protocol's most), a value past that refused when the server starts.
TEST(classic_game_sv_entities_max_sets_a_maps_entity_capacity) {
  ServerConfig c = arena();
  CHECK(se::endpoint_entities_max(c) == 1024);
  c.rules["sv_entities_max"] = "2048";
  CHECK(se::endpoint_entities_max(c) == 2048);
  Server s;
  std::string error;
  CHECK_MSG(server_open(s, se::qw_game(), c, nullptr, nullptr, error), error);
  server_close(s);
  c.rules["sv_entities_max"] = "4096";
  Server too_many;
  CHECK(!server_open(too_many, se::qw_game(), c, nullptr, nullptr, error));
  CHECK_MSG(error.find("sv_entities_max") != std::string::npos, error);
  ge::console::Console con{true};
  ServerConfig named;
  ServerCfg cfg;
  CHECK_MSG(server_configure(con, {"--map=arena", "+set", "sv_maxedicts", "600"}, named, cfg,
                             se::qw_game(), error),
            error);
  CHECK(named.rules["sv_entities_max"] == "600");
}

// `sv_protocol` is classic, hybrid (the default) or native; any other word is refused when the
// server starts, naming the setting and the words it takes.
TEST(classic_game_sv_protocol_takes_its_three_modes) {
  for (const char* mode : {"classic", "hybrid", "native"}) {
    ServerConfig c = arena();
    c.rules["sv_protocol"] = mode;
    Server s;
    std::string error;
    CHECK_MSG(server_open(s, se::qw_game(), c, nullptr, nullptr, error), error);
    server_close(s);
  }
  ServerConfig c = arena();
  c.rules["sv_protocol"] = "both";
  Server s;
  std::string error;
  CHECK(!server_open(s, se::qw_game(), c, nullptr, nullptr, error));
  CHECK_MSG(error.find("sv_protocol") != std::string::npos &&
                error.find("classic, hybrid or native") != std::string::npos,
            error);
}

// The name and chat guards: a public line's carriage returns turn into '#', a client changing its
// top colour too often is kicked, as is one changing its user info past sv_infoflood; each one's
// classic name sets it, and a bad value is refused naming the setting.
// Where the server is, by its classic names too, reaches the server info a browser lists.
TEST(classic_game_the_server_s_place_is_in_its_info) {
  ge::console::Console con{true};
  ServerConfig c;
  ServerCfg cfg;
  std::string error;
  CHECK_MSG(server_configure(con,
                             {"--map=arena",
                              "+set",
                              "countrycode",
                              "se",
                              "+set",
                              "sv_city",
                              "Lund",
                              "+set",
                              "coords",
                              "55.7,13.2",
                              "+set",
                              "hostport",
                              "edge.example:27500",
                              "+set",
                              "watervis",
                              "1",
                              "+set",
                              "sv_safestrafe",
                              "2",
                              "+set",
                              "sv_antilag_no_pred",
                              "1"},
                             c, cfg, se::qw_game(), error),
            error);
  CHECK(c.country == "se" && c.city == "Lund" && c.public_addr == "edge.example:27500");
  CHECK(c.rules["sv_antilag_exact"] == "1");  // by its classic name
  Session r;
  run_session(r, c, 400);
  const std::string& info = r.client.serverinfo;
  CHECK_MSG(info.find("\\countrycode\\se") != std::string::npos, info);
  CHECK_MSG(info.find("\\city\\Lund") != std::string::npos, info);
  CHECK_MSG(info.find("\\coords\\55.7,13.2") != std::string::npos, info);
  CHECK_MSG(info.find("\\hostport\\edge.example:27500") != std::string::npos, info);
  CHECK_MSG(info.find("\\watervis\\1") != std::string::npos, info);
  CHECK_MSG(info.find("\\sv_safestrafe\\2") != std::string::npos, info);  // the client predicts
}
