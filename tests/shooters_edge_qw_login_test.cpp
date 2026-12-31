// Tests: logins on Shooter's Edge's classic endpoint (games/q1/net/qw_login.hpp): a stock client on
// a server that is its own master logs in by a `login` line sent as chat and gets the `*auth` key
// and its account's name, the line reaching no other client; a guest under a registered name
// plays under the default name; a server with sv_login on and no service to ask refuses to start;
// our own client, holding a ticket from the same master, logs itself in on joining, and joins a
// server whose master is another as a guest; a sealed match behind a router is found at the
// rendezvous and reached with the token its account buys.
//
// ge:summary Tests: the classic endpoint's logins: *auth, the account's name, a guest renamed
// ge:keywords test classic-login login auth-key reserved-names sv_login
// ge:skill net testing
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/games/q1/net/qw_login.hpp"

#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "account/join_service.hpp"
#include "account/service.hpp"
#include "account/ticket.hpp"
#include "check.hpp"
#include "net/crypto.hpp"
#include "net/directory.hpp"
#include "net/rendezvous.hpp"
#include "net/sim_network.hpp"
#include "net/tunnel.hpp"
#include "shooters_edge/games/q1/net/qw_browse.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_login.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/remote.hpp"

namespace ga = ge::account;
namespace gn = ge::net;
namespace gs = ge::server;
namespace se = shooters_edge::net;

namespace {

constexpr int64_t kUnix0 = 1794500000ll * 1000000;
int64_t g_unix = kUnix0;
int64_t unix_now() { return g_unix; }

void counter_fresh(void* ctx, uint8_t* out, size_t size) {
  auto* n = static_cast<uint64_t*>(ctx);
  for (size_t i = 0; i < size; i++) out[i] = static_cast<uint8_t>((*n * 131 + i * 17) >> 1);
  (*n)++;
}

ga::Fresh fresh_of(uint8_t b) {
  ga::Fresh f{};
  for (size_t i = 0; i < f.size(); i++) f[i] = static_cast<uint8_t>(size_t{b} * 13 + i);
  return f;
}

}  // namespace

TEST(classic_login_by_chat_line_sets_auth_and_name_and_renames_a_guest) {
  g_unix = kUnix0;
  gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
  gn::Transport own_port, port, ct[3];
  gn::open_sim_transport(own_port, net, gn::sim_address(8, ga::kAccountPort));
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  uint64_t fresh_n = 1;
  ga::Store store;
  ga::store_init(store, ga::HashCost{8, 1});
  ga::create(store, "Niclas", "correct horse", g_unix, fresh_of(1));
  ga::Service own;
  ga::ServiceConfig sc;
  ga::service_init(own, sc, std::move(store), own_port, counter_fresh, &fresh_n);
  const std::string code = ga::make_code(own.store, 1, g_unix, fresh_of(2)).code;

  gs::ServerConfig c;
  c.map = "arena";
  c.maxclients = 4;
  c.login.login = 1;
  c.accounts = &own;
  c.unix_us = unix_now;
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, se::qw_game(), c, &port, nullptr, error), "server_open: " + error);
  if (!error.empty()) return;
  se::QwClientEnd ends[3];
  const char* names[3] = {"nic", "N1clas", "watcher"};
  bool said = false;
  for (int f = 0; f < 77 * 8; f++) {
    const int64_t now = s.now_us;
    g_unix = kUnix0 + now;
    gn::sim_advance(net, now);
    for (int i = 0; i < 3; i++) {
      if (ends[i].transport == nullptr) {
        gn::open_sim_transport(ct[i], net, gn::sim_address(static_cast<uint32_t>(20 + i), 27001));
        se::ClientConfig cc;
        cc.name = names[i];
        cc.files = {"skins/base.pcx"};
        cc.qport = static_cast<uint16_t>(100 + i);
        cc.spectator = i == 2;
        se::client_start(ends[i], ct[i], gn::sim_address(0, 27500), cc, 0);
      }
      if (i == 0 && !said && ends[0].stage == se::ClientStage::active && now > 3000000) {
        se::client_command(ends[0], "say \"login niclas " + code + "\"");
        said = true;
      }
      se::client_tick(ends[i], now);
    }
    gs::server_frame(s);
  }
  CHECK(said);
  const se::QwClientEnd& me = ends[0];
  CHECK(me.playernum >= 0);
  if (me.playernum < 0) return;
  const std::string& info = ends[2].userinfos[me.playernum];
  CHECK_MSG(se::info_get(info, "*auth") == "Niclas",
            "*auth: '" + se::info_get(info, "*auth") + "'");
  CHECK_MSG(se::info_get(info, "name") == "Niclas", "name: '" + se::info_get(info, "name") + "'");
  const std::string guest = se::info_get(ends[2].userinfos[ends[1].playernum], "name");
  CHECK_MSG(guest != "N1clas" && guest.find("player") != std::string::npos, "guest: " + guest);
  for (const std::string& line : ends[2].prints) CHECK(line.find(code) == std::string::npos);
  bool told = false;
  for (const std::string& line : ends[2].prints)
    told = told || line.find("Niclas logged in.") != std::string::npos;
  CHECK(told);
}

