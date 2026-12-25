// Another game's weapons fired (rtcw_worn_shots.hpp).
//
// ge:summary Lines, cuts, flyers and a discharge by another game's numbers, struck and told
// ge:keywords rtcw classic-remix worn-shots pellets rail beam nail bolt lob discharge
// ge:skill classic shooter
// ge:test tests/rtcw_worn_shots_test.cpp
#include "shooters_edge/rtcw/server/rtcw_worn_shots.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_past.hpp"
#include "shooters_edge/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kZooming = 0x400000;  // of the entity flags: the binoculars are up
constexpr int32_t kNoMarks = 0x10;      // a surface nothing leaves a mark on

struct Shot {
  const gc::RtcwWornArm& arm;
  int32_t slot;
  int32_t cause;
  int32_t lines;  // this time
  sh::Vec3f eye;
  sh::Vec3f view;  // degrees
  sh::ViewAxes way;
};

Shot shot_of(const RtcwGameRules& r, int32_t slot, const gc::RtcwWornArm& arm, int32_t shots) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const sh::Vec3f view{ps.view_angles[0], ps.view_angles[1], ps.view_angles[2]};
  const float(&at)[3] = r.game.ents[size_t(slot)].s.pos.base;
  return {.arm = arm,
          .slot = slot,
          .cause = r.game.single() ? gc::rtcw_sp_weapon(ps.weapon).death
                                   : gc::rtcw_mp_weapon(ps.weapon).death,
          .lines = arm.run >= 0 && shots > 0 ? shots : arm.lines,
          .eye = {at[0], at[1], at[2] + float(ps.view_height)},
          .view = view,
          .way = sh::angle_vectors(view)};
}

RtcwTrace line_met(RtcwGameRules& r, int32_t slot, sh::Vec3f from, sh::Vec3f to, int32_t past) {
  if (!r.game.single()) return rtcw_match_round_met(r, slot, from, to, past);
  return ge::gen3::space_trace(r.space, r.game.ents.data(), from, {}, {}, to, past,
                               gc::rtcw_mask_shot(true));
}

// What one shot's lines did to each body.
struct Struck {
  struct Body {
    int32_t entity = 0, damage = 0;
    sh::Vec3f at;
  };
  std::array<Body, 16> bodies;
  size_t count = 0;

  // `once`: more than one of its lines does no more than the first.
  void add(int32_t entity, int32_t damage, sh::Vec3f at, bool once) {
    for (Body& b : std::span(bodies).first(count)) {
      if (b.entity != entity) continue;
      if (!once) b.damage += damage;
      return;
    }
    if (count < bodies.size()) bodies[count++] = {entity, damage, at};
  }
};

// One line from `from` to `to`, `shows` when what it meets is marked and may break.
void line(RtcwGameRules& r, const Shot& s, sh::Vec3f from, sh::Vec3f to, bool shows, Struck& hit) {
  constexpr int kMostMet = 12;
  const sh::Vec3f along = s.way.forward;
  int32_t past = s.slot;
  for (int n = 0; n < kMostMet; ++n) {
    const RtcwTrace met = line_met(r, s.slot, from, to, past);
    if (r.game.single() && shows)
      rtcw_campaign_bullet(r.game, r.campaign, {.from = s.slot, .start = from, .end = met.end});
    const sh::Vec3f at = gc::rtcw_shot_mark(met.end, from);
    const bool body = rtcw_is_body(r, met.entity);
    if (met.fraction < 1 && (body || shows)) {
      if (r.game.single()) rtcw_dressing_shot(r, met);
      if ((met.surface_flags & kNoMarks) == 0) rtcw_round_marked(r, s.slot, along, met, at);
    }
    if (body) {
      if (r.game.single() && rtcw_glances(r, met.entity)) return;
      hit.add(met.entity, s.arm.damage, at, s.arm.aside > 0);
      if (!s.arm.pierces) return;
    } else {
      if (!shows || rtcw_missile_shot(r, met.entity, s.arm.damage)) return;
      const bool nearly = rtcw_break_nearly(r, met.entity, s.arm.damage);
      if (!rtcw_break_harm(r, met.entity, s.slot, s.arm.damage, s.cause) || !nearly) return;
    }
    past = met.entity;
    from = at;
  }
}

