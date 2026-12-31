// Quake III Arena's lag compensation (q3_antilag.hpp): the history kept each frame, the moment a
// shot goes back to, and the players moved there.
//
// ge:summary Quake III Arena's lag compensation: the history kept, a shot's moment, players moved
// ge:keywords q3 q3-antilag antilag lag-compensation rewind history moment cover
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_antilag_test.cpp
#include "shooters_edge/games/q3/server/q3_antilag.hpp"

#include "gen3/text.hpp"
#include "shooters_edge/games/q3/net/q3_space.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr double kMs = 1000.0;  // the history's clock is in seconds, the level's in ms

bool plays(const Q3Game& g, int32_t n) {
  const Q3Ent& e = g.ents[n];
  const Q3Client& c = g.clients[n];
  return e.in_use && e.is_client && c.pers.connected == Q3Connected::yes &&
         c.sess.team != gc::kQ3TeamSpectator && e.health > 0;
}

}  // namespace

void q3_lag_keep(Q3Game& g) {
  if (g.set.antilag <= 0) {
    g.lag.history.players.clear();
    return;
  }
  for (int32_t n = 0; n < g.level.max_clients; ++n) {
    if (!plays(g, n)) {
      q3_lag_forget(g, n);
      continue;
    }
    const auto& r = g.ents[n].r;
    sh::antilag_record(g.lag.history, n, g.level.time / kMs, r.origin, r.mins, r.maxs);
  }
}

void q3_lag_forget(Q3Game& g, int32_t n) { sh::antilag_clear(g.lag.history, n); }

Q3LagScope::Q3LagScope(Q3Game& g, const Q3Ent& by) : g_(g) {
  if (g.set.antilag <= 0 || !by.is_client || q3_is_bot(by)) return;
  const int32_t n = q3_num(g, by);
  if (!sh::antilag_wanted(ge::gen3::info_get(g.user_info[n], "cl_antilag"))) return;
  constexpr int kAnyRate = 77;  // read only for a lead, which a named moment has not
  g.lag.shooter = n;
  g.lag.moment = sh::antilag_target(g.clients[n].pers.cmd.server_time / kMs, 0, kAnyRate,
                                    g.level.time / kMs, true, g.set.antilag_max / kMs);
}

Q3LagScope::~Q3LagScope() { g_.lag.shooter = -1; }

bool Q3LagBodies::meets(int n) const { return plays(g, n) && g.ents[n].r.linked; }

sh::AntilagPlace Q3LagBodies::at(int n) const {
  const auto& r = g.ents[n].r;
  return {r.origin, r.mins, r.maxs};
}

void Q3LagBodies::put(int n, const sh::AntilagPlace& p) const {
  Q3Ent& e = g.ents[n];
  e.r.origin = p.origin;
  e.r.mins = p.mins;
  e.r.maxs = p.maxs;
  q3_link(g.space, e);
}

bool Q3LagBodies::clear(int n, sh::Vec3f from, int32_t pass) const {
  for (int i = 0; i < sh::kAntilagSeenPoints; ++i)
    if (q3_trace(g.space, g.ents, from, {}, {}, sh::antilag_seen_at(at(n), i), pass, gc::kQ3Solid)
            .fraction >= 1)
      return true;
  return false;
}

}  // namespace shooters_edge::server