TEST(classic_login_on_without_a_service_refuses_to_start) {
  gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  gs::ServerConfig c;
  c.map = "arena";
  c.login.login = 1;
  gs::Server s;
  std::string error;
  CHECK(!gs::server_open(s, se::qw_game(), c, &port, nullptr, error));
  CHECK(error.find("sv_accountmaster") != std::string::npos);
}

namespace {

// Our own client joining a server that is its own master, over the simulated network; the master
// answers on a network of its own run on the wall clock (the client asks it on the wall clock).
struct OwnClient {
  gn::SimNetwork net = gn::make_sim_network(4, gn::LinkConditions{});
  gn::SimNetwork mnet = gn::make_sim_network(5, gn::LinkConditions{});
  gn::Transport port, ct, master_port, login_port, other_port;
  uint64_t fresh_n = 1;
  ga::Service own;
  gs::Server s;
  se::Remote remote;
  std::vector<std::string> said;
  std::string path;
  ga::JoinKey jk;  // a sealed server's host key (`sealed`)
  // `routed`: the server and the window each behind a home router, the match listed at a
  // rendezvous, the window started later from the browser's row (`join_listed`).
  bool routed = false;
  gn::Transport rv_port, browser_port;
  gn::Rendezvous rv;
  gn::Directory d;
  se::ClientConfig cc;

  // `sealed`: the server's native node sealed with its own master's host key, and the window
  // asking for the native protocol.
  bool start(bool same_master, bool sealed = false, bool behind_routers = false) {
    g_unix = kUnix0;
    routed = behind_routers;
    const gn::Address rv_at = gn::sim_address(9, gn::kRendezvousPort);
    if (routed) {
      for (uint32_t node : {0u, 20u}) {
        gn::NatConfig nat;
        nat.kind = gn::NatKind::port_restricted;
        nat.public_node = node + 10;
        nat.inside = {node};
        gn::sim_add_nat(net, nat);
      }
      gn::open_sim_transport(rv_port, net, rv_at);
      gn::rendezvous_init(rv, {}, rv_port);
    }
    gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
    gn::open_sim_transport(ct, net, gn::sim_address(20, 27001));
    gn::open_sim_transport(master_port, mnet, gn::sim_address(8, ga::kAccountPort));
    gn::open_sim_transport(login_port, mnet, gn::sim_address(20, 5000));
    ga::Store store;
    ga::store_init(store, ga::HashCost{8, 1});
    ga::create(store, "Niclas", "correct horse", g_unix, fresh_of(1));
    ga::create(store, "Ann", "battery staple", g_unix, fresh_of(2));
    ga::ServiceConfig sc;
    ga::service_init(own, sc, std::move(store), master_port, counter_fresh, &fresh_n);
    // The file `account signin` leaves, its ticket signed by this master or another.
    ga::Service other;
    if (!same_master) {
      ga::Store o;
      ga::store_init(o, ga::HashCost{8, 1});
      ga::ServiceConfig oc;
      oc.seed[0] = 99;
      gn::open_sim_transport(other_port, mnet, gn::sim_address(9, ga::kAccountPort));
      ga::service_init(other, oc, std::move(o), other_port, counter_fresh, &fresh_n);
    }
    const ga::Service& signer = same_master ? own : other;
    const ga::Ticket t = ga::ticket_issue(signer.keys, 1, "Niclas", g_unix / 1000000);
    uint8_t bytes[ga::kTicketMax];
    const size_t n = ga::ticket_write(t, bytes, sizeof bytes);
    ga::AccountFile f;
    f.master = gn::to_string(gn::sim_address(8, ga::kAccountPort));
    f.key = gn::key_to_hex(ga::service_key(signer));
    f.name = "Niclas";
    f.ticket = ga::bytes_to_hex(std::vector<uint8_t>(bytes, bytes + n));
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "ge_se_classic_login_test";
    path = (dir / (same_master ? "same.txt" : "other.txt")).string();
    ga::account_file_write(path, f);

    gs::ServerConfig c;
    c.map = "arena";
    c.maxclients = 4;
    c.login.login = 1;
    c.accounts = &own;
    c.unix_us = unix_now;
    if (sealed) {
      ga::service_host_key(own, ga::service_key(own), jk.host_id, jk.key);
      jk.tag = gn::key_to_hex(ga::service_key(own)).substr(0, 16);
      jk.ready = true;
      c.join_key = &jk;
    }
    if (routed) {
      c.rendezvous = gn::to_string(rv_at);
      c.visibility = "listed";
    }
    std::string error;
    if (!gs::server_open(s, se::qw_game(), c, &port, nullptr, error)) return false;
    cc.native = sealed;
    cc.name = "nic";
    cc.files = {"skins/base.pcx"};
    if (routed) {
      gn::open_sim_transport(browser_port, net, gn::sim_address(20, 27002));
      gn::DirectoryConfig dc;
      dc.protocol = se::qw_query().listing;
      dc.rendezvous = rv_at;
      dc.seed = 5;
      gn::directory_init(d, dc, browser_port);
      return true;
    }
    begin(gn::sim_address(0, 27500));
    return true;
  }

