// engine/hub/relays.hpp: the hub's own relays. A server that names a relay gets one TV node started
// on the first ask with the game's arguments and two ports of its own; a second ask renews it; the
// pool refuses past its size; a node pinned on the poller and its viewers keep it; idle, ended
// and silent nodes are stopped and unpinned with the reason kept for the page; the /relay page
// waits, then sends the reader to the Watch page once the broadcast is on the server's card; the
// servers page offers that Watch only when the pool is on.
//
// ge:summary Test: the hub's own relays (start, renew, pool cap, idle, ended, silent, the page)
// ge:keywords test hub relays relay qtv pool idle stop pin page watch
// ge:skill net testing
#include "hub/relays.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"
#include "temp_dir.hpp"

using namespace ge::net;
namespace fs = std::filesystem;
using namespace ge::hub;

namespace {

constexpr int64_t kS = 1'000'000;

HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  s.relay_program = "tvnode";
  s.relay_args = [](const RelayAsk& a) {
    return std::vector<std::string>{
        "--port=" + std::to_string(a.port), "--web=" + std::to_string(a.web_port),
        "--relay=" + to_string(a.relay.at), "--stream=" + a.relay.id,
        "--source=" + to_string(a.server),  "--game=" + a.game};
  };
  s.game_of = [](const Status& st) { return std::string(st.map == "dm2" ? "alpha" : "beta"); };
  return s;
}

HubNode server(uint32_t at, bool with_relay) {
  HubNode n;
  n.address = sim_address(at, 27500);
  n.kind = NodeKind::game;
  n.listed = n.have = true;
  n.status.name = "Duel <" + std::to_string(at) + ">";
  n.status.map = "dm2";
  n.status.max_players = 2;
  StatusPlayer pl;
  pl.name = "someone";
  n.status.players.push_back(pl);
  if (with_relay) {
    ServerRelay r;
    r.id = "7";
    r.title = "Duel cup";
    r.at = sim_address(at, 28000);
    r.viewers = 3;
    n.relays.push_back(r);
  }
  return n;
}

struct Fake {
  std::vector<std::vector<std::string>> spawned;
  std::vector<long> stopped;
  std::vector<long> dead;
  long next_pid = 100;
  bool refuse = false;
  std::string logs;
  std::vector<int> taken;  // ports another program has
};

Relays pool(Fake& f, int most) {
  Relays r;
  r.spawn = [&f](const std::vector<std::string>& argv, const std::string&, long& pid,
                 std::string& error) {
    if (f.refuse) {
      error = "no such program";
      return false;
    }
    f.spawned.push_back(argv);
    pid = f.next_pid++;
    return true;
  };
  r.alive = [&f](long pid, int& code) {
    code = 3;
    for (long d : f.dead)
      if (d == pid) return false;
    return true;
  };
  r.free = [&f](int port) {
    for (int t : f.taken)
      if (t == port) return false;
    return true;
  };
  r.stop = [&f](long pid) { f.stopped.push_back(pid); };
  RelayConfig c;
  c.most = most;
  c.first_port = 27970;
  c.idle_us = 60 * kS;
  c.start_us = 20 * kS;
  c.program = "/bin/tvnode";
  c.logs = f.logs;
  relays_init(r, c, spec());
  return r;
}

Poller poller() {
  Poller p;
  p.config.max_nodes = 64;
  p.nodes.push_back(server(10, true));
  p.nodes.push_back(server(11, true));
  p.nodes.push_back(server(12, false));
  p.nodes.shrink_to_fit();  // the pin moves the list: a page holding a node must look it up again
  return p;
}

// The pinned node of a run answers, with `viewers` people watching through it.
void answer(Poller& p, const RelayRun& run, int viewers) {
  for (HubNode& n : p.nodes) {
    if (!(n.address == run.node)) continue;
    n.have = true;
    n.kind = NodeKind::tv;
    n.status.keys = {{"viewers", std::to_string(viewers)}};
  }
}

}  // namespace

TEST(a_port_another_program_has_is_passed_over) {
  Fake f;
  f.taken = {27970, 27972};
  Relays r = pool(f, 1);
  Poller p = poller();
  std::string error;
  const RelayRun* run = relays_want(r, p, p.nodes[0], 1 * kS, error);
  CHECK(run != nullptr && run->port == 27974 && run->web_port == 27975);
  CHECK(!f.spawned.empty() && f.spawned[0][1] == "--port=27974");
}

