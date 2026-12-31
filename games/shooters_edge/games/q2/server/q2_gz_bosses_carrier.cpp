// Ground Zero's carrier (q2_gz_bosses.cpp says what each boss does): the brood brought out of
// its slots, the answer to a player's power-ups, and the carrier's guns, grenades, rockets, rail,
// choice, frames and pains.
//
// ge:summary Ground Zero's carrier: its brood, power-up answers, guns, rockets, rail and pains
// ge:keywords q2 ground-zero rogue boss carrier brood spawn-slots power-up-answer
// ge:skill shooter
// ge:test tests/shooters_edge_q2_gz_bosses_test.cpp
#include "shooters_edge/games/q2/server/q2_gz_bosses_internal.hpp"

namespace shooters_edge::server::monster_ai {

using namespace detail::q2_gz_bosses;

namespace detail::q2_gz_bosses {

// ---- The brood ----

// A spare grown at `at` as class `classname` for boss `m`: its row, or -1 when none is free or
// it does not fit there (a flier needs only room, a stalker ground within 256 too).
int grow_one(Q2Server& s, Q2Monster& m, const char* classname, sh::Vec3f at) {
  int k = kind_of(s, classname);
  if (k < 0) k = kind_of(s, kFlyer);
  if (k < 0) return -1;
  const Kind& kd = kKinds[k];
  sh::Vec3f spot = at;
  if (kd.flies) {
    ge::classic::Q2Trace t = map_trace(s, at, kd.mins, kd.maxs, at, kMonsterMask, m.entity);
    if (t.start_solid || t.all_solid) {
      spot = at + sh::Vec3f{0, 0, 32};
      t = map_trace(s, spot, kd.mins, kd.maxs, spot, kMonsterMask, m.entity);
      if (t.start_solid || t.all_solid) return -1;
    }
  } else {
    ge::classic::Q2Trace t = map_trace(s, at, kd.mins, kd.maxs, at, kMonsterMask, m.entity);
    for (float up = 0; (t.start_solid || t.all_solid) && up < 64; up += 16) {
      spot = at + sh::Vec3f{0, 0, up + 16};
      t = map_trace(s, spot, kd.mins, kd.maxs, spot, kMonsterMask, m.entity);
    }
    if (t.start_solid || t.all_solid) return -1;
    const ge::classic::Q2Trace down =
        map_trace(s, spot, kd.mins, kd.maxs, spot - sh::Vec3f{0, 0, 256}, kMonsterMask, m.entity);
    if (down.fraction >= 1) return -1;
    spot = down.end;
  }
  Q2Monster* spare = free_spare(s, m);
  if (spare == nullptr) return -1;
  become(s, *spare, k, row_of(s, m), spot);
  spare->grow_until = s.level_time + 0.3;
  spare->ideal_yaw = body(s, m).angles.y;
  return static_cast<int>(spare - s.monsters.data());
}

// Spare row `i` comes out, hunting `foe`.
Q2Monster* bring(Q2Server& s, Q2Monster& m, int i, int foe) {
  if (i < 0 || size_t(i) >= s.monsters.size()) return nullptr;
  Q2Monster& o = s.monsters[size_t(i)];
  if (!o.spare || o.commander != row_of(s, m)) return nullptr;
  Q2Entity& e = body(s, o);
  o.grow_until = 0;
  o.spare = o.waiting = false;
  e.angles = {0, o.ideal_yaw, 0};
  e.hidden = false;
  e.box = true;
  o.pose.last = e.origin;
  o.on_ground = !kind(o).flies && on_floor(s, o);
  m.called++;
  sound(s, o.entity, kSpawnSound, 0);
  if (foe_alive(s, foe)) found(s, o, foe, false);
  return &o;
}

// ---- Power-ups: the widows' answer ----

void shield_up(Q2Server& s, Q2Monster& m) {
  if (m.shield <= 0) m.shield += 250 * skill(s);
}

void answer(Q2Server& s, Q2Monster& m) {
  const double now = s.level_time;
  int slot = -1;
  if (coop(s)) {
    for (const int which : {0, 1, 2})
      for (int i = 0; i < sh::kMaxClients && slot < 0; i++) {
        if (!hunted(s, i)) continue;
        const Q2Player& p = s.players[i];
        const double until = which == 0   ? p.invulnerable_until
                             : which == 1 ? p.quad_until
                                          : p.double_until;
        if (now < until) slot = i;
      }
    if (slot < 0) return;  // none found: nothing changes
  } else if (enemy_player(m)) {
    slot = m.enemy;
  } else {
    return;
  }
  const Q2Player& p = s.players[slot];
  const int sk = std::clamp(skill(s), 0, 3);
  const bool quad = now < p.quad_until, twice = now < p.double_until;
  int& mult = m.boss.multiplier;
  m.boss.quad_until = quad && sk >= 1 ? p.quad_until : 0;  // the shell of what it took up
  m.boss.double_until = !quad && twice && sk >= 2 ? p.double_until : 0;
  if (quad) {
    if (sk == 1) mult = 2;
    if (sk >= 2) mult = 4;
    if (sk == 3) shield_up(s, m);
  } else if (twice) {
    if (sk >= 2) mult = 2;
    if (sk == 3) shield_up(s, m);
  } else {
    mult = 1;
  }
  if (now < p.invulnerable_until) {
    if (sk == 1 || sk == 3) shield_up(s, m);
    if (sk >= 2) m.boss.invulnerable_until = p.invulnerable_until;
  }
}

// ---- The carrier ----

constexpr float kGunLead = 0.2f;

void carrier_guns(Q2Server& s, Q2Monster& m) {
  if (!foe_alive(s, m.enemy)) return;
  const Q2Entity& e = body(s, m);
  const bool low = m.boss.manual;
  for (const float side : {-1.0f, 1.0f}) {
    const sh::Vec3f from = at_body(e, 56, 32 * side, low ? -24.0f : -4.0f);
    const sh::Vec3f to = foe_eye(s, m.enemy) + foe_velocity(s, m.enemy) * (kGunLead * side);
    flash(s, m, from, unit(to - from), side < 0 ? (low ? 152 : 138) : (low ? 153 : 139));
    bullet(s, m, from, to, 6, 4, 900, 500);
  }
}

void carrier_grenade(Q2Server& s, Q2Monster& m) {
  if (!foe_alive(s, m.enemy)) return;
  const Q2Entity& e = body(s, m);
  const sh::ViewAxes ax = axes(e);
  const sh::Vec3f from = at_body(e, 40, 0, -30);
  const float dir = random01(s) < 0.5 ? -1.0f : 1.0f;
  const int n = static_cast<int>((s.level_time - m.boss.timer) / 0.4 + 0.001);
  float right = 0, up = 0;
  switch (n) {
    case 0:
      right = 0.15f * dir;
      up = 0.1f - 0.1f * dir;
      break;
    case 1:
    case 3:
      up = 0.1f;
      break;
    case 2:
      right = -0.15f * dir;
      up = 0.1f + 0.1f * dir;
      break;
    default:
      break;
  }
  sh::Vec3f d = unit(foe_at(s, m.enemy) - from) + ax.right * right + ax.up * up;
  sh::normalize(d);
  d.z = std::clamp(d.z, -0.5f, 0.15f);
  sh::normalize(d);
  flash(s, m, from, d, 53);
  fight_monster_launch(s, m.entity, SqShot::grenade, from, d, 50, 600, cause_of(m));
}

// Four rockets at `foe`: half the time at a player each led by its own time (750 a second),
// else fanned (500 a second), the outer two 15 low.
void carrier_rockets(Q2Server& s, Q2Monster& m, int foe) {
  if (!foe_alive(s, foe)) return;
  const Q2Entity& e = body(s, m);
  const sh::ViewAxes ax = axes(e);
  const bool predict = foe >= 0 && random01(s) < 0.5;
  constexpr float kLead[4] = {-0.3f, -0.15f, 0, 0.15f};
  constexpr float kFan[4] = {-0.4f, -0.025f, 0.025f, 0.4f};
  for (int i = 0; i < 4; i++) {
    const sh::Vec3f from = at_body(e, 56, -42.0f + 28.0f * float(i), -10);
    sh::Vec3f d;
    float speed = 500;
    if (predict) {
      d = unit(foe_at(s, foe) + foe_velocity(s, foe) * kLead[i] - from);
      speed = 750;
    } else {
      sh::Vec3f to = foe_eye(s, foe);
      if (i == 0 || i == 3) to.z -= 15;
      d = unit(to - from) + ax.right * kFan[i];
      sh::normalize(d);
    }
    flash(s, m, from, d, 191 + i);
    fight_monster_launch(s, m.entity, SqShot::rocket, from, d, 50, speed, cause_of(m));
  }
  m.boss.rockets_at = s.level_time;
}

// In co-op, at most every 2 s: a player behind it or under it, in sight, takes a volley.
void coop_check(Q2Server& s, Q2Monster& m) {
  if (!coop(s) || s.level_time + 0.001 < m.boss.coop_at + 2) return;
  m.boss.coop_at = s.level_time;
  const Q2Entity& e = body(s, m);
  std::array<int, sh::kMaxClients> found_at{};
  int n = 0;
  for (int i = 0; i < sh::kMaxClients; i++) {
    if (!hunted(s, i) || !reaches(s, m, i, kOpaque)) continue;
    const sh::Vec3f to = unit(foe_at(s, i) - e.origin);
    const bool behind = sh::dot(to, forward_of(e.angles.y)) < -0.3f;
    const bool under = to.z < -0.951f;  // within 18 degrees of straight down
    if (behind || under) found_at[size_t(n++)] = i;
  }
  if (n == 0) return;
  carrier_rockets(s, m, found_at[size_t(std::min(n - 1, static_cast<int>(random01(s) * n)))]);
}

bool rail_ready(const Q2Server& s, const Q2Monster& m) {
  return s.level_time + 0.001 >= m.boss.rail_at + 3;
}

void start_rail(Q2Server& s, Q2Monster& m, Move mv) {
  sound(s, m.entity, kRailSound);
  begin(m, mv);
}

// The carrier's choice of attack (q2 gz-monsters § 7.5's table).
void carrier_choose(Q2Server& s, Q2Monster& m) {
  const Q2Entity& e = body(s, m);
  const sh::Vec3f to = foe_at(s, m.enemy) - e.origin;
  const float dist = sh::length(to);
  const sh::Vec3f d = unit(to);
  const float facing = sh::dot(d, forward_of(e.angles.y));
  const bool front = facing > kInFront, behind = facing < -kInFront, below = d.z < -0.951f;
  const int spare = left(s, m);
  const double roll = random01(s);
  if (m.boss.blind) {
    begin(m, kLaunch);
    return;
  }
  if (!front && (behind || below)) {
    begin(m, kRockets);
    return;
  }
  if (!front) {
    if (roll < 0.1 || !rail_ready(s, m))
      begin(m, kGunsIn);
    else
      start_rail(s, m, kRail);
    return;
  }
  if (dist <= 125) {
    if (roll < 0.8 || !rail_ready(s, m))
      begin(m, kGunsIn);
    else
      start_rail(s, m, kRail);
    return;
  }
  if (dist < 600) {
    if (spare > 2) {
      if (roll <= 0.2)
        begin(m, kGunsIn);
      else if (roll <= 0.4)
        begin(m, kGrenadesIn);
      else if (roll <= 0.7 && rail_ready(s, m))
        start_rail(s, m, kRail);
      else
        begin(m, kLaunch);
    } else {
      if (roll > 0.3 && roll <= 0.65)
        begin(m, kGrenadesIn);
      else if (roll > 0.65 && rail_ready(s, m))
        start_rail(s, m, kRail);
      else
        begin(m, kGunsIn);
    }
    return;
  }
  if (spare > 2) {
    if (roll < 0.3) {
      begin(m, kGunsIn);
    } else if (roll < 0.65 && rail_ready(s, m)) {
      start_rail(s, m, kRail);
      m.boss.saved = foe_eye(s, m.enemy);  // far, with slots: its aim taken at once
    } else {
      begin(m, kLaunch);
    }
  } else if (roll < 0.45 || !rail_ready(s, m)) {
    begin(m, kGunsIn);
  } else {
    start_rail(s, m, kRail);
  }
}

// The machine guns again, or a launch, or their end.
void carrier_guns_again(Q2Server& s, Q2Monster& m) {
  coop_check(s, m);
  const Q2Entity& e = body(s, m);
  if (foe_alive(s, m.enemy) && in_front(e, foe_at(s, m.enemy)) && random01(s) < 0.5) {
    if (left(s, m) <= 2 || random01(s) < 0.7)
      begin(m, kGuns);
    else
      begin(m, kLaunch);
    return;
  }
  begin(m, kGunsOut);
}

// Whether the carrier attacks this frame (and begins it); false leaves the frame to its run.
bool carrier_attacks(Q2Server& s, Q2Monster& m) {
  coop_check(s, m);
  if (!foe_alive(s, m.enemy)) return false;
  const Q2Entity& e = body(s, m);
  if (!reaches(s, m, m.enemy, kOpaque)) {
    if (enemy_player(m) && left(s, m) > 2) {
      m.boss.blind = true;
      carrier_choose(s, m);
      return true;
    }
    return false;
  }
  m.boss.blind = false;
  const sh::Vec3f d = unit(foe_at(s, m.enemy) - e.origin);
  const float facing = sh::dot(d, forward_of(e.angles.y));
  const bool front = facing > kInFront, behind = facing < -kInFront, below = d.z < -0.951f;
  if (behind || (below && !front)) {
    if (s.level_time + 0.001 >= m.boss.rockets_at + 2) {
      carrier_choose(s, m);
      return true;
    }
    m.slide = random01(s) < 0.6;
    return false;
  }
  const Range r = range_to(e.origin, foe_at(s, m.enemy));
  const double chance = r == Range::melee ? 1.0 : m.hold ? 0.4 : r == Range::far ? 0.5 : 0.8;
  if (random01(s) < chance) {
    carrier_choose(s, m);
    return true;
  }
  m.slide = random01(s) < 0.6;
  return false;
}

// One frame of a carrier's move: its events; false when the frame holds (the launch's aim).
bool carrier_frame(Q2Server& s, Q2Monster& m, int mv, int i) {
  Q2Entity& e = body(s, m);
  Q2Boss& b = m.boss;
  switch (mv) {
    case kGunsIn:
      charge(s, m, 4);
      if (i == 7) begin(m, kGuns);
      return true;
    case kGuns:
      charge(s, m, i < 2 ? -2.0f : 0.0f);
      carrier_guns(s, m);
      if (i == 2) carrier_guns_again(s, m);
      return true;
    case kGunsOut:
    case kGrenadesOut:
      charge(s, m, 4);
      return true;
    case kGrenadesIn:
      charge(s, m, 4);
      if (i == 5) {
        b.timer = s.level_time + kStep;
        begin(m, kGrenades);
      }
      return true;
    case kGrenades:
      if (i == 0) {
        charge(s, m, -15);
        carrier_grenade(s, m);
      } else if (i < 3) {
        charge(s, m, 4);
      } else {
        coop_check(s, m);
        const bool more = foe_alive(s, m.enemy) && in_front(e, foe_at(s, m.enemy)) &&
                          s.level_time - b.timer < 1.3;
        begin(m, more ? kGrenades : kGrenadesOut);
      }
      return true;
    case kRockets:
      charge(s, m, 15);
      carrier_rockets(s, m, m.enemy);
      return true;
    case kRail:
      charge(s, m, i == 3 ? -20.0f : 2.0f);
      if (i == 1 && foe_alive(s, m.enemy)) b.saved = foe_eye(s, m.enemy);
      if (i == 3) {
        const sh::Vec3f from = at_body(e, 56, 0, -4);
        flash(s, m, from, unit(b.saved - from), 147);
        fight_monster_rail(s, m.entity, from, b.saved, 50, 100, cause_of(m));
        b.rail_at = s.level_time;
      }
      return true;
    case kLaunch: {
      if (i != 8) charge(s, m, i == 11 ? -10.0f : -2.0f);
      if (i <= 6 || (i >= 9 && i <= 17)) carrier_guns(s, m);
      if (i == 6) {
        b.manual = true;
        b.timer = s.level_time;
      }
      if (i == 7) {
        b.step = std::clamp(static_cast<int>((s.level_time - b.timer) / 0.5 + 0.001), 0, 2);
        if (foe_alive(s, m.enemy))
          m.ideal_yaw = yaw_to(foe_at(s, m.enemy) - e.origin) - 30.0f + 30.0f * float(b.step);
      }
      if (i == 8) {
        turn_by(e, m.ideal_yaw, 10);
        if (std::abs(wrap(e.angles.y - m.ideal_yaw)) > 0.1f) {
          b.timer += kStep;  // the clock waits while it turns
          return false;
        }
        b.brood[0] = left(s, m) > 0
                         ? grow_one(s, m, b.step == 1 ? kKamikaze : kFlyer, at_body(e, 105, 0, -58))
                         : -1;
      }
      if (i == 11) {
        if (Q2Monster* f = bring(s, m, b.brood[0], m.enemy)) {
          if (b.step != 1) {  // the outer two circle their enemy, each its own way
            f->slide = true;
            f->slide_left = b.step == 0;
          }
        }
        b.brood[0] = -1;
        if (s.level_time - b.timer < 1.1) {
          b.frame = 7;  // round for the next
          return false;
        }
        b.manual = false;
      }
      if (i == 17) {
        coop_check(s, m);
        carrier_guns_again(s, m);
      }
      return true;
    }
    default:
      return true;  // its pains: frames only
  }
}

void carrier_pain(Q2Server& s, Q2Monster& m, int damage) {
  if (s.level_time + 0.001 < m.pain_at + 5) return;
  m.pain_at = s.level_time;
  const char* say = damage < 10   ? "carrier/pain_sm.wav"
                    : damage < 30 ? "carrier/pain_md.wav"
                                  : "carrier/pain_lg.wav";
  sound(s, m.entity, say, 0);
  if (damage < 10 || skill(s) == 3) return;
  Move mv = kNone;
  if (damage < 30) {
    if (random01(s) < 0.5) mv = kCarrierFlinch;
  } else {
    mv = kCarrierPain;
  }
  if (mv == kNone) return;
  if (Q2Monster* f = m.boss.brood[0] >= 0 ? &s.monsters[size_t(m.boss.brood[0])] : nullptr)
    f->grow_until = 0;  // a launch cut short
  m.boss.brood[0] = -1;
  m.boss.manual = false;
  begin(m, mv);
}

}  // namespace detail::q2_gz_bosses

}  // namespace shooters_edge::server::monster_ai