  void begin(const gn::Address& at) {
    se::remote_start(remote, ct, at, cc);
    se::remote_login_from(remote, path, unix_now, &login_port);
    remote.login->fresh = counter_fresh;
    remote.login->fresh_ctx = &fresh_n;
  }

  // The browser's row for the listed match, joined as JOIN A GAME does when it never answers:
  // by its session, and for a sealed node by its host id and its master's tag.
  bool join_listed() {
    for (int f = 0; f < 300 && d.entries.empty(); f++) {
      if (f == 100) gn::directory_refresh(d, s.now_us);
      run(1);
    }
    if (d.entries.size() != 1) return false;
    const gn::Advert& a = d.entries[0].advert;
    cc.reach_session = a.session;
    cc.reach_host = a.host_id;
    cc.reach_tag = a.tag;
    cc.rendezvous = gn::sim_address(9, gn::kRendezvousPort);
    begin(d.entries[0].internet);
    return true;
  }

  void run(int frames) {
    for (int f = 0; f < frames; f++) {
      const int64_t before = s.now_us;
      gs::server_frame(s);
      g_unix = kUnix0 + s.now_us;
      gn::sim_advance(net, s.now_us);
      gn::sim_advance(mnet, g_unix);
      ga::service_update(own, g_unix);
      gn::sim_advance(mnet, g_unix);
      if (routed) {
        gn::rendezvous_update(rv, s.now_us);
        gn::directory_update(d, s.now_us);
      }
      if (shooters_edge::net::q1_join(remote).end.cfg.name.empty()) continue;  // not started yet
      se::remote_step(remote, static_cast<double>(s.now_us - before) * 1e-6, said);
    }
  }

  bool told(const std::string& part) const {
    for (const std::string& l : said)
      if (l.find(part) != std::string::npos) return true;
    for (const std::string& l : shooters_edge::net::q1_join(remote).end.prints)
      if (l.find(part) != std::string::npos) return true;
    return false;
  }
};

}  // namespace

TEST(classic_login_our_client_logs_itself_in_by_its_ticket) {
  OwnClient w;
  CHECK(w.start(true));
  w.run(77 * 6);
  CHECK(shooters_edge::net::q1_join(w.remote).end.stage == se::ClientStage::active);
  CHECK_MSG(w.told("Logging in as Niclas."), "the client did not try");
  CHECK_MSG(w.told("Niclas logged in."), "the server did not log it in");
  const int me = shooters_edge::net::q1_join(w.remote).end.playernum;
  CHECK(me >= 0);
  if (me < 0) return;
  CHECK(se::info_get(shooters_edge::net::q1_join(w.remote).end.userinfos[me], "*auth") == "Niclas");
  CHECK(se::info_get(shooters_edge::net::q1_join(w.remote).end.serverinfo, se::kAccountKeyInfo) ==
        gn::key_to_hex(ga::service_key(w.own)).substr(0, 16));
}

