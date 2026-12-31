// Return to Castle Wolfenstein's barrels and jets of flame (rtcw_game_barrels.hpp).
//
// ge:summary Return to Castle Wolfenstein's barrels: leak, burst, lid, blast, smoke; fire columns
// ge:keywords rtcw props_flamebarrel props_firecolumn barrel oil-slick lid blast smoke
// ge:skill shooter
// ge:test tests/rtcw_game_furniture_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_barrels.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include "gen3/angles.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_missile_path.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kSmokes = 1, kNoLid = 2, kOil = 4;  // a barrel's flags
constexpr int32_t kFrameMs = 100;

// A match's barrel and its lid say that they smoke; each client draws that itself.
bool smoke_is_drawn(const RtcwGameRules& r) { return r.set.release == gc::RtcwRelease::kMulti; }

RtcwEnt& ent_of(RtcwGameRules& r, int32_t entity) { return r.game.ents[size_t(entity)]; }

// What it strikes takes the most of a rocket, and little is left for those beside it.
constexpr gc::RtcwCharge kFlying = {.name = "",
                                    .weapon = gc::kRtcwWeaponPanzerfaust,
                                    .thrown = false,
                                    .blast = 20,
                                    .reach = 60,
                                    .speed = 900,
                                    .burst_death = gc::kRtcwDeathRocketSplash,
                                    .strike_death = gc::kRtcwDeathRocket};

// Something flying from `entity` along `way` for `for_ms`: a lid until told otherwise.
RtcwEnt& let_fly(RtcwGameRules& r, int32_t entity, sh::Vec3f from, sh::Vec3f way, float speed,
                 int32_t for_ms) {
  constexpr int32_t kStrike = 100, kAhead = 50;
  constexpr float kEither = 100;
  sh::normalize(way);
  const sh::Vec3f goes = way * (speed + float(ge::core::range(r.dice, -1, 1)) * kEither);
  RtcwMissileInAir m;
  m.charge = &kFlying;
  m.load = {.strike = kStrike, .blast = kFlying.blast, .reach = kFlying.reach};
  m.shooter = entity;
  m.bursts_ms = r.game.level_time + for_ms;
  m.lid = true;
  RtcwEnt& e = rtcw_borrow(r);
  m.entity = e.s.number;
  e.s.type = rtcw_type_of(r, kRtcwTypeLid);
  e.s.weapon = kFlying.weapon;
  e.s.flags = kRtcwMissileBouncesHalf;
  e.s.pos.kind = gc::kRtcwTrGravity;
  e.s.pos.time = r.game.level_time - kAhead;
  for (int i = 0; i < 3; ++i) {
    e.s.pos.base[i] = from[i];
    e.s.pos.delta[i] = std::trunc(goes[i]);
  }
  e.r.origin = from;
  e.r.owner = entity;
  e.r.sv_flags = kRtcwSvUseCurrentOrigin;
  g3::space_link(r.space, e);
  r.missiles.push_back(m);
  return e;
}

// What spreads from a barrel: a puff of smoke rising, or oil over the floor. How wide it is at
// first and in the end, its third number (a puff's speed up, a slick's ms), and how long it shows
// and fades when that is told apart.
struct Spread {
  int32_t event;
  sh::Vec3f grows;
  int32_t shows_ms = 0, fades_ms = 0;
};
constexpr Spread kPuff = {kRtcwSpEventSmoke, {8, 64, 50}, 4000, 1000};
constexpr Spread kSlick = {kRtcwSpEventSlick, {16, 48, 10000}};

RtcwEnt& spread(RtcwGameRules& r, const Spread& what, sh::Vec3f at) {
  RtcwEnt& told = rtcw_tell(r, at, what.event);
  const float place[] = {at.x, at.y, at.z};
  const float grows[] = {what.grows.x, what.grows.y, what.grows.z};
  std::ranges::copy(place, told.s.origin);
  std::ranges::copy(grows, told.s.angles2);
  told.s.time = what.shows_ms;
  told.s.time2 = what.fades_ms;
  return told;
}

void blow_up(RtcwGameRules& r, const RtcwFurniture& f, sh::Vec3f at) {
  constexpr int32_t kBlast = 100;
  constexpr float kReach = 150;
  const float up[3] = {0, 0, 1};
  rtcw_tell(r, at, kRtcwSpEventSmallBurst).s.event_parm = gc::protocol::direction_index(up);
  rtcw_blast(r, {.at = {std::trunc(at.x), std::trunc(at.y), std::trunc(at.z)},
                 .shooter = f.entity,
                 .damage = kBlast,
                 .reach = kReach,
                 .cause = gc::kRtcwDeathGrenadeSplash,
                 .spared = f.entity});
}

}  // namespace

void rtcw_barrel_leaks(RtcwGameRules& r, RtcwFurniture& f) {
  const bool oil = (r.game.sp[size_t(f.entity)].spawnflags & kOil) != 0;
  if (!oil || std::exchange(f.slick, true)) return;
  spread(r, kSlick, ent_of(r, f.entity).r.origin).s.density = f.entity;
}

void rtcw_barrel_bursts(RtcwGameRules& r, RtcwFurniture& f) {
  constexpr int32_t kDriesMs = 1000, kPuffs = 150, kMorePuffs = 100;
  const int32_t now = r.game.level_time;
  const RtcwSpEntity& e = r.game.sp[size_t(f.entity)];
  if ((e.spawnflags & kSmokes) != 0 && smoke_is_drawn(r)) {
    ent_of(r, f.entity).s.flags = gc::kRtcwMpFlagSmokesBlack;
  } else if ((e.spawnflags & kSmokes) != 0) {
    f.puffs = kPuffs + ge::core::int_in(r.dice, 0, kMorePuffs - 1) - 1;
    f.puff_ms = now + kFrameMs;
  }
  if ((e.spawnflags & kOil) != 0) f.dry_ms = now + kDriesMs;
  // Let fly by the frame, not here: a missile may have set it off, and its list is being walked.
  if ((e.spawnflags & kNoLid) == 0) f.lid_ms = now;
  f.blast_ms = now + kFrameMs;
  const std::string names = e.target;
  rtcw_use_named(r, names, f.entity, -1);
}

