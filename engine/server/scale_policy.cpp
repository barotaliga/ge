// The rules that start and end a game's servers, defined.
//
// ge:summary scale_plan defined: the empty server on show, the limits, the starts, the ends
// ge:keywords server scaling policy scale_plan
// ge:skill net
// ge:test tests/server_scale_policy_test.cpp
#include "server/scale_policy.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace ge::server {

namespace {

const ScaleServer* server_on(const ScaleGameState& g, int slot) {
  for (const ScaleServer& s : g.servers)
    if (s.slot == slot) return &s;
  return nullptr;
}

// The empty one on show: the lowest that runs (or is on its way up) with nobody on it, else the
// lowest port with no server to stay. One that ends keeps its port's place.
int empty_of(const ScaleGameState& g) {
  int free = 0;
  for (int slot = 1; slot <= g.ports; slot++) {
    const ScaleServer* s = server_on(g, slot);
    if (s != nullptr && !s->closing && !scale_in_use(*s)) return slot;
    if (free == 0 && (s == nullptr || s->closing)) free = slot;
  }
  return free;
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

// Why one more server of `g` may not start; "" when it may. `idle`: one nobody waits
// for, which only has to fit as it stands empty.
std::string refused(const std::vector<ScaleGameState>& games, const ScaleGameState& g,
                    const ScaleLimits& limits, bool idle) {
  size_t all = 0;
  double cpu = idle ? g.cost.idle_cpu : g.cost.busy_cpu, memory = g.cost.memory_mb;
  int places = 0;
  for (const ScaleGameState& o : games) {
    all += o.servers.size();
    places += scale_places(o);
    for (const ScaleServer& s : o.servers) {
      // A server being played on may fill up; an empty one counts as it is, or those
      // alone would take a small machine's whole limit.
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
      if (!games[i].sleeps || !s.ready || s.closing || scale_in_use(s) || s.empty_us > since)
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

bool scale_in_use(const ScaleServer& s) { return s.people > 0 || s.match || s.held || s.coming; }

ScalePlan scale_plan(const std::vector<ScaleGameState>& games, const ScaleLimits& limits,
                     ScaleMemory& memory, bool drain, int64_t now_us) {
  ScalePlan plan;
  plan.why.resize(games.size());
  plan.refused.resize(games.size());
  double cpu = 0, mb = 0;
  int places = 0;
  bool starting = false, ending = false;
  for (const ScaleGameState& g : games) {
    plan.empty.push_back(empty_of(g));
    places += scale_places(g);
    for (const ScaleServer& s : g.servers) {
      cpu += s.cpu;
      mb += s.memory_mb;
      starting = starting || (!s.ready && !s.closing);
      ending = ending || s.closing;
    }
  }
  const bool over = cpu > limits.cpu || mb > limits.memory_mb ||
                    (limits.most_players > 0 && places > limits.most_players);
  if (!over) memory.over_us = 0;
  if (over && memory.over_us == 0) memory.over_us = now_us;
  const bool shed = over && now_us - memory.over_us >= kOverUs;
  const auto close = [&](size_t i, int slot) {
    plan.acts.push_back({ScaleAct::Kind::close, static_cast<int>(i), slot});
  };
  const auto wanted = [](const ScaleGameState& g, int slot) {
    return std::find(g.wanted.begin(), g.wanted.end(), slot) != g.wanted.end();
  };

  // The ends. One a game a step, the highest slot first, so the low ones stay.
  for (size_t i = 0; i < games.size(); i++) {
    const ScaleGameState& g = games[i];
    const ScaleServer* last = nullptr;
    for (const ScaleServer& s : g.servers) {
      if (!s.ready || s.closing) continue;
      if (drain && !scale_in_use(s)) close(i, s.slot);
      if (drain || wanted(g, s.slot)) continue;  // somebody is on his way in
      // Who it was started for may never come: `coming` holds it no longer than an empty one is.
      const bool nobody = s.people == 0 && !s.match && !s.held && s.empty_us != 0;
      const bool due = nobody && (s.brief || now_us - s.empty_us >= limits.close_after_us);
      if (!g.sleeps && s.slot == plan.empty[i]) continue;
      if ((due || (shed && !scale_in_use(s))) && (last == nullptr || s.slot > last->slot))
        last = &s;
    }
    if (last != nullptr) close(i, last->slot);
  }
  if (drain) return plan;

  const auto begin = [&](size_t i, int slot) {
    plan.acts.push_back({ScaleAct::Kind::start, static_cast<int>(i), slot});
    starting = true;
  };
  // Those who wait to join come before everything, whatever else is starting.
  bool woke = false;
  for (const bool waits : {true, false}) {
    for (size_t i = 0; i < games.size(); i++) {
      const ScaleGameState& g = games[i];
      int slot = 0;  // the lowest somebody waits at with no server on it, not even one that ends
      for (const int at : g.wanted)
        if (server_on(g, at) == nullptr && (slot == 0 || at < slot)) slot = at;
      if ((slot != 0) != waits) continue;
      plan.refused[i] = refused(games, g, limits, false);
      if (!plan.refused[i].empty() && ending && !full_game(g, limits)) {  // room comes in a moment
        plan.refused[i].clear();
        continue;
      }
      if (!waits) continue;
      if (!plan.refused[i].empty() && !full_game(g, limits)) {
        if (const auto [o, idle] = idle_one(games, now_us); idle != 0) {
          close(static_cast<size_t>(o), idle);
          plan.refused[i].clear();
          ending = true;
          continue;
        }
      }
      plan.why[i] = plan.refused[i];
      if (now_us < g.not_before_us || !plan.why[i].empty() || woke ||
          (memory.last_start_us >= 0 && now_us - memory.last_start_us < kWakeStartUs))
        continue;
      begin(i, slot);
      memory.last_start_us = now_us;
      woke = true;
    }
  }

  // What nobody waits for, one at a time: a port whose answers have to be learned, and the empty
  // server of a game that does not sleep, every game's first before anybody's second.
  for (const bool first : {true, false}) {
    for (size_t i = 0; i < games.size(); i++) {
      const ScaleGameState& g = games[i];
      if (starting || now_us < g.not_before_us || first != g.servers.empty()) continue;
      const int slot = g.sleeps ? g.learn : plan.empty[i];
      if (slot == 0 || server_on(g, slot) != nullptr) continue;
      if (!first && memory.last_start_us >= 0 && now_us - memory.last_start_us < kStartUs) continue;
      const std::string why = refused(games, g, limits, true);
      if (why.empty())
        begin(i, slot);
      else
        plan.why[i] = why;
      if (!first && why.empty()) memory.last_start_us = now_us;
    }
  }
  return plan;
}

}  // namespace ge::server
