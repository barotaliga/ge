// server/scale_policy.hpp: a server at the port somebody waits at, the one empty server on show, an
// empty one ended after a while and never one in use, every limit refused with its reason, and for
// a game that cannot sleep an empty server always up.
//
// ge:summary Test: when a game's servers start and end, and which empty port is on show
// ge:keywords test server scaling policy scale_plan empty-server port-range limits close-after drain
// ge:skill net testing
#include "server/scale_policy.hpp"

#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::server;

namespace {

constexpr int64_t kS = 1'000'000;
using Kind = ScaleAct::Kind;

ScaleServer up(int slot, int people, int64_t since_us = kS, int seats = 8) {
  ScaleServer s;
  s.slot = slot;
  s.ready = true;
  s.people = people;
  s.seats = seats;
  (people > 0 ? s.people_us : s.empty_us) = since_us;
  s.cpu = people > 0 ? 0.05 : 0.01;
  s.memory_mb = 40;
  return s;
}

ScaleGameState game(std::vector<ScaleServer> servers, const char* id = "qw") {
  ScaleGameState g;
  g.id = id;
  g.ports = 4;
  g.servers = std::move(servers);
  return g;
}

// The plan as words: "+qw1" a start, "-qw2" an end.
std::string plan(const std::vector<ScaleGameState>& games, int64_t at, ScaleLimits l = {},
                 bool drain = false, ScaleMemory memory = {}, ScalePlan* out = nullptr) {
  const ScalePlan p = scale_plan(games, l, memory, drain, at);
  std::string said;
  for (const ScaleAct& a : p.acts)
    said += (said.empty() ? "" : " ") + std::string(a.kind == Kind::start ? "+" : "-") +
            games[static_cast<size_t>(a.game)].id + std::to_string(a.slot);
  if (out != nullptr) *out = p;
  return said;
}

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

ScaleGameState sleeper(std::vector<ScaleServer> servers, std::vector<int> wanted,
                       const char* id = "qw") {
  ScaleGameState g = game(std::move(servers), id);
  g.sleeps = true;
  g.wanted = std::move(wanted);
  return g;
}

// A server on its way up.
ScaleServer starting(int slot) {
  ScaleServer s;
  s.slot = slot;
  return s;
}

}  // namespace

TEST(scale_one_empty_port_is_on_show_beside_those_in_use) {
  const auto empty = [](std::vector<ScaleServer> s) {
    ScalePlan p;
    plan({sleeper(std::move(s), {})}, 30 * kS, {}, false, {}, &p);
    return p.empty[0];
  };
  CHECK(empty({}) == 1);
  CHECK(empty({up(1, 2)}) == 2);
  CHECK(empty({up(1, 2), up(3, 1)}) == 2);
  CHECK(empty({up(1, 2), up(2, 0), up(3, 1)}) == 2);
  CHECK(empty({up(2, 0)}) == 2);  // one that runs is walked into sooner than one that sleeps
  CHECK(empty({up(1, 8), up(2, 8), up(3, 1), up(4, 1)}) == 0);  // no port is left
  ScaleServer is = up(1, 0);
  is.closing = true;
  CHECK(empty({is}) == 1);  // it ends and sleeps again: nothing changes on the lists
  // In use without anybody counted on it.
  for (bool ScaleServer::*how : {&ScaleServer::match, &ScaleServer::held, &ScaleServer::coming}) {
    is = up(1, 0);
    is.*how = true;
    CHECK(empty({is}) == 2);
  }
}

