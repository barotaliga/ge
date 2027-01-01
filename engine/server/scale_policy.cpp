// The rules that start and end a game's servers, defined.
//
// ge:summary scale_plan defined: the open server, the spare, the limits, the ends
// ge:keywords server scaling policy scale_plan
// ge:skill net
// ge:test tests/server_scale_policy_test.cpp
#include "server/scale_policy.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace ge::server {

namespace {

bool empty_now(const ScaleServer& s) { return s.people == 0 && !s.match && !s.held; }

int open_of(const ScaleGameState& g) {
  const ScaleServer* best = nullptr;
  // Joinable first, then one with room (its match takes watchers), then the home, whose own words
  // turn a player away.
  const auto rank = [](const ScaleServer& s) {
    if (scale_joinable(s)) return 2;
    return s.people + s.bots < s.seats ? 1 : 0;
  };
  for (const ScaleServer& s : g.servers) {
    if (!s.ready || s.closing) continue;
    if (best == nullptr) {
      best = &s;
      continue;
    }
    const int a = rank(s), b = rank(*best);
    if (a != b                                ? a > b
        : (a > 0 && s.people != best->people) ? s.people > best->people
                                              : s.slot < best->slot)
      best = &s;
  }
  return best == nullptr ? 0 : best->slot;
}

std::string number(const char* format, double v) {
  char b[48];
  std::snprintf(b, sizeof b, format, v);
  return b;
}

constexpr const char* kPlaces = "the limit of player places: ";
constexpr const char* kTooBig = "one server is over the limit of player places: ";

// What a game's next server adds: one place while its size is unknown.
int next_places(const ScaleGameState& g) { return std::max(1, g.cost.seats); }

// One server of it is over a limit of places with no other running.
bool too_big(const ScaleGameState& g, const ScaleLimits& limits) {
  return (limits.most_players > 0 && next_places(g) > limits.most_players) ||
         (g.most_players > 0 && next_places(g) > g.most_players);
}

// Why `next` more places may not be offered beside `now`; "" when they may.
std::string no_places(const char* whose, int now, int next, int most) {
  if (most == 0 || now + next <= most) return "";
  const std::string of = std::to_string(most) + " " + whose;
  if (next > most) return kTooBig + std::to_string(next) + " of " + of;
  return kPlaces + std::to_string(now) + " of " + of + " are offered, and one more server has " +
         std::to_string(next);
}

// Why one more server of `g` may not start; "" when it may. `home`: its first, which only has to
// fit as it stands idle.
std::string refused(const std::vector<ScaleGameState>& games, const ScaleGameState& g,
                    const ScaleLimits& limits, bool home) {
  size_t all = 0;
  double cpu = home ? g.cost.idle_cpu : g.cost.busy_cpu, memory = g.cost.memory_mb;
  int places = 0;
  for (const ScaleGameState& o : games) {
    all += o.servers.size();
    places += scale_places(o);
    for (const ScaleServer& s : o.servers) {
      // A server being played on may fill up; an idle home counts as it is, or the homes alone
      // would take a small machine's whole limit.
      cpu += s.people > 0 ? std::max(s.cpu, o.cost.busy_cpu) : std::max(s.cpu, o.cost.idle_cpu);
      memory += std::max(s.memory_mb, s.ready ? 0.0 : o.cost.memory_mb);
    }
  }
  if (static_cast<int>(all) >= limits.most)
    return "the host is at its limit of " + std::to_string(limits.most) + " servers";
  if (g.most > 0 && static_cast<int>(g.servers.size()) >= g.most)
    return "the game is at its limit of " + std::to_string(g.most) +
           (g.most == 1 ? " server" : " servers");
  for (const std::string& why :
       {no_places("in all", places, next_places(g), limits.most_players),
        no_places("for the game", scale_places(g), next_places(g), g.most_players)})
    if (!why.empty()) return why;
  if (cpu > limits.cpu)
    return "one more server could pass the processor limit (" + number("%.2f", cpu) + " of " +
           number("%.2f", limits.cpu) + " cores)";
  if (memory > limits.memory_mb)
    return "one more server could pass the memory limit (" + number("%.0f", memory) + " of " +
           number("%.0f", limits.memory_mb) + " MB)";
  return "";
}

// The game has as many as it may have itself, whatever the others do.
bool full_game(const ScaleGameState& g, const ScaleLimits& limits) {
  if (too_big(g, limits)) return true;
  if (g.most_players > 0 && scale_places(g) + next_places(g) > g.most_players) return true;
  return g.most > 0 && static_cast<int>(g.servers.size()) >= g.most;
}

// A server nobody is on, of a game that sleeps as well without it: the one empty the longest.
std::pair<int, int> idle_one(const std::vector<ScaleGameState>& games, int64_t now_us) {
  std::pair<int, int> best{0, 0};
  int64_t since = now_us - kIdleUs;
  for (size_t i = 0; i < games.size(); i++)
    for (const ScaleServer& s : games[i].servers) {
      if (!games[i].sleeps || !s.ready || s.closing || !empty_now(s) || s.empty_us > since)
        continue;
      since = s.empty_us;
      best = {static_cast<int>(i), s.slot};
    }
  return best;
}

}  // namespace

