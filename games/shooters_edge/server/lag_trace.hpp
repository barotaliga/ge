// A PLAYER'S LINE TRACED WITH LAG COMPENSATION, for rules whose world is ge::shooter's (the two
// program servers): the others put where the shooter saw them (`RulesCommon::lag_rewind`), the
// line traced, everyone put back. With `RulesCommon::lag_cover` (sv_antilag_cover) a player it met
// in his past is hit only when the line's start sees him where he is now too; otherwise the line
// is traced again with everyone where he is.
//
// ge:summary A player's line traced with the others where he saw them, and again when one has cover
// ge:keywords antilag lag-compensation lag_trace sv_antilag_cover rewound-trace behind-cover
// ge:skill shooter net
// ge:test tests/shooters_edge_qw_server_play_test.cpp
#pragma once

#include "shooter/antilag.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::server {

// `sweep()` traces the line from `start` past entity `pass`; `shooter` is the client whose line it
// is (0: nobody's, traced as things are).
template <class Sweep>
sh::HullTrace lag_trace(RulesCommon& r, int shooter, sh::Vec3f start, int pass, Sweep&& sweep) {
  if (shooter == 0) return sweep();
  r.lag_rewind(r.lag_ctx, shooter, true);
  const sh::HullTrace hit = sweep();
  const bool player = r.lag_cover && hit.ent >= 1 && hit.ent <= sh::kMaxClients;
  const sh::Edict& met = r.sv.edicts[static_cast<size_t>(player ? hit.ent : 0)];
  const sh::Vec3f then = met.origin;
  r.lag_rewind(r.lag_ctx, shooter, false);
  if (!player || met.origin == then) return hit;
  for (int i = 0; i < sh::kAntilagSeenPoints; i++) {
    const sh::Vec3f to = sh::antilag_seen_at({met.origin, met.mins, met.maxs}, i);
    if (sh::trace_move(r.sv, start, {}, {}, to, sh::kTraceNoMonsters, pass).fraction >= 1)
      return hit;
  }
  return sweep();
}

}  // namespace shooters_edge::server
