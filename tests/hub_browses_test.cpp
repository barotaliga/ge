// engine/hub/browses.hpp: two games' servers in one index, over the simulated network, each game
// with a status protocol of its own (a query byte and a reply byte that differ). Each browse reads
// only its own game's answers; a game with many servers stops at its share and leaves the other
// room; dropping a silent server of one leaves the other's; results say which game was played; the
// settings `hub_browse_master_<game>` and the ones with no game's name find their game, and a game
// the hub does not show is not browsed.
//
// ge:summary Test: two games browsed side by side, a query and a share each, and their settings
// ge:keywords test hub browse browses several-games share crowding settings hub_browse_master
// ge:skill net testing
#include "hub/browses.hpp"

#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/config.hpp"
#include "net/sim_network.hpp"

using namespace ge::hub;
namespace gn = ge::net;

namespace {

constexpr uint16_t kPort = 26000;

// The toy protocol of a game: asked `Ask`, a server answers `Reply` and its map's name.
template <char Ask>
size_t ask(uint8_t* out, size_t cap) {
  if (cap < 1) return 0;
  out[0] = Ask;
  return 1;
}

template <char Reply>
bool read(const uint8_t* data, size_t size, gn::ServerInfo& out) {
  if (size < 1 || data[0] != static_cast<uint8_t>(Reply)) return false;
  out = gn::ServerInfo{};
  out.map.assign(reinterpret_cast<const char*>(data) + 1, size - 1);
  out.name = std::string("server of ") + Reply;
  out.max_players = 4;
  out.roster = {{"ann", "", 5, 20, false}, {"bo", "", 3, 20, false}};
  return true;
}

gn::ServerQuery alpha() { return {ask<'a'>, read<'A'>, nullptr, nullptr}; }
gn::ServerQuery beta() { return {ask<'b'>, read<'B'>, nullptr, nullptr}; }

struct Server {
  gn::Transport t;
  char asked, answers;
  bool silent = false;
  std::string map = "yard";
};

struct World {
  gn::SimNetwork net = gn::make_sim_network(3, gn::LinkConditions{});
  std::vector<std::unique_ptr<Server>> servers;
  gn::Transport a_socket, b_socket;
  Poller poller;
  Browse a, b;
  Results results;

  World(int of_alpha, int of_beta, int share) {
    gn::open_sim_transport(a_socket, net, gn::sim_address(1, 27001));
    gn::open_sim_transport(b_socket, net, gn::sim_address(1, 27002));
    poller_init(poller, PollerConfig{}, 0);
    BrowseConfig ca, cb;
    ca.game = "alpha";
    cb.game = "beta";
    ca.max_nodes = cb.max_nodes = share;
    ca.refresh_us = cb.refresh_us = 5000000;
    ca.drop_us = cb.drop_us = 12000000;
    a.into = b.into = &results;
    for (int i = 0; i < of_alpha; i++) ca.servers.push_back(add(100 + i, 'a', 'A'));
    for (int i = 0; i < of_beta; i++) cb.servers.push_back(add(300 + i, 'b', 'B'));
    // Each game's list names one server of the other game too, as a stale list may.
    if (of_alpha > 0) cb.servers.push_back(ca.servers.front());
    if (of_beta > 0) ca.servers.push_back(cb.servers.front());
    browse_init(a, ca, alpha(), a_socket, 0);
    browse_init(b, cb, beta(), b_socket, 0);
  }
  gn::Address add(int node, char asked, char answers) {
    servers.push_back(std::make_unique<Server>());
    Server& s = *servers.back();
    s.asked = asked;
    s.answers = answers;
    const gn::Address at = gn::sim_address(static_cast<uint32_t>(node), kPort);
    gn::open_sim_transport(s.t, net, at);
    return at;
  }
  void run(int64_t from, int64_t to) {
    uint8_t buf[256];
    gn::Address at;
    for (int64_t now = from; now <= to; now += 5000) {
      gn::sim_advance(net, now);
      for (const std::unique_ptr<Server>& s : servers) {
        while (gn::transport_receive(s->t, buf, sizeof buf, at, now) >= 0) {
          if (s->silent || buf[0] != static_cast<uint8_t>(s->asked)) continue;
          const std::string r = s->answers + s->map;
          gn::transport_send(s->t, at, reinterpret_cast<const uint8_t*>(r.data()), r.size(), now);
        }
      }
      browse_update(a, poller, now, 1000);
      browse_update(b, poller, now, 1000);
    }
  }
  int of(const std::string& game) const {
    int n = 0;
    for (const HubNode& x : poller.nodes) n += x.browsed_for == game ? 1 : 0;
    return n;
  }
};

HubSpec two_games() {
  HubSpec s;
  s.game = "Two Games";
  s.games = {"alpha", "beta", "gamma"};
  HubGame a, b, c;
  a.id = "alpha";
  a.name = "Alpha";
  a.browse = alpha();
  a.known_masters = [] { return std::vector<std::string>{"127.0.0.1:1001"}; };
  b.id = "beta";
  b.name = "Beta";
  b.browse = beta();
  b.known_masters = [] { return std::vector<std::string>{"127.0.0.1:1002"}; };
  c.id = "gamma";  // its servers are not browsed
  c.name = "Gamma";
  s.plays = {a, b, c};
  return s;
}

}  // namespace

