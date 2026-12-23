// The places kept of every body and the sweep among them (rtcw_match_past.hpp).
//
// ge:summary The bodies of a Return to Castle Wolfenstein match put where a shooter saw them
// ge:keywords rtcw match antilag rewind past-places hitscan sweep
// ge:skill shooter net
// ge:test tests/rtcw_match_ways_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_past.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "gen3/space.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;
namespace g3 = ge::gen3;
namespace sh = ge::shooter;

namespace {

// Whether `slot` has a living body in the level to be met.
bool stands(const RtcwGameRules& r, int32_t slot) {
  const RtcwEnt& e = r.game.ents[size_t(slot)];
  return r.seats[size_t(slot)].state == RtcwSeatState::kPlaying && e.r.linked &&
         r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] > 0;
}

RtcwPlace now_at(const RtcwGameRules& r, int32_t slot) {
  const RtcwEnt& e = r.game.ents[size_t(slot)];
  return {.at_ms = r.game.level_time, .origin = e.r.origin, .mins = e.r.mins, .maxs = e.r.maxs};
}

RtcwPlace between(const RtcwPlace& a, const RtcwPlace& b, int32_t ms) {
  const float share = float(ms - a.at_ms) / float(b.at_ms - a.at_ms);
  const auto part = [share](sh::Vec3f from, sh::Vec3f to) { return from + (to - from) * share; };
  return {.at_ms = ms,
          .origin = part(a.origin, b.origin),
          .mins = part(a.mins, b.mins),
          .maxs = part(a.maxs, b.maxs)};
}

// The body of `slot` as it was at `ms`: as the oldest kept, for longer ago.
RtcwPlace was_at(const RtcwGameRules& r, int32_t slot, int32_t ms) {
  const std::vector<RtcwPlace>& kept = r.match.players[size_t(slot)].places;
  RtcwPlace later = now_at(r, slot);
  for (size_t back = kept.size(); back > 0; --back) {
    const RtcwPlace& p = kept[back - 1];
    if (p.at_ms <= ms) return later.at_ms > p.at_ms && ms < later.at_ms ? between(p, later, ms) : p;
    later = p;
  }
  return later;
}

void put(RtcwGameRules& r, int32_t slot, const RtcwPlace& p) {
  RtcwEnt& e = r.game.ents[size_t(slot)];
  e.r.origin = p.origin;
  e.r.mins = p.mins;
  e.r.maxs = p.maxs;
  g3::space_link(r.space, e);
}

RtcwTrace swept(const RtcwGameRules& r, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  return g3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                         gc::rtcw_mask_shot(false));
}

}  // namespace

void rtcw_match_past_kept(RtcwGameRules& r) {
  constexpr size_t kMost = 10;
  if (!r.set.aims_at_seen) return;
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot) {
    std::vector<RtcwPlace>& kept = r.match.players[size_t(slot)].places;
    if (!stands(r, slot)) {
      kept.clear();
      continue;
    }
    if (kept.size() == kMost) kept.erase(kept.begin());
    kept.push_back(now_at(r, slot));
  }
}

void rtcw_match_past_dropped(RtcwGameRules& r, int32_t slot) {
  r.match.players[size_t(slot)].places.clear();
}

RtcwTrace rtcw_match_round_met(RtcwGameRules& r, int32_t slot, sh::Vec3f from, sh::Vec3f to,
                               int32_t past) {
  if (!r.set.aims_at_seen) return swept(r, from, to, past);
  const int32_t seen_ms = std::min(r.match.players[size_t(slot)].aimed_ms, r.game.level_time);
  std::vector<std::pair<int32_t, RtcwPlace>> moved;
  for (int32_t other = 0; other < int32_t(r.seats.size()); ++other) {
    if (other == slot || !stands(r, other) || r.match.players[size_t(other)].places.empty())
      continue;
    moved.emplace_back(other, now_at(r, other));
    put(r, other, was_at(r, other, seen_ms));
  }
  RtcwTrace met = swept(r, from, to, past);
  const bool body = met.fraction < 1 && rtcw_is_body(r, met.entity);
  const sh::Vec3f then = body ? r.game.ents[size_t(met.entity)].r.origin : sh::Vec3f{};
  for (const auto& [other, place] : moved) put(r, other, place);
  if (!body) return met;
  const sh::Vec3f now = r.game.ents[size_t(met.entity)].r.origin;
  if (swept(r, from, now, past).entity != met.entity) return swept(r, from, to, past);
  met.end = met.end + (now - then);
  return met;
}

}  // namespace shooters_edge::server
