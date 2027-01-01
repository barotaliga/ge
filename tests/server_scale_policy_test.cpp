// server/scale_policy.hpp: a home a game, a spare once people are on, one start at a time, the
// fullest open server filled first, extras ended after a while and never one with somebody on it,
// every limit refused with its reason.
//
// ge:summary Test: when a game's servers start, which is open and when one ends
// ge:keywords test server scaling policy scale_plan spare home limits close-after drain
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
  if (people >= seats) s.full_us = since_us;
  s.cpu = people > 0 ? 0.05 : 0.01;
  s.memory_mb = 40;
  return s;
}

ScaleGameState game(std::vector<ScaleServer> servers, const char* id = "qw") {
  ScaleGameState g;
  g.id = id;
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

}  // namespace

TEST(scale_each_game_gets_its_home_one_after_the_other) {
  CHECK(plan({game({}), game({}, "q2")}, kS) == "+qw1");
  ScaleServer starting;
  starting.slot = 1;
  CHECK(plan({game({starting}), game({}, "q2")}, kS).empty());
  CHECK(plan({game({up(1, 0)}), game({}, "q2")}, kS) == "+q21");
  CHECK(plan({game({up(1, 0)}), game({up(1, 0)}, "q2")}, 900 * kS).empty());
}

TEST(scale_people_bring_a_spare_and_only_one) {
  CHECK(plan({game({up(1, 1, 5 * kS)})}, 5 * kS + kPeopleUs - 1).empty());
  CHECK(plan({game({up(1, 1, 5 * kS)})}, 5 * kS + kPeopleUs) == "+qw2");
  CHECK(plan({game({up(1, 8, 5 * kS)})}, 5 * kS + kFullUs) == "+qw2");
  ScaleServer starting;
  starting.slot = 2;
  CHECK(plan({game({up(1, 8), starting})}, 99 * kS).empty());
  CHECK(plan({game({up(1, 8), up(2, 0)})}, 99 * kS).empty());
  CHECK(plan({game({up(1, 8), up(2, 3), up(4, 1)})}, 99 * kS) == "+qw3");
  // Two games want one at once: one now, the other after a while.
  const std::vector<ScaleGameState> two{game({up(1, 2)}), game({up(1, 2)}, "q2")};
  CHECK(plan(two, 99 * kS) == "+qw2");
  ScaleMemory m;
  m.last_start_us = 99 * kS;
  CHECK(plan(two, 99 * kS + kStartUs - 1, {}, false, m).empty());
  CHECK(!plan(two, 99 * kS + kStartUs, {}, false, m).empty());
  // The one with no room left goes first, and sooner.
  m.last_start_us = 99 * kS;
  CHECK(plan({game({up(1, 2)}), game({up(1, 8)}, "q2")}, 99 * kS + kFullStartUs, {}, false, m) ==
        "+q22");
}

TEST(scale_the_fullest_server_with_room_is_open) {
  const auto open = [](std::vector<ScaleServer> s) {
    ScalePlan p;
    plan({game(std::move(s))}, 99 * kS, {}, false, {}, &p);
    return p.open[0];
  };
  CHECK(open({up(1, 2), up(2, 5), up(3, 0)}) == 2);
  CHECK(open({up(1, 2), up(2, 8), up(3, 0)}) == 1);
  CHECK(open({up(1, 8), up(2, 8), up(3, 0)}) == 3);
  CHECK(open({up(2, 0), up(1, 0)}) == 1);
  CHECK(open({up(2, 8), up(1, 8)}) == 1);  // all full: the home says so
  ScaleServer match = up(1, 4);
  match.match = true;
  CHECK(open({match, up(2, 0)}) == 2);
  CHECK(open({match, up(2, 8)}) == 1);  // room to watch is better than none
  ScaleServer going = up(1, 3);
  going.closing = true;
  CHECK(open({going, up(2, 0)}) == 2);
}

TEST(scale_an_extra_ends_after_a_while_with_nobody_on_it) {
  const ScaleLimits l;
  const int64_t late = kS + l.close_after_us;
  CHECK(plan({game({up(1, 0), up(2, 0), up(3, 0)})}, late - 1).empty());
  CHECK(plan({game({up(1, 0), up(2, 0), up(3, 0)})}, late) == "-qw3");
  CHECK(plan({game({up(1, 0), up(2, 1)})}, late).empty());  // somebody is on it
  CHECK(plan({game({up(1, 3), up(2, 0)})}, late).empty());  // it is the spare
  CHECK(plan({game({up(1, 3), up(2, 0), up(3, 0)})}, late) == "-qw3");
  ScaleServer held = up(2, 0);
  held.held = true;
  CHECK(plan({game({up(1, 0), held})}, late).empty());
  CHECK(plan({game({up(1, 0)})}, 10 * late).empty());  // the home stays
}