// How far one line strays, across and up, as shares of the way forward.
struct Stray {
  float across, up;
};
Stray stray_of(RtcwGameRules& r, const gc::RtcwWornArm& arm) {
  constexpr double kTurn = 6.283185307179586;
  const auto throw_one = [&r] { return float(ge::core::range(r.dice, -1, 1)); };
  if (!arm.round) {
    const float across = throw_one();
    return {across * arm.across, throw_one() * arm.up};
  }
  const double round = ge::core::range(r.dice, 0, kTurn);
  const auto up = float(ge::core::libm::sin(round)) * throw_one();
  const auto across = float(ge::core::libm::cos(round)) * throw_one();
  return {across * arm.across, up * arm.up};
}

void lines(RtcwGameRules& r, const Shot& s) {
  const gc::RtcwWornArm& arm = s.arm;
  Struck hit;
  for (int32_t n = 0; n < s.lines; ++n) {
    sh::ViewAxes way = s.way;
    if (arm.apart > 0) {
      const float turned = n < arm.lines / 2 ? -arm.apart : arm.apart;
      way = sh::angle_vectors({s.view.x, s.view.y + turned, s.view.z});
    }
    const Stray off = stray_of(r, arm);
    const sh::Vec3f to =
        s.eye + (way.forward + way.right * off.across + way.up * off.up) * arm.reach;
    line(r, s, s.eye, to, true, hit);
    if (arm.aside <= 0) continue;
    // A beam is as wide as this for bodies alone.
    const sh::Vec3f side = way.right * arm.aside;
    line(r, s, s.eye + side, to + side, false, hit);
    line(r, s, s.eye - side, to - side, false, hit);
  }
  for (const Struck::Body& b : std::span(hit.bodies).first(hit.count))
    rtcw_harm(r, {.target = b.entity,
                  .attacker = s.slot,
                  .way = s.way.forward,
                  .at = b.at,
                  .damage = b.damage,
                  .cause = s.cause,
                  .headless = true});
}

bool blade_proof(const RtcwGameRules& r, int32_t body) {
  const int32_t n =
      r.game.single() && body < kRtcwWatchSlots ? r.campaign.cast_in[size_t(body)] : -1;
  return n >= 0 && gc::rtcw_sp_blade_proof(r.campaign.casts[size_t(n)].setup.character);
}

void cut(RtcwGameRules& r, const Shot& s) {
  const RtcwTrace met = ge::gen3::space_trace(r.space, r.game.ents.data(), s.eye, {}, {},
                                              s.eye + s.way.forward * s.arm.reach, s.slot,
                                              gc::rtcw_mask_shot(r.game.single()));
  if (met.fraction >= 1 || (met.surface_flags & kNoMarks) != 0) return;
  const bool body = rtcw_is_body(r, met.entity);
  RtcwEnt& told = rtcw_tell(r, met.end, body ? kRtcwSpEventBladeHit : kRtcwSpEventBladeMiss);
  const float normal[3] = {met.normal.x, met.normal.y, met.normal.z};
  told.s.other_entity = met.entity;
  told.s.event_parm = gc::protocol::direction_index(normal);
  told.s.weapon = r.game.clients[size_t(s.slot)].weapon;
  told.s.damage_flags = gc::kRtcwWornMissile;
  if (!body) {
    rtcw_break_harm(r, met.entity, s.slot, s.arm.damage, s.cause);
    return;
  }
  if (blade_proof(r, met.entity)) return;
  rtcw_harm(r, {.target = met.entity,
                .attacker = s.slot,
                .way = s.way.forward,
                .at = met.end,
                .damage = s.arm.damage,
                .cause = s.cause,
                .headless = true});
}

void put(float (&to)[3], sh::Vec3f v) {
  for (int i = 0; i < 3; ++i) to[i] = std::trunc(v[i]);
}