TEST(classic_login_our_client_shows_friends_where_it_plays_and_says_their_invites) {
  OwnClient w;
  CHECK(w.start(true));
  ga::friend_ask(w.own.friends, 1, 2);
  ga::friend_ask(w.own.friends, 2, 1);
  w.run(77 * 6);
  CHECK(shooters_edge::net::q1_join(w.remote).end.stage == se::ClientStage::active);
  const ga::Presence seen = ga::presence_of(w.own.friends, 1, g_unix / 1000000, 2);
  CHECK(seen.state == ga::PresenceState::playing);
  CHECK(seen.game == "shooters_edge");
  CHECK(seen.where == w.remote.server_name);
  CHECK(seen.words == "arena");
  CHECK(ga::invite_send(w.own.friends, 2, 1, {0, "shooters_edge", "10.0.0.9:27500", "2on2?", 0},
                        g_unix / 1000000));
  w.run(77 * 20);
  CHECK_MSG(w.told("Ann invites you to join them on 10.0.0.9:27500: 2on2?"), "no invite said");
  CHECK(w.told("Type connect 10.0.0.9:27500 to join."));
  se::remote_disconnect(w.remote);
  for (int i = 0; i < 10; i++) {
    g_unix += 20000;
    gn::sim_advance(w.mnet, g_unix);
    ga::service_update(w.own, g_unix);
  }
  CHECK(ga::presence_of(w.own.friends, 1, g_unix / 1000000, 2).state == ga::PresenceState::offline);
}

TEST(classic_login_our_client_finds_a_ranked_game_and_is_given_its_server) {
  OwnClient w;
  CHECK(w.start(true));
  ga::service_offer(w.own, gn::Key{}, "id1", "1on1", "203.0.113.4:27500", 8, g_unix / 1000000);
  CHECK(ga::matchmaker_join(w.own.matchmaker, w.own.matches.ladder, 2, "id1", "1on1", "",
                            g_unix / 1000000) == ga::QueueAnswer::queued);
  std::string said;
  CHECK_MSG(se::remote_ranked(w.remote, "id1", "1on1", "", said), said);
  CHECK(said == "Looking for a ranked 1on1 game as Niclas.");
  std::string found;
  for (int f = 0; f < 77 * 3 && found.empty(); f++) {
    w.run(1);
    found = se::remote_queue_step(w.remote, w.said);
  }
  CHECK(found == "203.0.113.4:27500");
  CHECK(w.told("Game found: 1on1 against Ann on 203.0.113.4:27500."));
  CHECK(!se::remote_ranked_leave(w.remote));  // found: nothing to leave
}

TEST(classic_login_our_client_with_another_masters_ticket_stays_a_guest) {
  OwnClient w;
  CHECK(w.start(false));
  w.run(77 * 6);
  CHECK(shooters_edge::net::q1_join(w.remote).end.stage == se::ClientStage::active);
  CHECK(!w.told("Logging in as"));
  CHECK(!w.told("logged in."));
}

// SECURE JOINS (M18x): on a server whose node is sealed with its master's host key, the window's
// account buys a connect token for it and joins through the node, then logs in as before; with
// another master's account it joins the classic way, at once.
TEST(classic_login_our_client_joins_a_sealed_node_with_its_accounts_token) {
  OwnClient w;
  CHECK(w.start(true, true));
  w.run(77 * 6);
  CHECK(shooters_edge::net::q1_join(w.remote).end.stage == se::ClientStage::active);
  CHECK_MSG(shooters_edge::net::q1_join(w.remote).end.tunnel != nullptr &&
                gn::tunnel_joined(*shooters_edge::net::q1_join(w.remote).end.tunnel),
            "the window did not join through the sealed node");
  CHECK(shooters_edge::net::q1_join(w.remote).end.join.have);
  CHECK(shooters_edge::net::q1_join(w.remote).end.tunnel->stats.plain_out == 0);
  CHECK_MSG(w.told("Niclas logged in."), "the server did not log it in");
}