TEST(scale_bots_fill_seats_and_hold_nothing) {
  const ScaleLimits l;
  ScaleServer home = up(1, 0), extra = up(2, 0);
  home.bots = 8;
  home.full_us = kS;
  CHECK(plan({game({home})}, 99 * kS) == "+qw2");  // a person would find it full
  const int64_t late = kS + l.close_after_us;
  CHECK(plan({game({home, extra})}, late).empty());  // the only one with room stays
  extra.bots = 3;
  CHECK(plan({game({up(1, 0), extra})}, late) == "-qw2");
  ScaleServer some = up(1, 0);
  some.bots = 3;
  CHECK(plan({game({some})}, 99 * kS).empty());
}

TEST(scale_limits_refuse_with_their_reason_and_end_only_empties) {
  ScalePlan p;
  ScaleLimits l;
  l.most = 1;
  CHECK(plan({game({up(1, 2)})}, 99 * kS, l, false, {}, &p).empty());
  CHECK_MSG(has(p.why[0], "limit of 1 servers"), p.why[0]);
  l = {};
  ScaleGameState own = game({up(1, 2)});
  own.most = 1;
  CHECK(plan({own}, 99 * kS, l, false, {}, &p).empty());
  CHECK_MSG(has(p.why[0], "the game is at its limit of 1 server"), p.why[0]);
  l.cpu = 0.15;  // the one being played on counts for what it may come to take
  CHECK(plan({game({up(1, 2)})}, 99 * kS, l, false, {}, &p).empty());
  CHECK_MSG(has(p.why[0], "processor limit"), p.why[0]);
  l = {};
  l.memory_mb = 120;
  CHECK(plan({game({up(1, 2)})}, 99 * kS, l, false, {}, &p).empty());
  CHECK_MSG(has(p.why[0], "memory limit"), p.why[0]);
  // Past a limit for a while: the empty extra goes at once, the played one and the home never.
  ScaleMemory m;
  m.over_us = kS;
  l.memory_mb = 100;
  CHECK(plan({game({up(1, 0), up(2, 4), up(3, 0)})}, kS + kOverUs, l, false, m) == "-qw3");
  CHECK(plan({game({up(1, 0), up(2, 4), up(3, 2)})}, kS + kOverUs, l, false, m).empty());
}

TEST(scale_a_drain_starts_nothing_and_ends_every_empty_server) {
  CHECK(plan({game({up(1, 0), up(2, 4), up(3, 0)}), game({}, "q2")}, 99 * kS, {}, true) ==
        "-qw1 -qw3");
}

TEST(scale_a_failed_start_waits) {
  ScaleGameState g = game({});
  g.not_before_us = 50 * kS;
  CHECK(plan({g}, 49 * kS).empty());
  CHECK(plan({g}, 50 * kS) == "+qw1");
}

namespace {
ScaleGameState sleeper(std::vector<ScaleServer> servers, bool wanted, const char* id = "qw") {
  ScaleGameState g = game(std::move(servers), id);
  g.sleeps = true;
  g.wanted = wanted;
  return g;
}
}  // namespace