TEST(each_game_reads_only_its_own_servers) {
  World w(3, 2, 0);
  w.run(0, 3000000);
  CHECK(w.poller.nodes.size() == 5 && w.of("alpha") == 3 && w.of("beta") == 2);
  for (const HubNode& n : w.poller.nodes)
    CHECK(n.have && n.status.name == (n.browsed_for == "alpha" ? "server of A" : "server of B"));
}

TEST(a_crowd_of_one_game_leaves_the_other_its_share) {
  World w(30, 4, 8);
  w.run(0, 4000000);
  CHECK_MSG(w.of("alpha") == 8, std::to_string(w.of("alpha")));
  CHECK(w.of("beta") == 4);
}

TEST(a_silent_game_loses_only_its_own_servers) {
  World w(2, 2, 0);
  w.run(0, 3000000);
  for (const std::unique_ptr<Server>& s : w.servers) s->silent = s->asked == 'a';
  w.run(3005000, 22000000);
  CHECK(w.of("alpha") == 0 && w.of("beta") == 2);
}

TEST(a_result_says_which_game_was_played) {
  World w(1, 1, 0);
  w.run(0, 3000000);
  for (const std::unique_ptr<Server>& s : w.servers) s->map = "keep";  // the match is over
  w.run(3005000, 9000000);
  CHECK(w.results.kept.size() == 2);
  if (w.results.kept.size() == 2)
    CHECK(w.results.kept[0].game != w.results.kept[1].game && !w.results.kept[0].game.empty());
}

TEST(each_games_masters_are_its_own) {
  const HubSpec spec = two_games();
  HubOptions o;
  std::string error;
  seed_browse_games(spec, o);
  CHECK(o.browse_games.size() == 2 && o.browse_games.count("gamma") == 0);
  hub_shared_masters(spec, o);
  CHECK_MSG(o.browse_masters == "127.0.0.1:1001", o.browse_masters);  // the first game's
  CHECK(o.browse_games["alpha"].masters.empty());
  CHECK(o.browse_games["beta"].masters == "127.0.0.1:1002");
  CHECK(hub_options({"--browse-master-beta=127.0.0.1:1003", "--browse-server-beta=127.0.0.1:1004"},
                    o, error));
  CHECK(o.browse_games["beta"].masters == "127.0.0.1:1003");

  // Opened: a browse each with that game's words, and a line for each.
  Browses b;
  std::vector<std::string> lines;
  gn::Address at;
  gn::parse_address("127.0.0.1:0", at);
  CHECK(browses_open(b, spec, o, {}, 100, at, 0, lines, error));
  CHECK(b.games.size() == 2 && lines.size() == 2);
  if (b.games.size() == 2) {
    CHECK(b.games[0]->browse.config.game == "alpha" && b.games[1]->browse.config.game == "beta");
    CHECK(b.games[1]->browse.config.servers.size() == 1);
    CHECK(b.games[0]->browse.config.max_nodes == 50);
    CHECK(browses_lines(b)[1].find("Beta browse: ") == 0);
  }
  // A game the hub does not show is not browsed.
  lines.clear();
  CHECK(browses_open(b, spec, o, {"beta"}, 100, at, 0, lines, error));
  CHECK(b.games.size() == 1 && b.games[0]->browse.config.game == "beta");
  // Words for a game the hub does not play are said and left out.
  o.browse_games["delta"].masters = "127.0.0.1:1009";
  lines.clear();
  CHECK(browses_open(b, spec, o, {}, 100, at, 0, lines, error) && b.games.size() == 2);
  CHECK(lines.front().find("hub_browse_master_delta names no game") == 0);
  browses_close(b);
}

TEST(a_hub_of_one_game_browses_as_before) {
  HubSpec spec;
  spec.game = "One Game";
  HubOptions o;
  o.browse_masters = "127.0.0.1:1001";
  Browses b;
  std::vector<std::string> lines;
  std::string error;
  gn::Address at;
  gn::parse_address("127.0.0.1:0", at);
  CHECK(!browses_open(b, spec, o, {}, 100, at, 0, lines, error));  // no query to browse with
  CHECK(error.find("One Game's servers have no status query") == 0);
  spec.browse = alpha();
  CHECK(browses_open(b, spec, o, {}, 100, at, 0, lines, error) && b.games.size() == 1);
  CHECK(browses_lines(b)[0].find("browse: ") == 0);
  // Served on loopback, it still asks from a socket another machine can answer.
  const gn::Address from = b.games[0]->socket.local;
  CHECK_MSG(from == gn::ipv4(0, 0, 0, 0, from.port), gn::to_string(from));
  browses_close(b);
}
