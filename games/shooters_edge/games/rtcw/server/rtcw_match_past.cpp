// What a match hands the shared lag compensation (rtcw_match_past.hpp).
//
// ge:summary A Return to Castle Wolfenstein match's bodies for the shared lag compensation
// ge:keywords rtcw match antilag rewind past-places hitscan sweep bodies
// ge:skill shooter net
// ge:test tests/rtcw_match_ways_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_past.hpp"

#include "gen3/space.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;
namespace g3 = ge::gen3;
namespace sh = ge::shooter;

namespace {

constexpr double kMs = 1000;           // the history runs in seconds, the level in ms
constexpr double kFurthestBack = 0.5;  // s

struct Bodies {
  RtcwGameRules& r;

  RtcwEnt& entity(int slot) const { return r.game.ents[size_t(slot)]; }
  int count() const { return int(r.seats.size()); }
  bool meets(int slot) const {
    return r.seats[size_t(slot)].state == RtcwSeatState::kPlaying && entity(slot).r.linked &&
           r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] > 0;
  }
  sh::AntilagPlace at(int slot) const {
    const auto& body = entity(slot).r;
    return {.origin = body.origin, .mins = body.mins, .maxs = body.maxs};
  }
  void put(int slot, const sh::AntilagPlace& place) const {
    RtcwEnt& e = entity(slot);
    e.r.origin = place.origin;
    e.r.mins = place.mins;
    e.r.maxs = place.maxs;
    g3::space_link(r.space, e);
  }
};

}  // namespace

void rtcw_match_past_kept(RtcwGameRules& r) {
  if (!r.set.aims_at_seen) {
    r.match.past.players.clear();
    return;
  }
  const Bodies bodies{r};
  for (int slot = 0; slot < bodies.count(); ++slot) {
    if (!bodies.meets(slot)) {
      rtcw_match_past_dropped(r, slot);
      continue;
    }
    const sh::AntilagPlace now = bodies.at(slot);
    sh::antilag_record(r.match.past, slot, r.game.level_time / kMs, now.origin, now.mins, now.maxs);
  }
}

void rtcw_match_past_dropped(RtcwGameRules& r, int32_t slot) {
  sh::antilag_clear(r.match.past, slot);
}

RtcwTrace rtcw_match_round_met(RtcwGameRules& r, int32_t slot, sh::Vec3f from, sh::Vec3f to,
                               int32_t past) {
  const auto line = [&](sh::Vec3f end) {
    return g3::space_trace(r.space, r.game.ents.data(), from, {}, {}, end, past,
                           gc::rtcw_mask_shot(false));
  };
  if (!r.set.aims_at_seen) return line(to);

  constexpr int kAnyRate = 77;  // read for a lead alone, and a moment that is named has none
  const double seen = sh::antilag_target(r.match.players[size_t(slot)].aimed_ms / kMs, 0, kAnyRate,
                                         r.game.level_time / kMs, true, kFurthestBack);
  Bodies bodies{r};
  sh::Vec3f then, since;  // where whoever was met stood, and how far he has come from there
  RtcwTrace met = sh::antilag_shot(
      bodies, slot,
      [&](int other, sh::AntilagPlace& place) {
        return sh::antilag_past(sh::antilag_ring(r.match.past, other), seen, place);
      },
      [&] { return line(to); },
      [&](const RtcwTrace& hit) {
        if (hit.fraction >= 1 || !rtcw_is_body(r, hit.entity)) return -1;
        then = bodies.at(hit.entity).origin;
        return int(hit.entity);
      },
      [&](int other) {
        const sh::Vec3f now = bodies.at(other).origin;
        if (line(now).entity != other) return false;
        since = now - then;
        return true;
      });
  met.end = met.end + since;
  return met;
}

}  // namespace shooters_edge::server