TEST(scale_a_game_that_sleeps_starts_where_somebody_waits_and_ends_empty) {
  const ScaleLimits l;
  CHECK(plan({sleeper({}, {})}, 99 * kS).empty());
  CHECK(plan({sleeper({}, {1})}, 99 * kS) == "+qw1");
  CHECK(plan({sleeper({up(1, 1)}, {3, 2})}, 99 * kS) == "+qw2");  // his friends' port or a new one
  CHECK(plan({sleeper({up(1, 8)}, {1})}, 99 * kS).empty());  // it is up and says itself it is full
  CHECK(plan({sleeper({starting(1)}, {1})}, 99 * kS).empty());
  // Whatever else is starting; those who wait for two a moment apart.
  CHECK(plan({sleeper({starting(1)}, {}), sleeper({}, {1}, "q2")}, 99 * kS) == "+q21");
  CHECK(plan({sleeper({}, {1}), sleeper({}, {1}, "q2")}, 99 * kS) == "+qw1");
  ScaleMemory m;
  m.last_start_us = 99 * kS;
  CHECK(plan({sleeper({}, {1})}, 99 * kS + kWakeStartUs - 1, {}, false, m).empty());
  CHECK(plan({sleeper({}, {1})}, 99 * kS + kWakeStartUs, {}, false, m) == "+qw1");
  // Every one ends, one at a time; not while somebody is on it or on his way in.
  const int64_t late = kS + l.close_after_us;
  CHECK(plan({sleeper({up(1, 0), up(2, 0)}, {})}, late - 1).empty());
  CHECK(plan({sleeper({up(1, 0), up(2, 0)}, {})}, late) == "-qw2");
  CHECK(plan({sleeper({up(1, 0)}, {1})}, late).empty());
  CHECK(plan({sleeper({up(1, 1)}, {})}, late).empty());
  ScaleServer held = up(1, 0);
  held.held = true;
  CHECK(plan({sleeper({held}, {})}, late).empty());
  ScaleServer coming = up(1, 0);  // he it was started for never came
  coming.coming = true;
  CHECK(plan({sleeper({coming}, {})}, late - 1).empty());
  CHECK(plan({sleeper({coming}, {})}, late) == "-qw1");
  ScaleServer going = up(1, 0);
  going.closing = true;
  CHECK(plan({sleeper({going}, {1})}, late).empty());  // its name and place first
}

TEST(scale_any_other_keeps_its_empty_server_up) {
  CHECK(plan({game({}), game({}, "q2")}, kS) == "+qw1");
  CHECK(plan({game({starting(1)}), game({}, "q2")}, kS).empty());
  CHECK(plan({game({up(1, 0)}), game({}, "q2")}, kS) == "+q21");
  CHECK(plan({game({up(1, 0)}), game({up(1, 0)}, "q2")}, 900 * kS).empty());
  // The next one when somebody is on it, every game's first before that, and not many at once.
  CHECK(plan({game({up(1, 1)})}, 30 * kS) == "+qw2");
  CHECK(plan({game({up(1, 1)}), game({}, "q2")}, 30 * kS) == "+q21");
  ScaleMemory m;
  m.last_start_us = 30 * kS;
  CHECK(plan({game({up(1, 1)})}, 30 * kS + kStartUs - 1, {}, false, m).empty());
  CHECK(plan({game({up(1, 1)})}, 30 * kS + kStartUs, {}, false, m) == "+qw2");
  // One empty one stays, the lowest.
  const int64_t late = kS + ScaleLimits{}.close_after_us;
  CHECK(plan({game({up(1, 0), up(2, 0)})}, late) == "-qw2");
  CHECK(plan({game({up(1, 1), up(2, 0)})}, late).empty());
  // At the end of its ports it has what it has.
  CHECK(plan({game({up(1, 1), up(2, 1), up(3, 1), up(4, 1)})}, late).empty());
}

TEST(scale_bots_hold_nothing) {
  ScaleServer s = up(1, 0);
  s.bots = 8;
  CHECK(plan({sleeper({s}, {})}, kS + ScaleLimits{}.close_after_us) == "-qw1");
}

TEST(scale_limits_refuse_with_their_reason_and_end_only_empties) {
  ScalePlan p;
  ScaleLimits l;
  const ScaleGameState two = sleeper({up(1, 2)}, {2});
  const auto why = [&](const ScaleGameState& g, const char* part) {
    CHECK(plan({g}, 99 * kS, l, false, {}, &p).empty());
    CHECK_MSG(has(p.why[0], part) && p.refused[0] == p.why[0], p.why[0]);
  };
  l.most = 1;
  why(two, "limit of 1 servers");
  l = {};
  ScaleGameState own = two;
  own.most = 1;
  why(own, "the game is at its limit of 1 server");
  l.cpu = 0.15;  // the one being played on counts for what it may come to take
  why(two, "processor limit");
  l = {};
  l.memory_mb = 120;
  why(two, "memory limit");
  // An empty one that cannot be had is no refusal of anybody, and the log says why.
  CHECK(plan({game({up(1, 2)})}, 99 * kS, l, false, {}, &p).empty());
  CHECK(has(p.why[0], "memory limit"));
  // Past a limit for a while: an empty one goes at once, one in use never.
  ScaleMemory m;
  m.over_us = kS;
  l.memory_mb = 100;
  CHECK(plan({sleeper({up(1, 0), up(2, 4), up(3, 0)}, {})}, kS + kOverUs, l, false, m) == "-qw3");
  CHECK(plan({sleeper({up(1, 1), up(2, 4), up(3, 2)}, {})}, kS + kOverUs, l, false, m).empty());
  CHECK(plan({game({up(1, 0), up(2, 4), up(3, 2)})}, kS + kOverUs, l, false, m).empty());
}

