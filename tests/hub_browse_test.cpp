// engine/hub/browse.hpp over the simulated network, with a toy status protocol of the test's own
// (a query `?`, a reply `!name|map|mode|state|max|roster`, the roster `name:team:frags:s;...`; a
// master's `M` answered `L` then four-byte node ids): a server's answer read into the record
// (spectators flagged, teams added up, the phase from its state); servers from a master and by
// name land in the index as browsed nodes the poller never asks; a change is counted; a server
// gone silent is dropped; the engine's own master taking a browsed node over; a refresh replayed
// to the bit.
//
// ge:summary Test: the hub's browse: foreign status answers as records, merged, dropped, replayed
// ge:keywords test hub browse classic adapter status_of server-list merge drop browsed replay
// ge:skill net testing
#include "hub/browse.hpp"

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/sim_network.hpp"

using namespace ge::hub;
namespace gn = ge::net;

namespace {

constexpr uint16_t kPort = 26000;

std::vector<std::string> split(const std::string& text, char sep) {
  std::vector<std::string> f;
  size_t at = 0;
  for (;;) {
    const size_t bar = text.find(sep, at);
    f.push_back(text.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
    if (bar == std::string::npos) return f;
    at = bar + 1;
  }
}

size_t toy_query(uint8_t* out, size_t cap) {
  if (cap < 1) return 0;
  out[0] = '?';
  return 1;
}

bool toy_read(const uint8_t* data, size_t size, gn::ServerInfo& out) {
  if (size < 1 || data[0] != '!') return false;
  const std::vector<std::string> f =
      split(std::string(reinterpret_cast<const char*>(data) + 1, size - 1), '|');
  if (f.size() != 6) return false;
  out = gn::ServerInfo{};
  out.name = f[0];
  out.map = f[1];
  out.mode = f[2];
  out.state = f[3];
  out.max_players = std::atoi(f[4].c_str());
  if (!f[5].empty()) {
    for (const std::string& p : split(f[5], ';')) {
      const std::vector<std::string> q = split(p, ':');
      if (q.size() != 4) return false;
      out.roster.push_back({q[0], q[1], std::atoi(q[2].c_str()), 20, q[3] == "s"});
    }
  }
  out.keys = {{"hostname", out.name}, {"map", out.map}};
  return true;
}

size_t toy_master(uint8_t* out, size_t cap) {
  if (cap < 1) return 0;
  out[0] = 'M';
  return 1;
}

bool toy_read_master(const uint8_t* data, size_t size, std::vector<gn::Address>& out) {
  if (size < 1 || data[0] != 'L') return false;
  for (size_t at = 1; at + 4 <= size; at += 4) {
    uint32_t node = 0;
    std::memcpy(&node, data + at, 4);
    out.push_back(gn::sim_address(node, kPort));
  }
  return true;
}

gn::ServerQuery toy() { return {toy_query, toy_read, toy_master, toy_read_master}; }

struct Toy {
  gn::Transport t;
  std::string reply;
  bool silent = false;
};

struct World {
  gn::SimNetwork net = gn::make_sim_network(5, gn::LinkConditions{});
  std::vector<Toy> servers;
  gn::Transport master, hub, poll;  // the poller's socket is not the browse's
  std::vector<uint32_t> listed;
  Poller poller;
  Browse browse;

  explicit World(bool ask_ours = false) {
    servers.reserve(8);
    for (uint32_t n : {20u, 21u, 30u}) {
      gn::LinkConditions lc;
      lc.latency_ms = 10.0 + n;
      gn::sim_set_path(net, 1, n, lc);
    }
    add(20, "Duel Hall|tower|1on1|Countdown|2|ann::12:;bo::9:");
    add(21, "Team Two|keep|4on4||8|cy:red:20:;di:red:5:;ed:blue:11:;fy::0:s");
    add(30, "Named|halls|ffa|Standby|16|");
    gn::open_sim_transport(master, net, gn::sim_address(50, 27000));
    listed = {20, 21};
    gn::open_sim_transport(hub, net, gn::sim_address(1, 27001));
    gn::open_sim_transport(poll, net, gn::sim_address(1, 27003));
    PollerConfig pc;  // no engine master: the browse alone fills the index
    poller_init(poller, pc, 0);
    BrowseConfig bc;
    bc.masters = {gn::sim_address(50, 27000)};
    bc.servers = {gn::sim_address(30, kPort)};
    bc.refresh_us = 10000000;
    bc.drop_us = 25000000;
    bc.ask_ours = ask_ours;
    browse_init(browse, bc, toy(), hub, 0);
  }
  void add(uint32_t node, const std::string& reply) {
    servers.push_back({});
    gn::open_sim_transport(servers.back().t, net, gn::sim_address(node, kPort));
    servers.back().reply = reply;
  }
  void run(int64_t from, int64_t to) {
    uint8_t buf[2048];
    gn::Address at;
    gn::Transport none;
    for (int64_t now = from; now <= to; now += 5000) {
      gn::sim_advance(net, now);
      for (Toy& s : servers) {
        while (gn::transport_receive(s.t, buf, sizeof buf, at, now) >= 0) {
          if (s.silent) continue;
          const std::string r = "!" + s.reply;
          gn::transport_send(s.t, at, reinterpret_cast<const uint8_t*>(r.data()), r.size(), now);
        }
      }
      while (gn::transport_receive(master, buf, sizeof buf, at, now) >= 0) {
        std::vector<uint8_t> r = {'L'};
        for (uint32_t n : listed) {
          const auto* p = reinterpret_cast<const uint8_t*>(&n);
          r.insert(r.end(), p, p + 4);
        }
        gn::transport_send(master, at, r.data(), r.size(), now);
      }
      browse_update(browse, poller, now);
      poller_update(poller, poll, now);  // asks only the server named by hand
    }
  }
  const HubNode* node(uint32_t n) const { return poller_find(poller, gn::sim_address(n, kPort)); }
};

}  // namespace

TEST(an_answer_reads_into_a_record) {
  gn::ServerInfo info;
  const std::string reply =
      "!Team Two|keep|4on4|Countdown|8|cy:red:20:;di:red:5:;ed:blue:11:;fy::0:s";
  CHECK(toy_read(reinterpret_cast<const uint8_t*>(reply.data()), reply.size(), info));
  const gn::Status s = status_of(info);
  CHECK(s.name == "Team Two" && s.map == "keep" && s.mode == "4on4" && s.max_players == 8);
  CHECK(s.phase == gn::StatusPhase::countdown);
  CHECK(s.players.size() == 4 && s.players[3].flags == gn::kPlayerSpectator);
  CHECK(s.players[0].score == 20 && s.players[0].ping_ms == 20);
  CHECK(s.teams.size() == 2 && s.teams[0].name == "red" && s.teams[0].score == 25);
  CHECK(s.teams[1].name == "blue" && s.teams[1].score == 11);
  CHECK(s.keys.size() == 2 && s.keys[0].first == "hostname");
  // The answer has no team colours: a colour's name is that colour, a clan's tag one of a set.
  CHECK(s.teams[0].colour >> 16 > (s.teams[0].colour & 0xff));  // red
  CHECK((s.teams[1].colour & 0xff) > s.teams[1].colour >> 16);  // blue
  gn::ServerInfo clans;
  clans.roster = {{"a", "abc", 3, 0, false}, {"b", "xyz", 4, 0, false}};
  const gn::Status c = status_of(clans);
  CHECK(c.teams[0].colour != 0 && c.teams[1].colour != 0 && c.teams[0].colour != c.teams[1].colour);
  gn::ServerInfo one;
  one.state = "Standby";
  one.roster = {{"a", "red", 3, 0, false}, {"b", "red", 4, 0, false}};
  const gn::Status solo = status_of(one);
  CHECK(solo.teams.empty());  // one team named is no team game
  CHECK(solo.phase == gn::StatusPhase::lobby);
  one.state = "";
  CHECK(status_of(one).phase == gn::StatusPhase::playing);
}

TEST(servers_from_the_master_and_by_name_are_browsed_nodes) {
  World w;
  w.run(0, 3000000);
  CHECK(w.poller.nodes.size() == 3);
  for (const HubNode& n : w.poller.nodes) {
    CHECK(n.browsed && n.have);
  }
  CHECK(w.node(21)->status.teams.size() == 2);
  CHECK(w.node(20)->status.phase == gn::StatusPhase::countdown);
  CHECK(w.node(30)->status.phase == gn::StatusPhase::lobby);
  CHECK(w.poller.stats.asks == 0);  // the engine's status ask goes to none of them
  CHECK(w.browse.stats.added == 3 && w.browse.stats.merged == 3);
  // The next refresh hears the same: merged again, nothing changed.
  w.run(3005000, 13000000);
  CHECK(w.browse.stats.refreshes == 2 && w.browse.stats.merged == 6);
  CHECK(w.browse.stats.changes == 3);  // the first record of each
  // A frag lands: a change.
  w.servers[0].reply = "Duel Hall|tower|1on1||2|ann::13:;bo::9:";
  w.run(13005000, 23000000);
  CHECK(w.browse.stats.changes == 4);
  CHECK(w.node(20)->status.players[0].score == 13);
  CHECK(w.node(20)->status.phase == gn::StatusPhase::playing);
}

TEST(our_own_server_named_by_hand_shows_its_sides) {
  World w(true);
  // Its game's own answer has no word for the sides; the engine's record of the same server does.
  w.servers[2].reply = "Named|halls|ffa||16|ann::3:;bo::9:";
  w.run(0, 1000000);
  // The engine's status ask goes to the one named by hand alone.
  CHECK(w.poller.stats.asks > 0 && w.node(30)->both && !w.node(20)->both && !w.node(21)->both);
  CHECK(w.node(30)->status.teams.empty() && w.node(30)->status.players[0].team.empty());
  HubNode* n = nullptr;
  for (HubNode& one : w.poller.nodes)
    if (one.address == gn::sim_address(30, kPort)) n = &one;
  CHECK(n != nullptr);
  if (n == nullptr) return;
  gn::Status own;
  own.phase = gn::StatusPhase::countdown;
  own.players.resize(2);
  own.players[0].name = "ann";
  own.players[0].team = "red";
  own.players[1].name = "bo";
  own.players[1].team = "blue";
  own.teams = {{"red", 0, 0}, {"blue", 1, 0}};
  own.keys = {{"map", "other"}, {"round", "2"}};
  // The ask that is out is answered: the cookie, then the record.
  w.poller.config.protocol = gn::protocol_id("hub_test", 1);
  n->asked_us = -1;
  n->due_us = 1000000;
  for (int64_t now = 1005000; now < 2500000; now += 5000) {
    uint8_t buf[2048], out[gn::kMaxDatagram];
    gn::Address at;
    gn::sim_advance(w.net, now);
    for (int k = 0; (k = gn::transport_receive(w.servers[2].t, buf, sizeof buf, at, now)) >= 0;) {
      const size_t a = gn::status_answer(buf, static_cast<size_t>(k), at, w.poller.config.protocol,
                                         7, now, own, out, sizeof out);
      if (a) gn::transport_send(w.servers[2].t, at, out, a, now);
    }
    poller_pump(w.poller, w.poll, now);
    browse_update(w.browse, w.poller, now);
  }
  const HubNode* got = w.node(30);
  CHECK(got && got->own_us > 0 && !got->own_new);
  CHECK(got->status.teams.size() == 2 && got->status.teams[0].name == "blue");
  CHECK(got->status.teams[0].colour != 0 && got->status.players[0].team == "red");
  CHECK(got->status.phase == gn::StatusPhase::countdown && got->status.name == "Named");
  // The answer's own keys stay, the record's others join them.
  CHECK(got->status.keys.size() == 3 && got->status.keys[1].second == "halls");
  CHECK(got->status.keys[2].first == "round");
}

TEST(a_carried_server_is_asked_between_the_refreshes) {
  World w;
  w.poller.config.busy_us = 1000000;
  w.run(0, 3000000);
  // The hub's own relay carries the first server: a TV node that names it as its source.
  HubNode tv;
  tv.address = gn::sim_address(60, kPort);
  tv.kind = gn::NodeKind::tv;
  tv.have = true;
  tv.status.keys = {{std::string(kSourceKey), gn::to_string(gn::sim_address(20, kPort))},
                    {"delay_s", "45"}};
  w.poller.nodes.push_back(tv);
  w.servers[0].reply = "Duel Hall|tower|1on1||2|ann::13:;bo::9:";
  w.servers[1].reply = "Team Two|keep|4on4||8|cy:red:30:;di:red:5:;ed:blue:11:;fy::0:s";
  w.run(3005000, 5000000);
  CHECK(w.browse.stats.refreshes == 1);
  CHECK(w.node(20)->status.players[0].score == 13);
  CHECK(w.node(20)->status.streams.size() == 1);       // still carried after the answer
  CHECK(w.node(20)->status.streams[0].delay_s == 45);  // as far behind as the TV says
  CHECK(w.node(21)->status.players[0].score == 20);    // the others wait for the refresh
}

TEST(a_mark_after_a_name_is_dropped) {
  World w;
  w.servers[0].reply = "Duel Hall \x8b|tower|1on1|Countdown|2|ann::12:;bo::9:";
  w.run(0, 2000000);
  int seen = 0;
  for (const HubNode& n : w.poller.nodes)
    if (n.have && n.status.map == "tower") {
      CHECK_MSG(plain_text(n.status.name).find("Duel Hall") == 0, n.status.name);
      CHECK_MSG(n.status.name.back() == 'l', n.status.name);
      seen++;
    }
  CHECK(seen == 1);
}

TEST(a_silent_server_is_dropped) {
  World w;
  w.run(0, 3000000);
  CHECK(w.poller.nodes.size() == 3);
  w.servers[2].silent = true;
  w.listed = {20};  // and the master forgets the team game
  w.run(3005000, 40000000);
  CHECK(w.poller.nodes.size() == 1 && w.node(20) != nullptr);
  CHECK(w.browse.stats.dropped == 2);
}

TEST(a_refresh_replays_to_the_bit) {
  World a, b;
  a.run(0, 23000000);
  b.run(0, 23000000);
  CHECK(a.poller.nodes.size() == b.poller.nodes.size());
  for (size_t i = 0; i < a.poller.nodes.size(); i++) {
    CHECK(a.poller.nodes[i].address == b.poller.nodes[i].address);
    CHECK(a.poller.nodes[i].record_hash == b.poller.nodes[i].record_hash);
    CHECK(a.poller.nodes[i].heard_us == b.poller.nodes[i].heard_us);
  }
  CHECK(a.poller.serial == b.poller.serial);
}

TEST(no_masters_and_no_servers_browses_nothing) {
  Browse b;
  Poller p;
  poller_init(p, PollerConfig{}, 0);
  gn::Transport t;
  browse_init(b, BrowseConfig{}, toy(), t, 0);
  CHECK(!b.on);
  browse_update(b, p, 1000000);
  CHECK(p.nodes.empty() && b.stats.refreshes == 0);
}