TEST(starts_on_first_ask_and_renews) {
  Fake f;
  Relays r = pool(f, 2);
  Poller p = poller();
  std::string error;
  const RelayRun* run = relays_want(r, p, p.nodes[0], 1 * kS, error);
  CHECK(run != nullptr);
  CHECK(f.spawned.size() == 1);
  CHECK(f.spawned[0].front() == "/bin/tvnode");
  CHECK(f.spawned[0][1] == "--port=27970");
  CHECK(f.spawned[0][2] == "--web=27971");
  CHECK(f.spawned[0][4] == "--stream=7");
  CHECK(f.spawned[0][6] == "--game=alpha");  // the match's game, for a TV node of several
  CHECK(poller_find(p, run->node) != nullptr);
  CHECK(poller_find(p, run->node)->pinned);
  // A second ask is the same run.
  const RelayRun* again = relays_want(r, p, p.nodes[0], 5 * kS, error);
  CHECK(again == &r.runs.front());
  CHECK(f.spawned.size() == 1);
  CHECK(r.runs.front().wanted_us == 5 * kS);
}

TEST(pool_refuses_past_size_and_no_relay) {
  Fake f;
  Relays r = pool(f, 1);
  Poller p = poller();
  std::string error;
  CHECK(relays_want(r, p, p.nodes[0], kS, error) != nullptr);
  CHECK(relays_want(r, p, p.nodes[1], kS, error) == nullptr);
  CHECK(error.find("as many as it may") != std::string::npos);
  CHECK(r.stats.refused == 1);
  CHECK(relays_want(r, p, p.nodes[2], kS, error) == nullptr);
  CHECK(error.find("names no broadcast") != std::string::npos);
  CHECK(!relays_offered(r, p.nodes[2]));
  CHECK(relays_offered(r, p.nodes[0]));
}

// A server that names no broadcast is watched by the TV node itself where the game can.
TEST(a_server_with_no_relay_is_watched_itself) {
  Fake f;
  Relays r = pool(f, 1);
  r.watch = [](const Status& s) { return s.map == "dm2"; };
  r.args = [](const RelayAsk& a) {
    return std::vector<std::string>{a.direct ? "--watch=" + to_string(a.server) : "--relay"};
  };
  Poller p = poller();
  CHECK(relays_offered(r, p.nodes[2]));
  Answer a;
  const std::string at = to_string(p.nodes[2].address);
  CHECK(relay_answer(r, p, spec(), "/relay/" + at, 0, a));
  CHECK(a.code == 200 && a.body.find("Joining the server to watch") != std::string::npos);
  CHECK(f.spawned.size() == 1 && f.spawned[0].back() == "--watch=" + at);
  p.nodes[2].status.map = "other";
  CHECK(!relays_offered(r, p.nodes[2]));
}

// A hub kept to this machine keeps the TV nodes it starts here too.
TEST(a_private_hubs_nodes_listen_where_it_does) {
  Fake f;
  Relays r = pool(f, 2);
  Poller p = poller();
  std::string error;
  CHECK(relays_want(r, p, p.nodes[0], 0, error) != nullptr);
  CHECK(f.spawned.size() == 1 && f.spawned[0].back().find("--bind=") == std::string::npos);
  r.config.bind = "127.0.0.1";
  CHECK(relays_want(r, p, p.nodes[1], 0, error) != nullptr);
  CHECK(f.spawned.size() == 2 && f.spawned[1].back() == "--bind=127.0.0.1");
}

TEST(a_full_pool_gives_up_what_nobody_watches) {
  Fake f;
  Relays r = pool(f, 1);
  Poller p = poller();
  std::string error;
  CHECK(relays_want(r, p, p.nodes[0], 0, error) != nullptr);
  CHECK(relays_want(r, p, p.nodes[1], 10 * kS, error) == nullptr);  // asked for a moment ago
  answer(p, r.runs.front(), 1);
  relays_update(r, p, 30 * kS);
  CHECK(relays_want(r, p, p.nodes[1], 40 * kS, error) == nullptr);  // someone watches it
  answer(p, r.runs.front(), 0);
  const Address second = p.nodes[1].address;
  CHECK(relays_want(r, p, p.nodes[1], 60 * kS, error) != nullptr);
  CHECK(r.runs.size() == 1 && r.runs.front().server == second && f.stopped.size() == 1);
}

