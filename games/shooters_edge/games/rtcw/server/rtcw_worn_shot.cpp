// What the shots of another game's weapons do to this world (rtcw_worn_shot.hpp).
//
// ge:summary Lines, marks, breakage, gathered blows, cuts and flights of a borrowed weapon's shot
// ge:keywords rtcw classic-remix worn-shots shot-host one-path lands deal cut launch
// ge:skill classic shooter
// ge:test tests/rtcw_worn_shots_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_worn_shot.hpp"

#include <cmath>
#include <span>

#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_dressing.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_past.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kNoMarks = 0x10;  // a surface nothing leaves a mark on

bool blade_proof(const RtcwGameRules& r, int32_t body) {
  const int32_t n =
      r.game.single() && body < kRtcwWatchSlots ? r.campaign.cast_in[size_t(body)] : -1;
  return n >= 0 && gc::rtcw_sp_blade_proof(r.campaign.casts[size_t(n)].setup.character);
}

void put(float (&to)[3], sh::Vec3f v) {
  for (int i = 0; i < 3; ++i) to[i] = std::trunc(v[i]);
}

}  // namespace

RtcwWornMet RtcwWornShot::line(Vec from, Vec to, int32_t past) const {
  RtcwWornMet m{.met = r.game.single()
                           ? ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to,
                                                   past, gc::rtcw_mask_shot(true))
                           : rtcw_match_round_met(r, slot, from, to, past),
                .from = from,
                .to = to};
  m.body = !clear(m) && rtcw_is_body(r, m.met.entity);
  return m;
}

void RtcwWornShot::heard(const Met& m) const {
  if (r.game.single())
    rtcw_campaign_bullet(r.game, r.campaign, {.from = slot, .start = m.from, .end = m.met.end});
}

void RtcwWornShot::mark(const Met& m) const {
  if (r.game.single()) rtcw_dressing_shot(r, m.met);
  if ((m.met.surface_flags & kNoMarks) == 0)
    rtcw_round_marked(r, slot, way.forward, m.met, gc::rtcw_shot_mark(m.met.end, m.from));
}

bool RtcwWornShot::glances(const Met& m) const {
  return r.game.single() && rtcw_glances(r, m.met.entity);
}

void RtcwWornShot::add(int32_t body, int32_t damage, Vec at) {
  for (Blow& b : std::span(blows).first(bodies)) {
    if (b.entity != body) continue;
    b.damage += damage;
    return;
  }
  if (bodies < blows.size()) blows[bodies++] = {body, damage, at};
}

bool RtcwWornShot::breaks_through(const Met& m, int32_t damage) const {
  if (rtcw_missile_shot(r, m.met.entity, damage)) return false;
  const bool nearly = rtcw_break_nearly(r, m.met.entity, damage);
  return rtcw_break_harm(r, m.met.entity, slot, damage, cause) && nearly;
}

void RtcwWornShot::lands(Met m, int32_t damage) {
  constexpr int kMostMet = 12;
  for (int n = 0; n < kMostMet && !clear(m); ++n) {
    mark(m);
    const Vec at = gc::rtcw_shot_mark(m.met.end, m.from);
    if (m.body) {
      if (!glances(m)) add(m.met.entity, damage, at);
      return;
    }
    if (!breaks_through(m, damage)) return;
    m = line(at, m.to, m.met.entity);
    heard(m);
  }
}

bool RtcwWornShot::through(const Met& m, int32_t damage, int32_t& past, Vec& from) {
  heard(m);
  if (clear(m)) return false;
  mark(m);
  const Vec at = gc::rtcw_shot_mark(m.met.end, m.from);
  if (m.body) {
    if (glances(m)) return false;
    add(m.met.entity, damage, at);
  } else if (!breaks_through(m, damage)) {
    return false;
  }
  past = m.met.entity;
  from = at;
  return true;
}

void RtcwWornShot::cut(const Met& m, int32_t damage) const {
  if (clear(m) || (m.met.surface_flags & kNoMarks) != 0) return;
  RtcwEnt& told = rtcw_tell(r, m.met.end, m.body ? kRtcwSpEventBladeHit : kRtcwSpEventBladeMiss);
  const float normal[3] = {m.met.normal.x, m.met.normal.y, m.met.normal.z};
  told.s.other_entity = m.met.entity;
  told.s.event_parm = gc::protocol::direction_index(normal);
  told.s.weapon = r.game.clients[size_t(slot)].weapon;
  told.s.damage_flags = gc::kRtcwWornMissile;
  if (!m.body) {
    rtcw_break_harm(r, m.met.entity, slot, damage, cause);
    return;
  }
  if (blade_proof(r, m.met.entity)) return;
  rtcw_harm(r, {.target = m.met.entity,
                .attacker = slot,
                .way = way.forward,
                .at = m.met.end,
                .damage = damage,
                .cause = cause,
                .headless = true});
}

void RtcwWornShot::deal() {
  for (const Blow& b : std::span(blows).first(bodies))
    rtcw_harm(r, {.target = b.entity,
                  .attacker = slot,
                  .way = way.forward,
                  .at = b.at,
                  .damage = b.damage,
                  .cause = cause,
                  .headless = true});
  bodies = 0;
}

void RtcwWornShot::launch(Vec start, Vec speed, int32_t strike) const {
  constexpr int32_t kAhead = 50;  // it is this far on its way already when first seen
  const RtcwTrace wall = ge::gen3::space_trace(r.space, r.game.ents.data(), eye, {}, {}, start,
                                               slot, gc::rtcw_mask_shot(r.game.single()));
  RtcwMissileInAir m;
  m.charge = &arm.charge;
  m.load = {.strike = strike,
            .blast = arm.charge.blast,
            .reach = arm.charge.reach,
            .speed = arm.charge.speed};
  m.shooter = slot;
  m.bursts_ms = r.game.level_time + arm.burns_ms;
  RtcwFlight go;
  go.at = wall.fraction < 1 ? eye : start;
  for (int i = 0; i < 3; ++i) go.at[i] = std::trunc(go.at[i]);
  go.owner = slot;
  go.flags = arm.charge.thrown ? kRtcwMissileBouncesHalf : 0;
  go.path.kind = arm.charge.thrown ? gc::kRtcwTrGravity : gc::kRtcwTrLinear;
  go.path.time = r.game.level_time - kAhead;
  put(go.path.base, go.at);
  put(go.path.delta, speed);
  rtcw_missile_send(r, m, go).s.damage_flags = gc::kRtcwWornMissile;
}

}  // namespace shooters_edge::server