TEST(scale_a_drain_starts_nothing_and_ends_every_empty_server) {
  CHECK(plan({game({up(1, 0), up(2, 4), up(3, 0)}), game({}, "q2")}, 99 * kS, {}, true) ==
        "-qw1 -qw3");
}

TEST(scale_a_failed_start_waits) {
  for (ScaleGameState g : {game({}), sleeper({}, {1})}) {
    g.not_before_us = 50 * kS;
    CHECK(plan({g}, 49 * kS).empty());
    CHECK(plan({g}, 50 * kS) == "+qw1");
  }
}

TEST(scale_a_server_counts_with_the_places_it_offers) {
  ScaleLimits l;
  l.most_players = 12;
  ScalePlan p;
  bool never = false;
  const ScaleGameState team = sleeper({up(1, 1)}, {}, "q2");  // 8 places, one taken
  ScaleGameState duel = sleeper({up(1, 2, kS, 2)}, {2});
  duel.cost.seats = 2;
  CHECK(plan({duel, team}, 30 * kS, l, false, {}, &p) == "+qw2");  // 2 + 8 + 2
  duel.servers.push_back(up(2, 2, kS, 2));
  duel.wanted = {3};
  CHECK(plan({duel, team}, 30 * kS, l, false, {}, &p).empty());
  CHECK_MSG(has(p.refused[0], "12 of 12 in all are offered"), p.refused[0]);
  CHECK(scale_no_places(p.refused[0], never) && !never);
  // An empty server's places are given up for somebody who waits.
  CHECK(plan({duel, sleeper({up(1, 0)}, {}, "q2")}, 30 * kS, l, false, {}, &p) == "-q21");
  CHECK(p.refused[0].empty());
  // One that is over the limit alone never starts, and nothing makes room for it.
  ScaleGameState big = sleeper({}, {1});
  big.cost.seats = 16;
  CHECK(plan({big, sleeper({up(1, 0)}, {}, "q2")}, 30 * kS, l, false, {}, &p).empty());
  CHECK(scale_no_places(p.refused[0], never) && never);
  // A game's own limit, whatever the host has left.
  duel.most_players = 4;
  CHECK(plan({duel}, 30 * kS, {}, false, {}, &p).empty());
  CHECK_MSG(has(p.refused[0], "4 of 4 for the game"), p.refused[0]);
  // A size not known yet counts as one place: the first server starts and says it.
  l.most_players = 9;
  CHECK(plan({sleeper({}, {1}), team}, 30 * kS, l) == "+qw1");
  l.most_players = 8;
  CHECK(plan({sleeper({}, {1}), team}, 30 * kS, l).empty());
}

TEST(scale_what_a_port_answers_is_learned_one_at_a_time) {
  ScaleGameState a = sleeper({}, {}), b = sleeper({}, {}, "q2");
  a.learn = b.learn = 1;
  CHECK(plan({a, b}, kS) == "+qw1");
  b.wanted = {2};
  CHECK(plan({a, b}, kS) == "+q22");
  a.servers = {up(1, 1)};
  a.learn = 3;  // one with a file of its own, beside a game being played
  CHECK(plan({a}, 30 * kS) == "+qw3");
  ScaleServer asked = up(1, 0, kS);
  asked.brief = true;
  CHECK(plan({sleeper({asked}, {})}, kS) == "-qw1");
}

TEST(scale_somebody_who_waits_takes_an_empty_servers_place) {
  ScaleLimits l;
  l.most = 1;
  ScalePlan p;
  const ScaleGameState waits = sleeper({}, {1});
  CHECK(plan({waits, sleeper({up(1, 0)}, {}, "q2")}, 30 * kS, l, false, {}, &p) == "-q21");
  CHECK(p.refused[0].empty());
  ScaleServer going = up(1, 0);
  going.closing = true;
  CHECK(plan({waits, sleeper({going}, {}, "q2")}, 30 * kS, l, false, {}, &p).empty());
  CHECK(p.refused[0].empty());
  // One that is played on keeps it, and the one who waits is told.
  CHECK(plan({waits, sleeper({up(1, 1)}, {}, "q2")}, 30 * kS, l, false, {}, &p).empty());
  CHECK_MSG(has(p.refused[0], "limit of 1 servers"), p.refused[0]);
}