TEST(scale_a_game_that_sleeps_starts_for_somebody_and_ends_empty) {
  const ScaleLimits l;
  CHECK(plan({sleeper({}, false)}, 99 * kS).empty());
  CHECK(plan({sleeper({}, true)}, 99 * kS) == "+qw1");
  ScaleServer starting;
  starting.slot = 1;
  CHECK(plan({sleeper({starting}, true)}, 99 * kS).empty());
  // Whatever else is starting; those who wait for two games a moment apart.
  CHECK(plan({sleeper({starting}, false), sleeper({}, true, "q2")}, 99 * kS) == "+q21");
  CHECK(plan({sleeper({}, true), sleeper({}, true, "q2")}, 99 * kS) == "+qw1");
  // No spare: a full one gets company when somebody comes.
  CHECK(plan({sleeper({up(1, 8)}, false)}, 99 * kS).empty());
  CHECK(plan({sleeper({up(1, 8)}, true)}, 99 * kS) == "+qw2");
  CHECK(plan({sleeper({up(1, 7)}, true)}, 99 * kS).empty());
  // The last one ends too, and takes nobody more; not while somebody is on his way in.
  const int64_t late = kS + l.close_after_us;
  ScalePlan p;
  CHECK(plan({sleeper({up(1, 0)}, false)}, late - 1).empty());
  CHECK(plan({sleeper({up(1, 0)}, false)}, late, {}, false, {}, &p) == "-qw1");
  CHECK(p.open[0] == 0);
  CHECK(plan({sleeper({up(1, 0)}, true)}, late).empty());
  CHECK(plan({sleeper({up(1, 1)}, false)}, late).empty());
  ScaleServer going = up(1, 0);
  going.closing = true;
  CHECK(plan({sleeper({going}, true)}, late).empty());  // its name and place first
}

TEST(scale_a_server_counts_with_the_places_it_offers) {
  ScaleLimits l;
  l.most_players = 12;
  ScalePlan p;
  bool never = false;
  const ScaleGameState team = sleeper({up(1, 1)}, false, "q2");  // 8 places, one taken
  ScaleGameState duel = sleeper({up(1, 2, kS, 2)}, true);
  duel.cost.seats = 2;
  CHECK(plan({duel, team}, 30 * kS, l, false, {}, &p) == "+qw2");  // 2 + 8 + 2
  duel.servers.push_back(up(2, 2, kS, 2));
  CHECK(plan({duel, team}, 30 * kS, l, false, {}, &p).empty());
  CHECK_MSG(has(p.refused[0], "12 of 12 in all are offered"), p.refused[0]);
  CHECK(scale_no_places(p.refused[0], never) && !never);
  // An empty server's places are given up for somebody who waits.
  CHECK(plan({duel, sleeper({up(1, 0)}, false, "q2")}, 30 * kS, l, false, {}, &p) == "-q21");
  CHECK(p.refused[0].empty());
  // One that is over the limit alone never starts, and nothing makes room for it.
  ScaleGameState big = sleeper({}, true);
  big.cost.seats = 16;
  CHECK(plan({big, sleeper({up(1, 0)}, false, "q2")}, 30 * kS, l, false, {}, &p).empty());
  CHECK(scale_no_places(p.refused[0], never) && never);
  // A game's own limit, whatever the host has left.
  duel.most_players = 4;
  CHECK(plan({duel}, 30 * kS, {}, false, {}, &p).empty());
  CHECK_MSG(has(p.refused[0], "4 of 4 for the game"), p.refused[0]);
  // A size not known yet counts as one place: the first server starts and says it.
  l.most_players = 9;
  CHECK(plan({sleeper({}, true), team}, 30 * kS, l) == "+qw1");
  l.most_players = 8;
  CHECK(plan({sleeper({}, true), team}, 30 * kS, l).empty());
}

TEST(scale_what_a_port_answers_is_learned_one_game_at_a_time) {
  ScaleGameState a = sleeper({}, false), b = sleeper({}, false, "q2");
  a.learn = b.learn = true;
  CHECK(plan({a, b}, kS) == "+qw1");
  b.wanted = true;
  CHECK(plan({a, b}, kS) == "+q21");
  ScaleServer asked = up(1, 0, kS);
  asked.brief = true;
  CHECK(plan({sleeper({asked}, false)}, kS) == "-qw1");
}

TEST(scale_somebody_who_waits_takes_an_empty_servers_place) {
  ScaleLimits l;
  l.most = 1;
  ScalePlan p;
  const ScaleGameState waits = sleeper({}, true);
  CHECK(plan({waits, sleeper({up(1, 0)}, false, "q2")}, 30 * kS, l, false, {}, &p) == "-q21");
  CHECK(p.refused[0].empty());
  ScaleServer going = up(1, 0);
  going.closing = true;
  CHECK(plan({waits, sleeper({going}, false, "q2")}, 30 * kS, l, false, {}, &p).empty());
  CHECK(p.refused[0].empty());
  // One that is played on keeps it, and the one who waits is told.
  CHECK(plan({waits, sleeper({up(1, 1)}, false, "q2")}, 30 * kS, l, false, {}, &p).empty());
  CHECK_MSG(has(p.refused[0], "limit of 1 servers"), p.refused[0]);
}