TEST(viewers_keep_idle_stops_ports_free) {
  Fake f;
  Relays r = pool(f, 2);
  Poller p = poller();
  std::string error;
  const RelayRun* run = relays_want(r, p, p.nodes[0], 0, error);
  const Address node = run->node;
  answer(p, *run, 2);
  relays_update(r, p, 50 * kS);
  CHECK(r.runs.size() == 1);
  CHECK(r.runs.front().answered);
  relays_update(r, p, 100 * kS);  // viewers renew it
  CHECK(r.runs.size() == 1);
  answer(p, r.runs.front(), 0);
  relays_update(r, p, 159 * kS);
  CHECK(r.runs.size() == 1);
  relays_update(r, p, 161 * kS);
  CHECK(r.runs.empty());
  CHECK(f.stopped.size() == 1);
  CHECK(poller_find(p, node) == nullptr);
  CHECK(r.stats.stopped_idle == 1);
  CHECK(r.failed.empty());  // idle is no failure
  run = relays_want(r, p, p.nodes[1], 170 * kS, error);
  CHECK(run != nullptr);
  CHECK(run->port == 27970);
}

TEST(ended_or_silent_stopped_reason_kept) {
  Fake f;
  Relays r = pool(f, 2);
  Poller p = poller();
  std::string error;
  relays_want(r, p, p.nodes[0], 0, error);
  relays_want(r, p, p.nodes[1], 0, error);
  f.dead.push_back(r.runs.front().pid);
  relays_update(r, p, kS);
  CHECK(r.runs.size() == 1);
  CHECK(r.stats.ended == 1);
  relays_update(r, p, 21 * kS);  // never answered
  CHECK(r.runs.empty());
  CHECK(r.stats.silent == 1);
  CHECK(r.failed.size() == 2);
  CHECK(r.failed[1].second.find("did not answer") != std::string::npos);
  f.refuse = true;
  CHECK(relays_want(r, p, p.nodes[0], 30 * kS, error) == nullptr);
  CHECK(error.find("no such program") != std::string::npos);
}

TEST(page_waits_says_why_and_sends_on) {
  Fake f;
  Relays r = pool(f, 1);
  Poller p = poller();
  const HubSpec s = spec();
  Answer a;
  CHECK(!relay_answer(r, p, s, "/watch/x/0", 0, a));
  CHECK(relay_answer(r, p, s, "/relay/" + to_string(p.nodes[0].address), 0, a));
  CHECK(a.code == 200);
  CHECK(a.body.find("Starting the broadcast") != std::string::npos);
  CHECK(a.body.find("Duel cup") != std::string::npos);
  CHECK(a.body.find("Duel &lt;10&gt;") != std::string::npos);
  CHECK(f.spawned.size() == 1);
  // The loading screen follows the wait by itself, and the ways into the game are there meanwhile.
  CHECK(a.body.find("id=\"loading\"") != std::string::npos);
  CHECK(a.body.find("<noscript><meta http-equiv=\"refresh\"") != std::string::npos);
  CHECK(a.body.find("test-game://join/") != std::string::npos);
  // The pool is full: the second server's page says so.
  CHECK(relay_answer(r, p, s, "/relay/" + to_string(p.nodes[1].address), 0, a));
  CHECK(a.code == 503);
  CHECK(a.body.find("as many as it may") != std::string::npos);
  // No such server.
  CHECK(relay_answer(r, p, s, "/relay/1.2.3.4:5", 0, a));
  CHECK(a.code == 404);
  // The broadcast reached the server's card: on to its Watch page.
  StatusStream st;
  st.node = r.runs.front().node;
  st.stream = 1;
  p.nodes[0].status.streams.push_back(st);
  CHECK(relay_answer(r, p, s, "/relay/" + to_string(p.nodes[0].address), kS, a));
  CHECK(a.code == 200);
  CHECK(a.body.find("url=/watch/" + to_string(st.node) + "/1") != std::string::npos);
}

TEST(failed_relay_restarts_only_when_asked) {
  Fake f;
  Relays r = pool(f, 1);
  Poller p = poller();
  const HubSpec s = spec();
  std::string error;
  relays_want(r, p, p.nodes[0], 0, error);
  f.dead.push_back(r.runs.front().pid);
  relays_update(r, p, kS);
  Answer a;
  const std::string at = to_string(p.nodes[0].address);
  CHECK(relay_answer(r, p, s, "/relay/" + at, 2 * kS, a));
  CHECK(a.code == 503);
  CHECK(a.body.find("Try again") != std::string::npos);
  CHECK(f.spawned.size() == 1);
  CHECK(relay_answer(r, p, s, "/relay/" + at + "?again=1", 3 * kS, a));
  CHECK(a.code == 200);
  CHECK(f.spawned.size() == 2);
}

