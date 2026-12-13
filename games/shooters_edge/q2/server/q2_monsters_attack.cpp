// Quake II's monsters, their fight and their way (q2_monsters.hpp states the rules): attacks
// begun, carried on and chosen, Quake's monsters' choice, dodging and ducking, corners, dying
// shots, voices, and the chase along the player's trail.
//
// ge:summary Quake II's monsters: attacks chosen and run, dodging, ducking, voices, the chase
// ge:keywords q2 monsters attack-chance choose-attack dodge duck pursue player-trail idle-voice
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#include "shooters_edge/q2/server/q2_monsters_internal.hpp"

namespace shooters_edge::server {

using namespace monster_ai;

namespace monster_ai {

// Whole frames in `seconds` (the timings are whole tenths; the hundredth absorbs float error).
int frames(float seconds) { return std::max(1, static_cast<int>(seconds * 10 + 0.01f)); }

// Starts attack `i` (0 and 1 the blows, 2.. the ranged ones): its shots on the next frames.
void begin_attack(Q2Server& s, Q2Monster& m, int i) {
  const Attack& a = attack_at(m, i);
  m.attack = i;
  m.pose.cue_attack = i;
  m.slide = false;  // an attack ends a flier's slide
  m.blind = false;  // a blind shot is marked by its chooser
  m.burst_frame = 0;
  m.loops = 0;
  m.aimed = false;
  m.struck = false;
  if (a.cry != nullptr) sound(s, m.entity, a.cry);
  m.fire_at = s.level_time + double(a.windup);
  gz_base_begin(s, m, a);  // Ground Zero's strafing burst
  double hold = 0.1;
  if (a.every > 0)
    hold = double(frames(a.loop) - 1) * kStep + 0.1;
  else if (a.fire == Fire::burst || (a.fire == Fire::laser && a.burst_max > 0))
    hold = a.burst_min + random01(s) * double(a.burst_max - a.burst_min);
  else if (a.fire == Fire::rockets)
    hold = 0.2 * (a.count - 1) + 0.1;
  else if (a.fire == Fire::drain)
    hold = 1;
  m.burst_until = m.fire_at + hold;
  m.busy_until = m.burst_until + double(a.recover);
  if (a.fire == Fire::leap) m.busy_until = m.fire_at + 3;  // until it lands
  if (a.fire == Fire::rail && a.remember >= a.windup) {    // the aim taken now
    m.aim_at = mark(s, m, 0);
    m.aimed = true;
  }
}

// Whether the attack in hand goes on for another loop.
bool goes_on(Q2Server& s, Q2Monster& m, const Attack& a) {
  if (a.again <= 0 || (a.again_max > 0 && m.loops >= a.again_max)) return false;  // no traces
  gc::q2_mind::Loop l;
  l.loops = m.loops;
  l.skill = skill(s);
  l.foe_alive = foe_alive(s, m.enemy);
  if (l.foe_alive) {
    l.blow = m.attack < 2;
    l.range = range_to(body(s, m).origin, foe_at(s, m.enemy));
    l.mutant = kind(m).test == Test::mutant;
    l.clear = !l.blow && l.skill >= a.again_skill && reaches(s, m, m.enemy, kOpaque);
    l.extra = gz_base_again(s, m);
  }
  return gc::q2_mind::goes_on(a, l, [&] { return random01(s); });
}

// The attack in progress, this frame.
void attacking(Q2Server& s, Q2Monster& m) {
  const Attack& a = attack_of(m);
  if (a.fire == Fire::rail && !m.aimed && foe_alive(s, m.enemy) &&
      s.level_time + 0.001 >= m.fire_at - double(a.remember)) {
    m.aim_at = mark(s, m, 0);
    m.aimed = true;
  }
  if (s.level_time + 0.001 < m.fire_at || s.level_time > m.burst_until + 0.001) return;
  if (a.every > 0) {
    const bool later = m.loops > 0;
    const int every = frames(later && a.again_every > 0 ? a.again_every : a.every);
    const int n = m.burst_frame;
    if (n % every == 0 && (a.shots == 0 || n / every < a.shots)) shoot(s, m, a, n / every);
    m.burst_frame++;
    if (s.level_time + kStep > m.burst_until + 0.001 && goes_on(s, m, a)) {
      m.loops++;
      const int more = frames(a.again_loop > 0 ? a.again_loop : a.loop);
      m.burst_frame = 0;
      m.fire_at = m.burst_until + kStep;
      m.burst_until += double(more) * kStep;
      m.busy_until = m.burst_until + double(a.recover);
    }
  } else {
    const bool every_frame =
        a.fire == Fire::burst || a.fire == Fire::drain || a.fire == Fire::laser;
    const bool volley = a.fire == Fire::rockets && m.burst_frame % 2 == 0;
    if (m.burst_frame == 0 || every_frame || volley) shoot(s, m, a, m.burst_frame);
    m.burst_frame++;
  }
  // A blow that landed and is followed by another (the brain's grab, then its claws).
  if (m.attack < 2 && a.follow >= 0 && m.struck && skill(s) >= 1 &&
      s.level_time + kStep > m.burst_until + 0.001)
    begin_attack(s, m, a.follow);
}

int ranged_count(const Kind& k) { return gc::q2_mind::ranged_count(k); }

// The ranged attack chosen by weight (the first one nearer than the kind's `close`).
int pick_ranged(Q2Server& s, const Q2Monster& m, float dist) {
  return gc::q2_mind::pick_ranged(kind(m), dist, [&] { return random01(s); });
}

// The mutant's leap test: the heights overlap and he is 100 or more away (then one time in ten).
bool leap_test(Q2Server& s, const Q2Monster& m) {
  const Q2Entity& e = body(s, m);
  const sh::Vec3f at = foe_at(s, m.enemy);
  sh::Vec3f lo, hi;
  foe_box(s, m.enemy, lo, hi);
  const sh::Vec3f d{at.x - e.origin.x, at.y - e.origin.y, 0};
  return gc::q2_mind::leap_test(e.origin.z + e.mins.z, e.origin.z + e.maxs.z, at.z + lo.z,
                                hi.z - lo.z, sh::length(d), [&] { return random01(s); });
}

// The attack chosen this frame, if any (q2-monsters.md § Choosing to attack;
// q2-monsters-full.md for the kinds with their own test).
#if SE_BUILT_Q1
// One of Quake's choosing (q1_monster_mind.hpp), facing him: its own test, else the usual one, by
// Quake's ranges and chances; a blow, a leap (its ranged slot) or a shot. A blow is begun only
// where this world's blow lands (within 80, origin to origin): short of that it runs on at him, as
// Quake's close in while they strike; the death knight's charge is that run.
void quake_choose(Q2Server& s, Q2Monster& m) {
  const Q2Entity& e = body(s, m);
  const Kind& k = kind(m);
  const sh::Vec3f at = foe_at(s, m.enemy);
  const float dist = sh::length(at - e.origin);
  const float rise = std::abs(at.z - e.origin.z);
  const bool ready = !(s.level_time + 0.001 < m.attack_finished);
  const q1_mind::Range r = q1_mind::range_of(sh::length(foe_eye(s, m.enemy) - eye(e, k)));
  const auto roll = [&] { return static_cast<float>(random01(s)); };
  const auto blow = [&](int i) {
    if (dist < gc::q2_mind::kMelee) begin_attack(s, m, i);
  };
  switch (q1_mind::test_of(k.classname)) {
    case q1_mind::Test::hound:
    case q1_mind::Test::fiend: {
      if (r == q1_mind::Range::melee) {
        blow(0);
        return;
      }
      const q1_mind::Leap& l = q1_mind::test_of(k.classname) == q1_mind::Test::hound
                                   ? q1_mind::kHoundLeap
                                   : q1_mind::kFiendLeap;
      if (!q1_mind::leaps(l, rise, dist) || !ready) return;
      m.attack_finished = s.level_time + l.refire;
      begin_attack(s, m, 2);
      return;
    }
    case q1_mind::Test::knight:
      if (dist <= q1_mind::kKnightReach) blow(0);
      return;
    case q1_mind::Test::death_knight:
      if (dist <= q1_mind::kKnightReach) {
        blow(0);
        return;
      }
      if (!ready) return;
      if (dist <= q1_mind::kChargeReach && rise <= q1_mind::kChargeRise) {  // the charge: at him
        m.attack_finished = s.level_time + q1_mind::kChargeRefire;
        return;
      }
      break;
    case q1_mind::Test::spawn:
      if (r <= q1_mind::Range::near) begin_attack(s, m, 2);
      return;
    case q1_mind::Test::scrag: {  // straight or sliding, and its own chances
      if (!ready) return;
      const q1_mind::ScragTurn t = q1_mind::scrag_check(r, true, roll);
      if (t.mode != q1_mind::Mode::keep) m.slide = t.mode == q1_mind::Mode::slide;
      if (!t.attack) return;
      const bool sliding = m.slide;
      begin_attack(s, m, pick_ranged(s, m, dist));
      m.slide = sliding;  // its mode is set again when the spit ends
      m.spat = true;
      return;
    }
    case q1_mind::Test::usual:
      break;
  }
  q1_mind::Shot shot;
  shot.range = r;
  shot.has_melee = k.melee[0].fire != Fire::none;
  shot.has_missile = k.missile[0].fire != Fire::none;
  shot.ready = ready;
  const q1_mind::Act act = q1_mind::check_attack(shot, roll);
  if (act == q1_mind::Act::melee) {
    if (dist < gc::q2_mind::kMelee) begin_attack(s, m, gc::q2_mind::pick_blow(k, roll));
  } else if (act == q1_mind::Act::missile) {
    m.attack_finished = s.level_time + q1_mind::kRefire * roll();
    begin_attack(s, m, pick_ranged(s, m, dist));
  }
}
#endif  // SE_BUILT_Q1

void choose(Q2Server& s, Q2Monster& m) {
  if (s.level_time + 0.001 < m.busy_until) return;
  Q2Entity& e = body(s, m);
  const Kind& k = kind(m);
#if SE_BUILT_Q1
  if (m.spat &&
      m.enemy !=
          -1) {  // a Quake scrag's spit just ended: its flat wait, and slide if he is near and seen
    m.spat = false;
    const q1_mind::Range r = q1_mind::range_of(sh::length(foe_eye(s, m.enemy) - eye(e, k)));
    const bool seen = reaches(s, m, m.enemy, kShotMask);
    m.slide = q1_mind::scrag_after_spit(r, seen) == q1_mind::Mode::slide;
    m.attack_finished = s.level_time + (skill(s) >= 3 ? 0.0 : double(q1_mind::kScragWait));
  }
#endif
  const bool boss = k.test == Test::hover || k.test == Test::rider;
  if (!reaches(s, m, m.enemy, boss ? kShotMask & ~sh::kSqWindow : kShotMask)) {
    if (gz_blind_fire(s, m)) {  // Ground Zero's: at where he was last seen
      turn(e, k, yaw_to(m.blind_at - e.origin));
      begin_attack(s, m, pick_ranged(s, m, sh::length(m.blind_at - e.origin)));
      m.blind = true;
    }
    return;
  }
  const sh::Vec3f at = foe_at(s, m.enemy);
  // It turns to him first: an attack only within 45 degrees of facing him.
  const float want = yaw_to(at - e.origin);
  if (!gc::q2_mind::faces(e.angles.y, want)) {
    turn(e, k, want);
    return;
  }
#if SE_BUILT_Q1
  if (q1_mind::runs(k.model)) {  // one of Quake's: Quake's choice
    quake_choose(s, m);
    return;
  }
#endif
  const float dist = sh::length(at - e.origin);
  const Range r = range_to(e.origin, at);
  const bool has_missile = k.missile[0].fire != Fire::none;
  const bool has_melee = k.melee[0].fire != Fire::none;
  if (k.test == Test::gekk) {
    reckoning_choose(s, m, r == Range::melee, dist);
    return;
  }
  if (k.test == Test::mutant) {
    if (r == Range::melee)
      begin_attack(s, m, 0);
    else if (leap_test(s, m))
      begin_attack(s, m, 2);
    return;
  }
  if (r == Range::melee) {
    const auto roll = [&] { return random01(s); };
    if (gc::q2_mind::blow_skipped(k.test, skill(s), roll)) return;
    if (has_melee) {
      begin_attack(s, m, gc::q2_mind::pick_blow(k, roll));
      return;
    }
    if (has_missile) {  // no blow: the ranged attack, always
      const int i = gz_base_pick(s, m, pick_ranged(s, m, dist), r);
      if (i >= 0 && dist >= attack_at(m, i).closest) begin_attack(s, m, i);
      return;
    }
  }
  if (!has_missile || r == Range::far || s.level_time + 0.001 < m.attack_finished) return;
  double chance = gc::q2_mind::attack_chance(k.test, m.hold, r, skill(s));
  if (gz_anger_point(s, m)) chance = 1;  // an anger's point target: at every chance
  if (random01(s) >= chance) {
    // A flier that did not fire slides sideways three times in ten, each such frame afresh
    // (Ground Zero's: walkers too, by its own chances).
    if (const double slide = gz_slide_chance(s, m, r); slide >= 0)
      m.slide = slide > 0 && random01(s) < slide;
    else if (k.flies && r != Range::melee)
      m.slide = random01(s) < 0.3;
    return;
  }
  const int i = pick_ranged(s, m, dist);
  m.attack_finished = s.level_time + gc::q2_mind::kRefire * random01(s);
  if (dist < attack_at(m, i).closest) return;            // too near for it: keeps closing
  if (gz_call_instead(s, m, r == Range::melee)) return;  // a medic commander's reinforcements
  const int gz = gz_base_pick(s, m, i, r);               // Ground Zero's checks before the shot
  if (gz >= 0) begin_attack(s, m, gz);
}

// ---- Dodging (q2-monsters-full.md § Dodging and ducking) ----

const Duck* duck_of(const Q2Monster& m) {
  for (const Duck& d : kDucks)
    if (std::string_view(d.classname) == looks_like(kind(m))) return &d;
  return nullptr;
}
bool soldier(const Q2Monster& m) {
  return std::string_view(looks_like(kind(m))).starts_with("monster_soldier");
}
bool stamps(const Q2Monster& m) {
  return named(m, "monster_tank") || named(m, "monster_tank_commander");
}

// One think of the duck in hand: the frame shown, what it does when new, then the next.
void ducking(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = body(s, m);
  const Kind& k = kind(m);
  const Duck& d = m.duck_shoot ? kDuckShoot : *duck_of(m);
  const int f = m.duck_frame;
  m.duck_pose = d.first + f;
  if (m.duck_shoot && foe_alive(s, m.enemy)) turn(e, k, yaw_to(foe_at(s, m.enemy) - e.origin));
  if (m.duck_fresh) {
    const float walk = float(d.steps[f]) * d.scale;
    if (walk != 0) step(s, m, forward_of(e.angles.y) * walk);
    if (f == d.down) {
      const bool was = m.ducked;
      if (!was) {
        m.ducked = true;
        e.maxs.z -= kDuckDrop;
        if (gz_ai(s))  // Ground Zero's: at least a second, its dodge's hold kept
          m.duck_hold = std::max(m.duck_hold, s.level_time + 1.0);
        else if (!named(m, "monster_brain"))
          m.duck_hold = s.level_time + gc::q2_mind::kDuckLow;  // the brain's is set
      }
      if (m.duck_shoot) shoot(s, m, attack_at(m, 2), 0);
      if (!was && named(m, "monster_gunner") && skill(s) >= 2 && random01(s) > 0.5) {
        const sh::Vec3f from = eye(e, k);  // a grenade straight ahead, unaimed
        fight_monster_launch(s, m.entity, SqShot::grenade, from, forward_of(e.angles.y), 50, 600,
                             cause_of(m));
      }
    }
    if (f == d.up && m.ducked) {
      m.ducked = false;
      e.maxs.z += kDuckDrop;
      m.next_duck = s.level_time + 0.5;  // Ground Zero's next duck no sooner
    }
  }
  const int next = gc::q2_mind::duck_next(d, f, m.duck_shoot, s.level_time, m.duck_hold);
  m.duck_fresh = next != f;  // held low: shown again, still
  if (next == f) return;
  if (next < 0) {  // done: the run takes over next think
    m.duck_frame = -1;
    m.duck_pose = -1;
    m.busy_until = s.level_time;
    return;
  }
  m.duck_frame = next;
}

// ---- The frame ----

// A monster's arrival at a `path_corner` or `point_combat` `e`: its `pathtarget` fired (no player
// for the activator). Returns the corner's `wait` (s; -1 for ever, 0 none).
float arrive(Q2Server& s, int e) {
  Q2Entity& c = s.entities[size_t(e)];
  if (c.block < 0 || size_t(c.block) >= s.map->entities.size()) return 0;
  const ge::brush::Entity& keys = s.map->entities[size_t(c.block)];
  const std::string path = keys.get_any_case("pathtarget");
  const std::string wait = keys.get_any_case("wait");
  if (!path.empty()) {
    const std::string saved = c.target;
    c.target = path;
    map_use_targets(s, e, -1);
    s.entities[size_t(e)].target = saved;
  }
  return wait.empty() ? 0.0f : std::strtof(wait.c_str(), nullptr);
}

// Monster `m` at its path_corner: the corner's pathtarget fired and its wait held (-1 for ever),
// then on to the next; a next corner with spawnflag 1 is reached at once, on to the one after.
void arrive_corner(Q2Server& s, Q2Monster& m) {
  const int here = m.corner;
  const float wait = arrive(s, here);
  if (m.dead || body(s, m).gone) return;
  if (wait < 0) {
    m.corner_wait = 1e30;
    return;
  }
  m.corner_wait = s.level_time + double(wait);
  m.corner = q2_find_named(s, s.entities[size_t(here)].target, "path_corner");
  if (m.corner >= 0 && (s.entities[size_t(m.corner)].spawnflags & 1) != 0) {
    const Q2Entity& next = s.entities[size_t(m.corner)];
    Q2Entity& e = body(s, m);
    e.origin = next.origin + sh::Vec3f{0, 0, -8 - e.mins.z};  // its feet at the corner's foot
    m.corner = q2_find_named(s, next.target, "path_corner");
  }
}

// A prisoner's pain: the cry of the band under his health (25, 50, 75, else 100), one of two.
const char* insane_pain(Q2Server& s, int health) {
  const int band = health < 25 ? 0 : health < 50 ? 1 : health < 75 ? 2 : 3;
  return kInsanePains[band * 2 + (random01(s) < 0.5 ? 0 : 1)];
}

// A soldier's shots as it falls: its first death's frames 293 and 296 fire one straight along its
// facing, with no aim and no spread of its own.
void dying_shot(Q2Server& s, Q2Monster& m) {
  const Kind& k = kind(m);
  if (std::string_view(looks_like(k)).substr(0, 15) != "monster_soldier") return;
  if (m.pose.act != gc::SqMonsterPose::Act::death || m.pose.span.first != 272) return;
  if (m.pose.frame != gc::q2_mind::kDyingShotFirst && m.pose.frame != gc::q2_mind::kDyingShotSecond)
    return;
  const Q2Entity& e = body(s, m);
  const Attack& a = k.missile[0];
  const sh::Vec3f from = eye(e, k);
  const sh::Vec3f fwd = forward_of(e.angles.y);
  const sh::Vec3f to = from + fwd * 8192;
  const char* look = a.fire == Fire::bolt ? "blaster" : "gun";
  fight_monster_line(s, a.fire == Fire::bolt ? "te_monster_flash.blaster" : "te_monster_flash.gun",
                     m.entity, from, from + fwd * 16.0f,
                     q2_monster_flash_value(looks_like(k), look));
  if (a.fire == Fire::bolt) {
    fight_monster_launch(s, m.entity, shot_of(a, SqShot::bolt), from, fwd, a.damage, a.speed,
                         cause_of(m));
    return;
  }
  for (int i = 0; i < (a.fire == Fire::pellets ? a.count : 1); i++) {
    const sh::Vec3f d = aim_at(s, a, from, to);  // the pellets' and bullets' own spread
    fight_monster_bullet(s, m.entity, from, from + d * 8192, a.damage, a.kick, cause_of(m));
  }
}

// A soldier's shot on the run at first sight, frames 109 to 122 a step each: it runs at him
// facing him, fires at the fourth, and at the last, at skill 3 while he lives 500 or more off,
// goes round again from the third; else it runs on as ever.
void run_and_shoot(Q2Server& s, Q2Monster& m) {
  if (gz_base_run_and_shoot(s, m)) return;  // Ground Zero's (q2_gz_base_monsters.cpp)
  const int at = m.run_shoot;
  if (!foe_alive(s, m.enemy)) {
    m.run_shoot = -1;
    return;
  }
  m.pose.shown = gc::q2_mind::kRunShootFirst + at;
  go_to(s, m, foe_at(s, m.enemy), kind(m).run);
  if (at == gc::q2_mind::kRunShootFires) shoot(s, m, kind(m).missile[0], 0);
  const float off = sh::length(foe_at(s, m.enemy) - body(s, m).origin);
  m.run_shoot = gc::q2_mind::run_shoot_next(at, skill(s), foe_alive(s, m.enemy), off);
}

// Whether kind `k` fidgets on its idle call (its poses' fidget started by no frame).
bool fidgets_on_call(const Kind& k) {
  const gc::SqMonsterPoses* t = gc::sq_monster_poses(looks_like(k));
  return t != nullptr && !t->fidget.none() && t->fidget_odds == 0;
}

// Flies on an infantryman's or a mutant's corpse: once it has fallen, out of water, half the time
// they come 5 to 15 s on (none if it lies in water then) and buzz round it for 60 s.
void flies(Q2Server& s, Q2Monster& m) {
  if (m.flies_at > 0 && s.level_time < m.flies_at + 60 && wet(s, body(s, m).origin))
    m.flies_at = -1;  // in water when they would come, or while they buzz: none
  if (m.flies_at != 0 || !(named(m, "monster_infantry") || named(m, "monster_mutant"))) return;
  if (m.pose.act != gc::SqMonsterPose::Act::death || m.pose.frame < m.pose.span.last) return;
  m.flies_at = -1;
  if (wet(s, body(s, m).origin) || random01(s) >= 0.5) return;
  m.flies_at = s.level_time + 5 + random01(s) * 10;
}

// Monster `m`'s voice with no enemy: its idle standing (not an ambusher) or its search walking
// its path, on one timer: the first only sets it (0 to 15 s), each after plays and sets 15 to 30.
void voice(Q2Server& s, Q2Monster& m) {
  const Kind& k = kind(m);
  const bool walking = m.corner >= 0 && s.level_time + 0.001 >= m.corner_wait;
  const char* say = nullptr;
  float reach = 2;
  if (walking && k.search[0] != nullptr) {
    int n = 0;
    while (n < 3 && k.search[n] != nullptr) n++;
    say = k.search[n == 1 ? 0 : std::min(n - 1, static_cast<int>(random01(s) * n))];
    reach = k.search_reach;
  } else if (!walking && !m.ambush && (k.idle != nullptr || fidgets_on_call(k))) {
    say = k.idle != nullptr ? k.idle : "";  // the parasite's call is its fidget alone
  }
  if (say == nullptr) return;
  if (m.idle_at == 0) {
    m.idle_at = s.level_time + random01(s) * 15;
    return;
  }
  if (s.level_time < m.idle_at) return;
  if (walking && k.search_odds < 1 && random01(s) >= k.search_odds) say = nullptr;
  if (say != nullptr && m.chant && !walking)  // a chant, one of three
    say = k.chant[std::min(2, static_cast<int>(random01(s) * 3))];
  if (say != nullptr && *say != 0) sound(s, m.entity, say, reach);
  if (say != nullptr && !walking) m.pose.cue_fidget = true;
  if (say != nullptr && k.heals) reckoning_heal(s, m);
  m.idle_at = s.level_time + 15 + random01(s) * 15;
}

// Whether monster `m` sees point `p` (its eye to it, nothing opaque between).
bool sees_point(const Q2Server& s, const Q2Monster& m, sh::Vec3f p) {
  const Q2Entity& e = s.entities[size_t(m.entity)];
  return map_trace(s, eye(e, kind(m)), {}, {}, p, kOpaque, m.entity).fraction >= 1;
}

// The trail mark after monster `m`'s last look: the first newer than its trail time from the
// oldest on; from the last sighting (`first`), the one before it when only that one is in sight.
// -1 when there is none.
int next_mark(const Q2Server& s, const Q2Monster& m, bool first) {
  return gc::q2_mind::next_mark(s.trail_time, s.trail_head, m.trail_time, first,
                                [&](int i) { return sees_point(s, m, s.trail_at[i]); });
}

// A new goal blocked short of it: a side step first (q2_mind::side_point). The goal is kept for
// after (`real_goal`), and it faces the side point.
void correct(Q2Server& s, Q2Monster& m) {
  Q2Entity& e = body(s, m);
  struct World {
    Q2Server& s;
    Q2Monster& m;
    sh::Vec3f from;
    float sweep(sh::Vec3f to) const { return monster_ai::sweep(s, m, from, to).fraction; }
    static float length(sh::Vec3f v) { return sh::length(v); }
    static void axes(sh::Vec3f dir, sh::Vec3f& forward, sh::Vec3f& right) {
      const sh::ViewAxes ax = sh::angle_vectors({0, yaw_to(dir), 0});
      forward = ax.forward;
      right = ax.right;
    }
  } w{s, m, e.origin};
  sh::Vec3f side;
  if (!gc::q2_mind::side_point(e.origin, m.goal, w, side)) return;
  m.real_goal = m.goal;
  m.side_step = true;
  m.goal = side;
  e.angles.y = m.ideal_yaw = yaw_to(side - e.origin);
}

// Monster `m` with its enemy out of sight: first to where it last saw him; there (and at each mark
// after) the search restarts (5 s) and it takes the next mark of his trail, facing the way he went.
// 20 s past the search's start it makes one move straight at him.
void pursue(Q2Server& s, Q2Monster& m) {
  struct World {
    Q2Server& s;
    Q2Monster& m;
    double now() const { return s.level_time; }
    sh::Vec3f last_sight() const { return m.last_sight; }
    sh::Vec3f foe_at() const { return monster_ai::foe_at(s, m.enemy); }
    bool far_from(sh::Vec3f goal) const {
      sh::Vec3f d = goal - body(s, m).origin;
      d.z = 0;
      return sh::length(d) > kind(m).run * kStep + 1;
    }
    int next_mark(bool first) const { return monster_ai::next_mark(s, m, first); }
    sh::Vec3f mark_at(int i) const { return s.trail_at[i]; }
    double mark_time(int i) const { return s.trail_time[i]; }
    float mark_yaw(int i) const { return s.trail_yaw[i]; }
    void face(float yaw) const { body(s, m).angles.y = m.ideal_yaw = yaw; }
    void correct() const { monster_ai::correct(s, m); }
  } w{s, m};
  gc::q2_mind::pursue(m, w);
}

// The players' trail, at the monsters' frame: a mark where a player stood at the last one, once
// his eye no longer sees the newest mark (single player and coop).
void trail_frame(Q2Server& s) {
  if (deathmatch(s)) return;
  for (int slot = 0; slot < sh::kMaxClients; slot++) {
    Q2Player& p = s.players[slot];
    if (!hunted(s, slot)) continue;
    const sh::Vec3f at = unpack(p.move.origin);
    if (p.trail_last.x == 0 && p.trail_last.y == 0 && p.trail_last.z == 0) {  // new: no mark yet
      p.trail_last = at;
      continue;
    }
    const int newest = gc::q2_mind::newest_mark(s.trail_head);
    if (map_trace(s, player_eye(p), {}, {}, s.trail_at[newest], kOpaque, -1).fraction < 1) {
      const int i = s.trail_head;
      s.trail_at[i] = p.trail_last;
      s.trail_time[i] = s.level_time;
      s.trail_yaw[i] = yaw_to(p.trail_last - s.trail_at[newest]);
      s.trail_head = (i + 1) % gc::q2_mind::kTrailMarks;
    }
    p.trail_last = at;
  }
}

}  // namespace monster_ai

}  // namespace shooters_edge::server