int scale_places(const ScaleGameState& g) {
  int places = 0;
  for (const ScaleServer& s : g.servers) places += s.ready ? s.seats : next_places(g);
  return places;
}

bool scale_no_places(const std::string& why, bool& never) {
  never = why.starts_with(kTooBig);
  return never || why.starts_with(kPlaces);
}

bool scale_joinable(const ScaleServer& s) {
  return s.ready && !s.closing && !s.match && s.people + s.bots < s.seats;
}

ScalePlan scale_plan(const std::vector<ScaleGameState>& games, const ScaleLimits& limits,
                     ScaleMemory& memory, bool drain, int64_t now_us) {
  ScalePlan plan;
  plan.why.resize(games.size());
  plan.refused.resize(games.size());
  double cpu = 0, mb = 0;
  int places = 0;
  bool starting = false;
  for (const ScaleGameState& g : games) {
    plan.open.push_back(open_of(g));
    places += scale_places(g);
    for (const ScaleServer& s : g.servers) {
      cpu += s.cpu;
      mb += s.memory_mb;
      starting = starting || (!s.ready && !s.closing);
    }
  }
  const bool over = cpu > limits.cpu || mb > limits.memory_mb ||
                    (limits.most_players > 0 && places > limits.most_players);
  if (!over) memory.over_us = 0;
  if (over && memory.over_us == 0) memory.over_us = now_us;
  const bool shed = over && now_us - memory.over_us >= kOverUs;

  // The ends. One a game a step, the highest slot first, so the low ones stay.
  for (size_t i = 0; i < games.size(); i++) {
    const ScaleGameState& g = games[i];
    const ScaleServer* last = nullptr;
    // The empty ones a newcomer can play on: an extra ends only while another of them is there.
    const auto ready_for_one = [](const ScaleServer& s) {
      return scale_joinable(s) && empty_now(s);
    };
    const auto free = std::count_if(g.servers.begin(), g.servers.end(), ready_for_one);
    for (const ScaleServer& s : g.servers) {
      if (!s.ready || s.closing || !empty_now(s)) continue;
      if (drain) {
        plan.acts.push_back({ScaleAct::Kind::close, static_cast<int>(i), s.slot});
        continue;
      }
      const bool due = (g.sleeps || free > (ready_for_one(s) ? 1 : 0)) &&
                       (s.brief || now_us - s.empty_us >= limits.close_after_us);
      if (g.sleeps && g.wanted && scale_joinable(s)) continue;  // somebody is on his way in
      if ((g.sleeps || s.slot > 1) && (shed || due) && (last == nullptr || s.slot > last->slot))
        last = &s;
    }
    if (last == nullptr) continue;
    plan.acts.push_back({ScaleAct::Kind::close, static_cast<int>(i), last->slot});
    if (g.sleeps && plan.open[i] == last->slot) plan.open[i] = 0;  // whoever comes now waits
  }
  if (drain) return plan;

  const auto begin = [&](size_t i) {
    int slot = 1;  // the lowest free one
    while (std::any_of(games[i].servers.begin(), games[i].servers.end(),
                       [slot](const ScaleServer& s) { return s.slot == slot; }))
      slot++;
    plan.acts.push_back({ScaleAct::Kind::start, static_cast<int>(i), slot});
    starting = true;
  };
  // Those who wait to join come before everything, whatever else is starting.
  bool woke = false;
  bool ending = false;
  for (const ScaleGameState& g : games)
    for (const ScaleServer& s : g.servers) ending = ending || s.closing;
  for (const bool waits : {true, false}) {
    for (size_t i = 0; i < games.size(); i++) {
      const ScaleGameState& g = games[i];
      if (!g.sleeps || g.wanted != waits) continue;
      const bool room = std::any_of(g.servers.begin(), g.servers.end(), scale_joinable);
      const bool coming = std::any_of(g.servers.begin(), g.servers.end(),
                                      [](const ScaleServer& s) { return !s.ready && !s.closing; });
      if (room || coming) continue;
      // One of its own that is ending gives its name and place back first.
      if (std::any_of(g.servers.begin(), g.servers.end(),
                      [](const ScaleServer& s) { return s.closing; }))
        continue;
      plan.refused[i] = refused(games, g, limits, false);
      if (!plan.refused[i].empty() && ending && !full_game(g, limits)) {  // room comes in a moment
        plan.refused[i].clear();
        continue;
      }
      if (!plan.refused[i].empty() && waits && !full_game(g, limits)) {
        if (const auto [o, slot] = idle_one(games, now_us); slot != 0) {
          plan.acts.push_back({ScaleAct::Kind::close, o, slot});
          if (plan.open[static_cast<size_t>(o)] == slot) plan.open[static_cast<size_t>(o)] = 0;
          plan.refused[i].clear();
          ending = true;
          continue;
        }
      }
      if (waits) plan.why[i] = plan.refused[i];
      if (now_us < g.not_before_us) continue;
      if (waits) {
        if (!plan.why[i].empty() || woke ||
            (memory.last_start_us >= 0 && now_us - memory.last_start_us < kWakeStartUs))
          continue;
        begin(i);
        memory.last_start_us = now_us;
        woke = true;
      } else if (g.learn && g.servers.empty() && !starting) {
        plan.why[i] = refused(games, g, limits, true);
        if (plan.why[i].empty()) begin(i);
      }
    }
  }

  // The starts of the rest: every home first, then one spare at a time.
  for (size_t i = 0; i < games.size() && !starting; i++) {
    const ScaleGameState& g = games[i];
    if (g.sleeps ||
        std::any_of(g.servers.begin(), g.servers.end(),
                    [](const ScaleServer& s) { return s.slot == 1; }) ||
        now_us < g.not_before_us)
      continue;
    plan.why[i] = refused(games, g, limits, true);
    if (!plan.why[i].empty()) continue;
    plan.acts.push_back({ScaleAct::Kind::start, static_cast<int>(i), 1});
    starting = true;
  }
  // A game with no room anywhere goes before one that only wants its spare, and waits less.
  for (const bool urgent : {true, false}) {
    for (size_t i = 0; i < games.size(); i++) {
      const ScaleGameState& g = games[i];
      bool spare = false, wanted = false, room = false;
      for (const ScaleServer& s : g.servers) {
        spare = spare || (!s.closing && (!s.ready || (scale_joinable(s) && s.people == 0)));
        room = room || scale_joinable(s);
        wanted = wanted || (s.people_us != 0 && now_us - s.people_us >= kPeopleUs) ||
                 (s.full_us != 0 && now_us - s.full_us >= kFullUs);
      }
      if (g.sleeps || spare || !wanted || urgent == room) continue;
      plan.why[i] = refused(games, g, limits, false);
      if (!plan.why[i].empty() || starting || now_us < g.not_before_us ||
          (memory.last_start_us >= 0 &&
           now_us - memory.last_start_us < (urgent ? kFullStartUs : kStartUs)))
        continue;
      begin(i);
      memory.last_start_us = now_us;
    }
  }
  return plan;
}

}  // namespace ge::server