void send(RtcwGameRules& r, const Shot& s) {
  constexpr float kRight = 4, kDown = 8;  // from the eye, where it leaves the gun
  constexpr int32_t kAhead = 50;          // it is this far on its way already when first seen
  const gc::RtcwWornArm& arm = s.arm;
  const auto thrown = [&r](float most) { return most * float(ge::core::range(r.dice, -1, 1)); };
  sh::Vec3f along = s.way.forward + sh::Vec3f{0, 0, arm.loft};
  sh::normalize(along);
  sh::Vec3f speed = along * arm.charge.speed + s.way.up * arm.lift;
  if (arm.scatter > 0) {
    speed = speed + s.way.right * thrown(arm.scatter);
    speed = speed + s.way.up * thrown(arm.scatter);
  }
  // Never out of the far side of a wall the player stands against.
  const sh::Vec3f gun = s.eye + s.way.right * kRight - s.way.up * kDown;
  const RtcwTrace wall = ge::gen3::space_trace(r.space, r.game.ents.data(), s.eye, {}, {}, gun,
                                               s.slot, gc::rtcw_mask_shot(r.game.single()));

  RtcwMissileInAir m;
  m.charge = &arm.charge;
  m.load = {.strike = arm.strike + (arm.luck > 0 ? ge::core::int_in(r.dice, 0, arm.luck - 1) : 0),
            .blast = arm.charge.blast,
            .reach = arm.charge.reach,
            .speed = arm.charge.speed};
  m.shooter = s.slot;
  m.bursts_ms = r.game.level_time + arm.burns_ms;
  RtcwFlight go;
  go.at = wall.fraction < 1 ? s.eye : gun;
  for (int i = 0; i < 3; ++i) go.at[i] = std::trunc(go.at[i]);
  go.owner = s.slot;
  go.flags = arm.charge.thrown ? kRtcwMissileBouncesHalf : 0;
  go.path.kind = arm.charge.thrown ? gc::kRtcwTrGravity : gc::kRtcwTrLinear;
  go.path.time = r.game.level_time - kAhead;
  put(go.path.base, go.at);
  put(go.path.delta, speed);
  rtcw_missile_send(r, m, go).s.damage_flags = gc::kRtcwWornMissile;
}

// Fired in the water, every round left goes at once, into the one who holds it as well.
bool let_go(RtcwGameRules& r, const Shot& s) {
  constexpr int32_t kWaist = 2;
  constexpr float kPastPoints = 40, kFades = 0.5f;
  if (s.arm.let_go <= 0 || r.perils[size_t(s.slot)].depth < kWaist) return false;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(s.slot)];
  const gc::RtcwRelease release = r.set.release;
  const int32_t left = gc::rtcw_worn_rounds(ps, ps.weapon, release);
  gc::rtcw_worn_spend(ps, ps.weapon, release, left);
  const int32_t damage = (left + s.arm.cost) * s.arm.let_go;
  rtcw_blast(r, {.at = r.game.ents[size_t(s.slot)].r.origin,
                 .shooter = s.slot,
                 .damage = damage,
                 .reach = float(damage) + kPastPoints,
                 .fades = kFades,
                 .cause = s.cause});
  return true;
}

void strike(RtcwGameRules& r, const Shot& s) {
  switch (s.arm.shot) {
    case gc::RtcwWornShot::kCut:
      return cut(r, s);
    case gc::RtcwWornShot::kLines:
      return lines(r, s);
    case gc::RtcwWornShot::kSent:
      return send(r, s);
  }
}

const gc::RtcwWornArm* arm_of(const RtcwGameRules& r, int32_t weapon) {
  return gc::rtcw_worn_arm(gc::rtcw_worn(r.set.wear, r.set.release), weapon);
}

}  // namespace

bool rtcw_worn_fire(RtcwGameRules& r, int32_t slot, int32_t shots) {
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const bool cast = (r.game.ents[size_t(slot)].r.sv_flags & kRtcwSvCast) != 0;
  if (cast || (ps.entity_flags & kZooming) != 0) return false;
  const int32_t weapon = ps.weapon;
  const gc::RtcwWornArm* arm = arm_of(r, weapon);
  if (arm == nullptr) return false;
  if (arm->waits_ms > 0) {
    RtcwSeat& seat = r.seats[size_t(slot)];
    seat.strike_due = r.game.level_time + arm->waits_ms;
    seat.strike_weapon = weapon;
  } else if (const Shot s = shot_of(r, slot, *arm, shots); !let_go(r, s)) {
    strike(r, s);
  }
  if (r.game.single()) rtcw_campaign_fired(r.game, r.campaign, slot, weapon);
  return true;
}

void rtcw_worn_frame(RtcwGameRules& r) {
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot) {
    RtcwSeat& seat = r.seats[size_t(slot)];
    if (seat.strike_due == 0) continue;
    gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
    const gc::RtcwWornArm* arm = arm_of(r, ps.weapon);
    const bool lives = seat.state == RtcwSeatState::kPlaying && ps.stats[gc::kRtcwStatHealth] > 0;
    if (!lives || arm == nullptr || arm->waits_ms == 0 || ps.weapon != seat.strike_weapon) {
      seat.strike_due = 0;
      continue;
    }
    if (r.game.level_time < seat.strike_due) continue;
    seat.strike_due = 0;
    if (gc::rtcw_worn_rounds(ps, ps.weapon, r.set.release) < arm->cost) continue;
    gc::rtcw_worn_spend(ps, ps.weapon, r.set.release, arm->cost);
    strike(r, shot_of(r, slot, *arm, 0));
  }
}

}  // namespace shooters_edge::server