void rtcw_barrel_goes_on(RtcwGameRules& r, RtcwFurniture& f) {
  constexpr int32_t kLidMs = 3000;
  const int32_t now = r.game.level_time;
  const sh::Vec3f at = ent_of(r, f.entity).r.origin;
  const auto comes = [now](int32_t& ms) {
    if (ms < 0 || now < ms) return false;
    ms = -1;
    return true;
  };
  if (comes(f.lid_ms)) {
    sh::Vec3f way = sh::angle_vectors(ent_of(r, f.entity).r.angles).forward;
    way.z = 1;
    RtcwEnt& lid = let_fly(r, f.entity, at, way, kFlying.speed, kLidMs);
    if (smoke_is_drawn(r)) lid.s.flags |= gc::kRtcwMpFlagSmokesBlack;
  }
  if (comes(f.dry_ms)) rtcw_tell(r, at, kRtcwSpEventSlickGone).s.density = f.entity;
  if (comes(f.puff_ms) && f.puffs-- > 0) {
    spread(r, kPuff, at);
    f.puff_ms = now + kFrameMs;
  }
  if (comes(f.blast_ms)) blow_up(r, f, at);
}

void rtcw_barrel_driven(RtcwGameRules& r, const RtcwFurniture& f) {
  constexpr float kPerDamage = 0.25f, kHair = 0.01f, kWider = 2;
  if ((r.game.sp[size_t(f.entity)].spawnflags & kSmokes) != 0 || f.dealt_by < 0) return;
  RtcwEnt& e = ent_of(r, f.entity);
  const sh::Vec3f from = e.r.origin;
  const float yaw = g3::yaw_of(from - ent_of(r, f.dealt_by).r.origin);
  const sh::Vec3f to =
      from + sh::angle_vectors({0, yaw, 0}).forward * (float(f.dealt) * kPerDamage);
  const auto go = [&](float wider) {
    const sh::Vec3f mins = e.r.mins + sh::Vec3f{-wider, -wider, kHair};
    const sh::Vec3f maxs = e.r.maxs + sh::Vec3f{wider, wider, -kHair};
    return g3::space_trace(r.space, r.game.ents.data(), from, mins, maxs, to, f.entity,
                           gc::rtcw_mask_shot(true));
  };
  RtcwTrace hit = go(0);
  if (hit.fraction < 1) hit = go(kWider);
  e.r.origin = hit.end;
  for (int i = 0; i < 3; ++i) e.s.pos.base[i] = hit.end[i];
  g3::space_link(r.space, e);
}

void rtcw_barrel_slips(RtcwGameRules& r, const RtcwFurniture& f) {
  constexpr float kNear = 64, kShove = 32;
  constexpr int32_t kForMs = 64;
  gc::RtcwPlayerState& ps = r.game.clients[0];
  if (!rtcw_is_body(r, 0) || ps.ground_entity == gc::kRtcwEntityNone || ps.move_time != 0) return;
  if (sh::length(ent_of(r, 0).r.origin - ent_of(r, f.entity).r.origin) >= kNear) return;
  if (ps.velocity[0] == 0 && ps.velocity[1] == 0 && ps.velocity[2] == 0) return;
  ps.velocity[0] += float(ge::core::range(r.dice, 0, 1)) * kShove;
  ps.velocity[1] += float(ge::core::range(r.dice, 0, 1)) * kShove;
  ps.move_time = kForMs;
  ps.move_flags |= gc::kRtcwFlagTimeKnockback;
}

void rtcw_fire_columns_frame(RtcwGameRules& r) {
  constexpr int32_t kSpiral = 1, kSmoky = 2, kFalls = 4, kFloats = 8, kForMs = 3000;
  for (RtcwFireColumn& c : r.furnishings.columns) {
    if (!c.wanted) continue;
    c.wanted = false;
    const RtcwSpEntity& e = r.game.sp[size_t(c.entity)];
    const sh::Vec3f from{e.origin[0], e.origin[1], e.origin[2]};
    sh::Vec3f way{0, 0, 1};
    for (const RtcwSpEntity& other : r.game.sp) {
      if (e.target.empty() || other.number < 0 || !g3::same_word(other.target_name, e.target))
        continue;
      way = sh::Vec3f{other.origin[0], other.origin[1], other.origin[2]} - from;
      break;
    }
    RtcwEnt& fire = let_fly(r, c.entity, from, way, e.speed != 0 ? e.speed : kFlying.speed,
                            e.duration != 0 ? int32_t(e.duration * 1000.0f) : kForMs);
    fire.s.type =
        rtcw_type_of(r, (e.spawnflags & kSmoky) != 0 ? kRtcwTypeSmokeColumn : kRtcwTypeFireColumn);
    fire.s.pos.kind = (e.spawnflags & kFalls) != 0    ? gc::kRtcwTrGravity
                      : (e.spawnflags & kFloats) != 0 ? gc::kRtcwTrGravityLow
                                                      : gc::kRtcwTrLinear;
    if ((e.spawnflags & kSpiral) != 0) fire.s.density = e.radius;
    fire.s.angles[0] = float(e.count);
    fire.s.angles[1] = float(e.start_size);
    fire.s.angles[2] = float(e.end_size);
  }
}

const gc::RtcwCharge& rtcw_flung_charge() { return kFlying; }

}  // namespace shooters_edge::server