// A sealed match behind a home router (M18x): its listing carries its host id and its master's
// tag, so the window buys the token from that master and reaches the node through the
// rendezvous with it.
TEST(classic_login_a_sealed_match_behind_a_router_is_reached_with_the_accounts_token) {
  OwnClient w;
  CHECK(w.start(true, true, true));
  CHECK_MSG(w.join_listed(), std::to_string(w.d.entries.size()));
  if (w.d.entries.empty()) return;
  const gn::Advert& a = w.d.entries[0].advert;
  CHECK((a.flags & gn::kAdvertSealed) != 0);
  CHECK(a.host_id == w.jk.host_id);
  CHECK(a.tag == std::strtoull(w.jk.tag.c_str(), nullptr, 16));
  w.run(77 * 8);
  CHECK(shooters_edge::net::q1_join(w.remote).end.join.have);
  const gn::Tunnel* t = shooters_edge::net::q1_join(w.remote).end.tunnel.get();
  CHECK(t != nullptr && t->reach != nullptr);
  if (t == nullptr || t->reach == nullptr) return;
  CHECK_MSG(t->reach->state == gn::ReachState::connected, gn::reach_state_name(t->reach->state));
  CHECK_MSG(shooters_edge::net::q1_join(w.remote).end.stage == se::ClientStage::active,
            shooters_edge::net::q1_join(w.remote).end.refused.empty()
                ? "not active"
                : shooters_edge::net::q1_join(w.remote).end.refused);
  CHECK(t->stats.plain_out == 0);
  CHECK_MSG(w.told("Niclas logged in."), "the server did not log it in");
}

TEST(classic_login_another_masters_account_joins_a_sealed_server_classically) {
  OwnClient w;
  CHECK(w.start(false, true));
  w.run(77 * 6);
  CHECK(shooters_edge::net::q1_join(w.remote).end.stage == se::ClientStage::active);
  CHECK(shooters_edge::net::q1_join(w.remote).end.tunnel == nullptr);
  CHECK(shooters_edge::net::q1_join(w.remote).end.join.skip);
}

TEST(classic_login_on_the_window_s_own_match) {
  namespace cl = shooters_edge::client;
  g_unix = kUnix0;
  ge::quakec::Progs progs;
  std::string error;
  CHECK_MSG(cl::baseline_progs(progs, error), error);
  gn::SimNetwork net = gn::make_sim_network(6, gn::LinkConditions{});
  gn::Transport port, client_port, own_port;
  gn::open_sim_transport(port, net, gn::sim_address(0, 27500));
  gn::open_sim_transport(client_port, net, gn::sim_address(1, 27001));
  gn::open_sim_transport(own_port, net, gn::sim_address(8, ga::kAccountPort));
  uint64_t fresh_n = 1;
  ga::Store store;
  ga::store_init(store, ga::HashCost{8, 1});
  ga::create(store, "Niclas", "correct horse", g_unix, fresh_of(1));
  ga::Service own;
  ga::service_init(own, ga::ServiceConfig{}, std::move(store), own_port, counter_fresh, &fresh_n);
  const std::string code = ga::make_code(own.store, 1, g_unix, fresh_of(2)).code;

  cl::Listen l;
  cl::ListenOptions opt = se::listen_options();
  opt.transport = &port;
  opt.player = "host";
  opt.login.login = 1;
  opt.accounts = &own;
  opt.unix_us = unix_now;
  cl::SearchPath none;
  auto map = cl::load_named_map(none, "arena", error);
  CHECK_MSG(map != nullptr, error);
  CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
  if (l.match == nullptr) return;
  se::QwClientEnd visitor;
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.files = {"skins/base.pcx"};
  se::client_start(visitor, client_port, gn::sim_address(0, 27500), cc, 0);
  ge::shooter::MoveCmd idle;
  bool said = false;
  for (int f = 0; f < 77 * 6; f++) {
    const int64_t now = l.match->now_us;
    g_unix = kUnix0 + now;
    gn::sim_advance(net, now);
    if (!said && visitor.stage == se::ClientStage::active && now > 3000000) {
      se::client_command(visitor, "login niclas " + code);
      said = true;
    }
    se::client_tick(visitor, now);
    cl::listen_frame(l, idle);
  }
  CHECK(said);
  CHECK(visitor.playernum >= 0);
  if (visitor.playernum < 0) return;
  CHECK(se::info_get(visitor.userinfos[visitor.playernum], "*auth") == "Niclas");
  CHECK(se::info_get(visitor.serverinfo, se::kAccountKeyInfo) ==
        gn::key_to_hex(ga::service_key(own)).substr(0, 16));
  // The window's own player is never asked to log in.
  CHECK(se::info_get(visitor.userinfos[0], "name") == "host");
  cl::listen_stop(l);
}
