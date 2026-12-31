// Ground Zero's black widow, both stages (q2_gz_bosses.cpp says what each does): the blaster
// turret, rails, kicks, stalkers, her charge and pains; the second stage's heat beam, disruptor,
// tongue and sweep of beams.
//
// ge:summary Ground Zero's black widow: the blaster, rails, stalkers; the second stage's beams
// ge:keywords q2 ground-zero rogue boss black-widow widow widow2 stalker heat-beam tracker tongue
// ge:skill shooter
// ge:test tests/shooters_edge_q2_gz_bosses_test.cpp
#include "shooters_edge/games/q2/server/q2_gz_bosses_internal.hpp"

namespace shooters_edge::server::monster_ai {

using namespace detail::q2_gz_bosses;

namespace detail::q2_gz_bosses {

// ---- The black widow ----

int widow_damage(const Q2Monster& m, int base) { return base * m.boss.multiplier; }

sh::Vec3f widow_muzzle(const Q2Entity& e) { return at_body(e, 40, 0, 98); }

void widow_bolt(Q2Server& s, Q2Monster& m, sh::Vec3f from, sh::Vec3f d, int value) {
  flash(s, m, from, d, value);
  fight_monster_launch(s, m.entity, SqShot::bolt, from, d, widow_damage(m, 10), 1000, cause_of(m));
}

// The blaster's frame for a bearing (degrees right): 1 is 100 right, 11 straight ahead, 18 70 left.
int blaster_frame(float right) {
  const int k = 1 + static_cast<int>(std::floor((100.0f - right) / 10.0f + 0.5f));
  return std::clamp(k, 1, 18);
}
float blaster_angle(int k) { return k == 0 ? 0.0f : 100.0f - 10.0f * float(k - 1); }
int blaster_flash(int k) { return k == 0 || k == 11 ? 175 : k < 11 ? 164 + k : 175 + (k - 11); }

void blaster_fire(Q2Server& s, Q2Monster& m, int k) {
  if (!foe_alive(s, m.enemy)) return;
  const Q2Entity& e = body(s, m);
  const sh::Vec3f from = widow_muzzle(e);
  const sh::Vec3f eye_at = foe_eye(s, m.enemy);
  const float t = sh::length(eye_at - from) / 1000.0f + crandom(s) * 0.05f;
  sh::Vec3f a = angles_of(eye_at + foe_velocity(s, m.enemy) * t - from);
  const float frame_yaw = e.angles.y - blaster_angle(k);
  a.y = frame_yaw + std::clamp(wrap(a.y - frame_yaw), -15.0f, 15.0f);
  widow_bolt(s, m, from, sh::angle_vectors(a).forward, blaster_flash(k));
}

// Two stalkers grow at her sides (`side` out, `up` above, 30 forward), when slots allow.
void widow_grow(Q2Server& s, Q2Monster& m, float side, float up) {
  const Q2Entity& e = body(s, m);
  for (int i = 0; i < 2; i++) {
    m.boss.brood[i] = -1;
    if (left(s, m) - i < 1) continue;
    const sh::Vec3f p = at_body(e, 30, i == 0 ? side : -side, up);
    m.boss.brood[i] = grow_one(s, m, kStalker, p);
  }
}

// The grown stalkers come out; in co-op each of the second stage's hunts a player at random,
// another than hers when it can.
void widow_bring(Q2Server& s, Q2Monster& m, bool pick) {
  for (int& i : m.boss.brood) {
    int foe = m.enemy;
    if (pick && coop(s)) {
      for (int tries = 0; tries < 2; tries++) {
        const int slot =
            std::min(sh::kMaxClients - 1, static_cast<int>(random01(s) * sh::kMaxClients));
        if (!hunted(s, slot)) continue;
        foe = slot;
        if (slot != m.enemy) break;
      }
      if (!foe_alive(s, foe)) foe = m.enemy;
    }
    bring(s, m, i, foe);
    i = -1;
  }
}

bool blaster_ready(const Q2Server& s, const Q2Monster& m) {
  return s.level_time + 0.001 >= m.boss.blaster_end + 2;
}

// Where in her run she stands: the run's frame (0 to 12), -1 when not running.
int run_frame(const Q2Monster& m) {
  if (m.pose.act != gc::SqMonsterPose::Act::run && m.pose.act != gc::SqMonsterPose::Act::walk)
    return -1;
  if (m.pose.span.first != 11) return -1;
  return m.pose.frame - 11;
}

void widow_choose(Q2Server& s, Q2Monster& m, int run) {
  const Q2Entity& e = body(s, m);
  const float dist = sh::length(foe_at(s, m.enemy) - e.origin);
  const bool two = left(s, m) >= 2;
  Q2Boss& b = m.boss;
  const bool angered = b.angered;
  b.angered = false;
  if ((b.blind || b.bias) && two) {
    begin(m, kSpawn);
    return;
  }
  if (dist > 300 && !angered && !b.bias && random01(s) < 0.5) {
    begin(m, kCharge);
    return;
  }
  const bool blaster_frames = run >= 8 && run <= 11;
  const bool rail_frames = run == 12 || (run >= 0 && run <= 2);
  if (blaster_frames) {
    if (two)
      begin(m, kSpawn);
    else if (blaster_ready(s, m))
      begin(m, kBlasterIn);
    return;
  }
  if (rail_frames) {
    if (rail_ready(s, m)) begin(m, kRailIn);
    return;
  }
  const double roll = random01(s);
  if (two) {
    if (roll <= 0.4 && blaster_ready(s, m))
      begin(m, kBlasterIn);
    else if (roll <= 0.7 && rail_ready(s, m))
      begin(m, kRailIn);
    else
      begin(m, kSpawn);
    return;
  }
  if (rail_ready(s, m) && (roll <= 0.5 || s.level_time - b.blaster_end < 2))
    begin(m, kRailIn);
  else
    begin(m, kBlasterIn);
}

// The bias toward a spawn and the blind rule both stages share; true when the check ends here
// (`go` whether she attacks).
bool widow_first(Q2Server& s, Q2Monster& m, bool& go) {
  answer(s, m);
  const Q2Entity& e = body(s, m);
  Q2Boss& b = m.boss;
  b.bias = left(s, m) >= 2 && sh::length(foe_at(s, m.enemy) - e.origin) > 150 && random01(s) < 0.8;
  if (b.bias) {
    go = true;
    return true;
  }
  if (!reaches(s, m, m.enemy, kOpaque)) {
    b.blind = enemy_player(m) && left(s, m) >= 2;
    go = b.blind;
    return true;
  }
  b.blind = false;
  return false;
}

bool widow_attacks(Q2Server& s, Q2Monster& m) {
  if (!foe_alive(s, m.enemy)) return false;
  const int run = run_frame(m);
  if (run >= 3 && run <= 7) return false;  // her stride's middle: no check
  if (run == 11) return false;
  answer(s, m);
  bool go = false;
  if (widow_first(s, m, go)) {
    if (go) widow_choose(s, m, run);
    return go;
  }
  const Q2Entity& e = body(s, m);
  const float dist = sh::length(foe_at(s, m.enemy) - e.origin);
  if (dist <= 100) {
    if (skill(s) == 0 && random01(s) < 0.75) return false;
    begin(m, kKick);
    return true;
  }
  const Range r = range_to(e.origin, foe_at(s, m.enemy));
  const double chance = m.hold              ? 0.4
                        : r == Range::melee ? 0.8
                        : r == Range::near  ? 0.7
                        : r == Range::mid   ? 0.6
                                            : 0.5;
  if (random01(s) >= chance) return false;
  widow_choose(s, m, run);
  return m.boss.move != kNone;
}

constexpr float kChargeSteps[8] = {13, 11.72f, 18.04f, 14.58f, 13, 12.12f, 19.63f, 11.37f};
constexpr float kSpawnYaw[8] = {-26, -20, -10, 0, 6.5f, 13, 27, 41};  // left positive

bool widow_frame(Q2Server& s, Q2Monster& m, int mv, int i) {
  Q2Entity& e = body(s, m);
  Q2Boss& b = m.boss;
  switch (mv) {
    case kBlasterIn:
      b.manual = true;
      if (i == 2) {
        b.blaster_end = s.level_time + 1 + random01(s) * 2;
        b.step = 0;
        begin(m, kBlaster);
      }
      return true;
    case kBlaster: {
      blaster_fire(s, m, b.step);
      const float right = foe_alive(s, m.enemy) ? bearing_right(s, m) : 0.0f;
      if (s.level_time + 0.001 >= b.blaster_end) {
        b.manual = false;
        begin(m, kBlasterOut);
      } else if (right >= 105) {
        b.manual = false;
        begin(m, kBlasterOutRight);
      } else if (right <= -75) {
        b.manual = false;
        begin(m, kBlasterOutLeft);
      } else {
        b.step = blaster_frame(right);
        b.frame = b.step;
        return false;
      }
      return true;
    }
    case kBlasterOutRight: {
      constexpr float kSteps[5] = {-2, -10, -2, 0, 0};
      step(s, m, forward_of(e.angles.y) * kSteps[i]);
      return true;
    }
    case kBlasterOutLeft: {
      constexpr float kSteps[5] = {0, 14, -2, 10, 10};
      step(s, m, forward_of(e.angles.y) * kSteps[i]);
      return true;
    }
    case kRailIn:
      if (i == 0) b.manual = true;
      if (i == 3) {
        const float right = foe_alive(s, m.enemy) ? bearing_right(s, m) : 0.0f;
        sound(s, m.entity, kRailSound);
        begin(m, right < -15 ? kRailLeft : right > 15 ? kRailRight : kRailAhead);
      }
      return true;
    case kRailAhead:
    case kRailRight:
    case kRailLeft:
      if (i == 2 && foe_alive(s, m.enemy)) b.saved = foe_eye(s, m.enemy);
      if (i == 3) {
        step(s, m, forward_of(e.angles.y) * -10.0f);
        const sh::Vec3f from = widow_muzzle(e);
        flash(s, m, from, unit(b.saved - from),
              mv == kRailAhead  ? 150
              : mv == kRailLeft ? 154
                                : 155);
        fight_monster_rail(s, m.entity, from, b.saved, widow_damage(m, 50), 100, cause_of(m));
        b.rail_at = s.level_time;
      }
      if (i == 8) b.manual = false;
      return true;
    case kCharge: {
      if (i == 0 || i == 4) sound(s, m.entity, "widow/bwstep2.wav");
      const sh::Vec3f before = e.origin;
      charge(s, m, kChargeSteps[i]);
      if (foe_alive(s, m.enemy)) {
        const sh::Vec3f from = at_body(e, 40, 0, 98);
        widow_bolt(s, m, from, unit(foe_eye(s, m.enemy) - from), 183 + i);
      }
      if (sh::length(e.origin - before) < 1) {  // blocked: angered, and a check at once
        b.angered = true;
        begin(m, kNone);
        widow_attacks(s, m);
        return b.move == kNone;
      }
      return true;
    }
    case kSpawn:
      if (i == 3) b.manual = true;
      if (i >= 5 && i <= 12 && foe_alive(s, m.enemy)) {
        const sh::Vec3f from = widow_muzzle(e);
        sh::Vec3f a = angles_of(foe_eye(s, m.enemy) - from);
        a.y = e.angles.y + kSpawnYaw[i - 5];
        widow_bolt(s, m, from, sh::angle_vectors(a).forward, 157 + (i - 5));
      }
      if (i == 6) widow_grow(s, m, 100, 16);
      if (i == 9) widow_bring(s, m, false);
      if (i == 17) b.manual = false;
      return true;
    case kKick:
      if (i == 3) hit(s, m, 100, 50, 55, 500);
      return true;
    default:
      return true;  // the plain blaster's end, her pains: frames only
  }
}

// A pain of either stage: by the blow, 5 s apart, none at skill 3; `second` the second stage's.
void widow_pain(Q2Server& s, Q2Monster& m, int damage, bool second) {
  if (s.level_time + 0.001 < m.pain_at + 5) return;
  m.pain_at = s.level_time;
  const char* say[3] = {"widow/bw1pain1.wav", "widow/bw1pain2.wav", "widow/bw1pain3.wav"};
  const char* say2[3] = {"widow/bw2pain1.wav", "widow/bw2pain2.wav", "widow/bw2pain3.wav"};
  const int band = damage < 15 ? 0 : damage < 75 ? 1 : 2;
  sound(s, m.entity, second ? say2[band] : say[band], 0);
  if (band == 0 || skill(s) == 3) return;
  const double chance = band == 1 ? 0.6 - 0.2 * skill(s) : 0.75 - 0.1 * skill(s);
  if (random01(s) >= chance) return;
  for (int& i : m.boss.brood) {  // a spawn cut short: its grows go back
    if (i >= 0) s.monsters[size_t(i)].grow_until = 0;
    i = -1;
  }
  m.boss.manual = false;
  if (m.boss.move == kBlaster) m.boss.blaster_end = s.level_time;
  begin(m, second ? kWidow2Pain : band == 1 ? kWidowFlinch : kWidowPain);
}

// ---- The second stage ----

sh::Vec3f widow2_muzzle(const Q2Entity& e) { return at_body(e, 60, 0, 90); }

void heat_beam(Q2Server& s, Q2Monster& m, sh::Vec3f at, int value) {
  const Q2Entity& e = body(s, m);
  const sh::Vec3f from = widow2_muzzle(e);
  const sh::Vec3f d = unit(at - from);
  const Line l = fight_line(s, from, from + d * 8192.0f, 0, m.entity);
  if (l.player >= 0) {
    fight_hurt(s, l.player, -1, d, 10, 50, cause_of(m), 4);
  } else if (l.mover >= 0 && monster_index(s, l.mover) >= 0) {
    monster_damage(s, l.mover, foe_of_entity(m.entity), 10, d, false, &l.end);
  } else if (l.fraction < 1 && !l.sky) {
    fight_effect(s, "te_heatbeam_steam", l.end, l.normal);
  }
  flash(s, m, from, d, value);
  fight_monster_line(s, "te_monster_heatbeam", m.entity, from, l.end);
}

// Where the beam aims: her enemy's place a beam frame ago, at his eye less 10.
sh::Vec3f beam_mark(const Q2Server& s, const Q2Monster& m) {
  float height = 22;
  if (enemy_player(m)) height = s.players[m.enemy].view_height;
  return m.boss.beam_last + sh::Vec3f{0, 0, height - 10};
}

void disruptor(Q2Server& s, Q2Monster& m) {
  if (!foe_alive(s, m.enemy)) return;
  const Q2Entity& e = body(s, m);
  const sh::Vec3f from = widow2_muzzle(e);
  const bool homing = sh::length(foe_at(s, m.enemy) - m.boss.saved) <= 30;
  sh::Vec3f d;
  float speed;
  if (homing) {
    d = unit(m.boss.saved - from);
    speed = 500;
  } else {
    const sh::Vec3f eye_at = foe_eye(s, m.enemy);
    d = unit(eye_at + foe_velocity(s, m.enemy) * (sh::length(eye_at - from) / 1200.0f) - from);
    speed = 1200;
  }
  flash(s, m, from, d, 148);
  sound(s, m.entity, "weapons/disrupt.wav");
  fight_monster_launch(s, m.entity, SqShot::tracker, from, d, 20, speed, cause_of(m));
  if (!homing) return;
  for (Q2Missile& t : s.missiles) {  // the one just fired follows him
    if (!t.live || t.from != m.entity || t.kind != SqShot::tracker || t.prey != -1 ||
        t.stage != 0 || sh::length(t.origin - from) > 0.01f)
      continue;
    t.prey = m.enemy;
    t.dies_at = 1e18;
  }
}

sh::Vec3f tongue_start(const Q2Entity& e) { return at_body(e, 17, 0, 69); }

// Whether her tongue reaches point `p`: within 256, at most 30 degrees off level.
bool tongue_reaches(const Q2Entity& e, sh::Vec3f p) {
  const sh::Vec3f d = p - tongue_start(e);
  const float flat = sh::length(sh::Vec3f{d.x, d.y, 0});
  return sh::length(d) <= 256 && std::abs(d.z) <= 0.57735f * flat;
}

bool tongue_reaches_foe(const Q2Server& s, const Q2Monster& m) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  const sh::Vec3f at = foe_at(s, m.enemy);
  sh::Vec3f lo, hi;
  foe_box(s, m.enemy, lo, hi);
  return tongue_reaches(e, at) || tongue_reaches(e, at + sh::Vec3f{0, 0, hi.z - 8}) ||
         tongue_reaches(e, at + sh::Vec3f{0, 0, lo.z + 8});
}

// Her enemy pulled toward her: a player 1000 a second her way, a monster along her facing.
void pull(Q2Server& s, Q2Monster& m) {
  if (!foe_alive(s, m.enemy) || !tongue_reaches_foe(s, m)) return;
  const Q2Entity& e = body(s, m);
  if (enemy_player(m)) {
    fight_kick(s, m.enemy, unit(e.origin - foe_at(s, m.enemy)) * 1000.0f);
    return;
  }
  if (const Q2Monster* o = foe_monster(s, m.enemy)) {
    Q2Monster& prey = s.monsters[size_t(o - s.monsters.data())];
    Q2Entity& pe = body(s, prey);
    pe.angles.y = prey.ideal_yaw = yaw_to(e.origin - pe.origin);
    if (prey.on_ground) pe.origin.z += 1;
    prey.velocity = forward_of(e.angles.y) * 1000.0f;
    prey.on_ground = false;
  }
}

constexpr float kSweep2Yaw = 40;  // the sweep's first beam, left; 8 a beam to 40 right

void widow2_choose(Q2Server& s, Q2Monster& m) {
  const Q2Entity& e = body(s, m);
  const float dist = sh::length(foe_at(s, m.enemy) - e.origin);
  const bool two = left(s, m) >= 2;
  const Q2Boss& b = m.boss;
  if ((b.blind || b.bias) && two) {
    begin(m, kSpawn2);
    return;
  }
  const double roll = random01(s);
  if (dist < 600) {
    if (two)
      begin(m, roll <= 0.4 ? kBeamIn : roll <= 0.7 ? kDisruptor : kSpawn2);
    else
      begin(m, roll <= 0.5 ? kBeamIn : kDisruptor);
    return;
  }
  if (two)
    begin(m, roll < 0.3 ? kBeamIn : roll < 0.65 ? kSpawn2 : kDisruptor);
  else
    begin(m, roll < 0.45 ? kBeamIn : kDisruptor);
}

bool widow2_attacks(Q2Server& s, Q2Monster& m) {
  if (!foe_alive(s, m.enemy)) return false;
  bool go = false;
  if (widow_first(s, m, go)) {
    if (go) widow2_choose(s, m);
    return go;
  }
  const Q2Entity& e = body(s, m);
  const float dist = sh::length(foe_at(s, m.enemy) - e.origin);
  if (s.level_time + 0.001 >= m.boss.tongue_at && dist < 300 && tongue_reaches_foe(s, m) &&
      !(skill(s) == 0 && random01(s) < 0.75)) {
    begin(m, kTongue);
    return true;
  }
  const Range r = range_to(e.origin, foe_at(s, m.enemy));
  const double chance = m.hold ? 0.4 : r == Range::melee ? 0.0 : r == Range::far ? 0.5 : 0.8;
  if (random01(s) >= chance) return false;
  widow2_choose(s, m);
  return true;
}

// The beam again, or stalkers, or its end.
void beam_again(Q2Server& s, Q2Monster& m) {
  m.boss.manual = false;
  const Q2Entity& e = body(s, m);
  if (foe_alive(s, m.enemy) && in_front(e, foe_at(s, m.enemy)) && random01(s) < 0.5) {
    if (left(s, m) < 2 || random01(s) < 0.7) {
      m.boss.beam_last = foe_at(s, m.enemy);
      begin(m, kBeam);
    } else {
      begin(m, kSpawn2);
    }
    return;
  }
  begin(m, kBeamOut);
}

bool widow2_frame(Q2Server& s, Q2Monster& m, int mv, int i) {
  Q2Entity& e = body(s, m);
  Q2Boss& b = m.boss;
  switch (mv) {
    case kBeamIn:
      charge(s, m, 4);
      if (i == 3) {
        if (foe_alive(s, m.enemy)) b.beam_last = foe_at(s, m.enemy);
        begin(m, kBeam);
      }
      return true;
    case kBeam:
      if (i < 4 && foe_alive(s, m.enemy)) {
        heat_beam(s, m, beam_mark(s, m), 195 + i);
        b.beam_last = foe_at(s, m.enemy);
      }
      if (i == 4) beam_again(s, m);
      return true;
    case kBeamOut:
      charge(s, m, 4);
      return true;
    case kDisruptor:
      charge(s, m, i == 3 ? -20.0f : 2.0f);
      if (i == 2 && foe_alive(s, m.enemy)) b.saved = foe_eye(s, m.enemy);
      if (i == 3) disruptor(s, m);
      if (i == 6 && random01(s) < 0.25 + 0.15 * skill(s)) begin(m, kDisruptor);
      return true;
    case kSpawn2:
      if (i == 2) b.manual = true;
      if (i >= 3 && i <= 13 && foe_alive(s, m.enemy)) {
        const sh::Vec3f from = widow2_muzzle(e);
        sh::Vec3f a = angles_of(foe_eye(s, m.enemy) - from);
        a.y = e.angles.y + kSweep2Yaw - 8.0f * float(i - 3);
        heat_beam(s, m, from + sh::angle_vectors(a).forward * 512.0f, 200 + (i - 3));
      }
      if (i == 9) widow_grow(s, m, 135, 0);
      if (i == 13) widow_bring(s, m, true);
      if (i == 17) beam_again(s, m);
      return true;
    case kTongue:
      if (!foe_alive(s, m.enemy)) return true;
      if (i <= 2) {
        if (!tongue_reaches_foe(s, m)) return true;
        const Line l = fight_line(s, tongue_start(e), foe_at(s, m.enemy), 0, m.entity);
        const bool on_him = enemy_player(m) ? l.player == m.enemy : l.mover == foe_entity(m.enemy);
        if (!on_him) return true;
        sound(s, m.entity, "brain/brnatck3.wav");
        fight_monster_line(s, "te_parasite_attack", m.entity, tongue_start(e), foe_at(s, m.enemy));
        hurt_foe(s, m, 2, {});
      } else if (i <= 5) {
        pull(s, m);
      } else if (i == 6) {
        pull(s, m);
        hit(s, m, 150, 20, 25, 500);
      } else {
        b.tongue_at = s.level_time + 3;
      }
      return true;
    default:
      return true;  // her pain: frames only
  }
}

}  // namespace detail::q2_gz_bosses

}  // namespace shooters_edge::server::monster_ai
