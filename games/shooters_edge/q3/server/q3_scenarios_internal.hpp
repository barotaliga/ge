// The recorded matches of Quake III Arena's rules, the parts their files share: the host's
// actions, a scenario's timed lines and its plans. Not part of the public API (q3_scenarios.hpp).
//
// ge:summary Quake III Arena's recorded matches: the actions, rows and plans q3_scenarios*.cpp
// ge:summary share
// ge:keywords q3 scenarios scenario-helpers
// ge:skill shooter classic testing
// ge:test tests/shooters_edge_q3_scenarios_test.cpp
#pragma once

#include "shooters_edge/q3/server/q3_scenarios.hpp"

#include <algorithm>
#include <cstdio>
#include <span>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/q3/server/q3_brush_collide.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::server {
namespace detail::q3_scenarios {
namespace br = ge::brush;

inline Q3HostAction act(Q3HostAction::Kind kind, int32_t client = 0, std::string text = {}) {
  Q3HostAction a;
  a.kind = kind;
  a.client = client;
  a.text = std::move(text);
  return a;
}
inline Q3HostAction frame_at(int32_t time) {
  Q3HostAction a;
  a.time = time;
  return a;
}
inline Q3HostAction start_at(int32_t time, uint32_t seed, bool restart) {
  Q3HostAction a = act(Q3HostAction::start);
  a.time = time;
  a.seed = seed;
  a.flag = restart;
  return a;
}

// A scenario's timed lines. `client` -1: the server's console. A line starting with "+" is the
// stage's own: "+join Name\more\info" ("+local": from the server's own machine), "+info
// \whole\info", "+leave", "+walk x y z frames", "+hold weapon buttons frames" (0 and -1: as
// his plan has them), "+peace frames" (nobody fires unless a hold has him).
struct Row {
  int frame;
  int client;
  const char* line;
};

void run_rows(Q3Stage& s, std::span<const Row> rows);
void hold(Q3Stage& s);
void play(Q3Stage& s, std::span<const Row> rows);
void plan_free_for_all(Q3Stage& s);
void plan_limit(Q3Stage& s);
void plan_duel(Q3Stage& s);
void plan_teams(Q3Stage& s);
void plan_flags(Q3Stage& s);
void plan_words(Q3Stage& s);
void plan_tricks(Q3Stage& s);
Q3Settings with(void (*change)(Q3Settings&));
void rest(gc::Q3Command& cmd);

}  // namespace detail::q3_scenarios

}  // namespace shooters_edge::server