TEST(servers_page_offers_relay_watch_when_on) {
  Poller p = poller();
  const HubSpec s = spec();
  const std::string off = servers_page(p, s, "", 0, nullptr, false);
  const std::string on = servers_page(p, s, "", 0, nullptr, true);
  CHECK(off.find("/relay/") == std::string::npos);
  CHECK(on.find("/relay/" + to_string(p.nodes[0].address)) != std::string::npos);
  // One that names no broadcast too: its page starts one, or says why it cannot.
  CHECK(on.find("/relay/" + to_string(p.nodes[2].address)) != std::string::npos);
}

TEST(a_hub_with_no_relays_says_why) {
  Fake f;
  Relays r = pool(f, 0);
  Poller p = poller();
  Answer a;
  CHECK(relay_answer(r, p, spec(), "/relay/" + to_string(p.nodes[0].address), 0, a));
  CHECK(a.code == 503 && f.spawned.empty());
  CHECK(a.body.find("this hub carries no matches of its own") != std::string::npos);
}

// Each start, refusal and stop leaves one line for the hub's log.
TEST(starts_and_stops_are_said_for_the_log) {
  Fake f;
  Relays r = pool(f, 2);
  Poller p = poller();
  std::string error;
  relays_want(r, p, p.nodes[0], 0, error);
  CHECK(r.said.size() == 1);
  CHECK(r.said[0].find("relay for sim:10:27500 started: TV node on port 27970 (pid 100)") == 0);
  CHECK(r.said[0].find("stream 7") != std::string::npos);
  relays_want(r, p, p.nodes[0], kS, error);  // the same run: nothing new
  CHECK(r.said.size() == 1);
  relays_update(r, p, 61 * kS);  // never answered: silent after 20 s
  CHECK(r.said.size() == 2);
  CHECK(r.said[1].find("relay for sim:10:27500 on port 27970 stopped: the broadcast did not "
                       "answer in time (the TV node's log is relay-27970.log)") == 0);
  f.refuse = true;
  relays_want(r, p, p.nodes[1], 70 * kS, error);
  CHECK(r.said.size() == 3 && r.said[2].find("did not start") != std::string::npos);
  f.refuse = false;
  relays_want(r, p, p.nodes[1], 80 * kS, error);
  relays_stop_all(r, p);
  CHECK(r.said.back().find("stopped: the hub is ending") != std::string::npos);
}

// The TV node's own log is said as it grows, each line once in a row; how it ended with it.
TEST(a_nodes_own_words_are_said_with_its_server) {
  const fs::path dir = fs::temp_directory_path() / "ge-hub-relay-log-test";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  const fs::path log = dir / "relay-27970.log";
  std::ofstream(log) << "a run before this one\n";
  Fake f;
  f.logs = dir.string();
  Relays r = pool(f, 1);
  Poller p = poller();
  std::string error;
  relays_want(r, p, p.nodes[0], 0, error);
  r.said.clear();
  const auto writes = [&](const std::string& text) { std::ofstream(log, std::ios::app) << text; };
  relays_update(r, p, kS);
  CHECK(r.said.empty());
  writes("turned away: again in 5 s\nturned away: again in 5 s\nin the ma");
  relays_update(r, p, 2 * kS);
  CHECK(r.said == std::vector<std::string>{"relay for sim:10:27500: turned away: again in 5 s"});
  writes("tch\x1b[31m\nturned away: again in 5 s\n");
  relays_update(r, p, 3 * kS);
  CHECK(r.said.size() == 3 && r.said[1] == "relay for sim:10:27500: in the match[31m");
  writes("out of memory");
  f.dead.push_back(100);
  relays_update(r, p, 3 * kS + 1);
  CHECK(r.runs.empty() && r.said.size() == 5);
  CHECK(r.said[3] == "relay for sim:10:27500: out of memory");
  CHECK_MSG(r.said[4].find("stopped: the broadcast broke off (its TV node ended with code 3, its "
                           "last words: out of memory; the TV node's log is relay-27970.log)") !=
                std::string::npos,
            r.said[4]);
  fs::remove_all(dir);
}
