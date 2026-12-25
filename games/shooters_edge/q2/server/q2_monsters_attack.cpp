// Quake II's monsters, their fight and their way (q2_monsters.hpp states the rules): attacks
// begun, carried on and chosen, Quake's monsters' choice, dodging and ducking, corners, dying
// shots, voices, and the chase along the player's trail.
//
// ge:summary Quake II's monsters: attacks chosen and run, dodging, ducking, voices, the chase
// ge:keywords q2 monsters attack-chance choose-attack dodge duck pursue player-trail idle-voice
// ge:skill shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#include "shooters_edge/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/q2/server/q2_monster_host.hpp"
#include "shooters_edge/q2/server/q2_monsters_internal.hpp"

namespace shooters_edge::server {

using namespace monster_ai;

namespace monster_ai {

// The attacks themselves are defs/q2_monster_attacks.hpp's, over this world (q2_monster_host.hpp).
int frames(float seconds) { return acts::frames(seconds); }

void MonsterHost::begins(const Attack& a) {
  m.pose.cue_attack = m.attack;
  m.slide = false;         // an attack ends a flier's slide
  m.blind = false;         // a blind shot is marked by its chooser
  gz_base_begin(s, m, a);  // Ground Zero's strafing burst
}

// It might have fired at range `r`, and did not: a flier slides sideways three times in ten, each
// such frame afresh (Ground Zero's: walkers too, by its own chances).
void MonsterHost::held_fire(Range r) {
  if (const double slide = gz_slide_chance(s, m, r); slide >= 0)
    m.slide = slide > 0 && random01(s) < slide;
  else if (kind().flies && r != Range::melee)
    m.slide = random01(s) < 0.3;
}

// Starts attack `i` (0 and 1 the blows, 2.. the ranged ones): its shots on the next frames.
void begin_attack(Q2Server& s, Q2Monster& m, int i) {
  MonsterHost h{s, m};
  acts::begin(m, h, i);
}

// The attack in progress, this frame.
void attacking(Q2Server& s, Q2Monster& m) {
  MonsterHost h{s, m};
  acts::step(m, h);
}

int ranged_count(const Kind& k) { return gc::q2_mind::ranged_count(k); }

// The ranged attack chosen by weight (the first one nearer than the kind's `close`).
int pick_ranged(Q2Server& s, const Q2Monster& m, float dist) {
  return gc::q2_mind::pick_ranged(kind(m), dist, [&] { return random01(s); });
}

bool leap_test(Q2Server& s, Q2Monster& m) {
  MonsterHost h{s, m};
  return acts::leaps(h);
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
  MonsterHost h{s, m};
  acts::choose(m, h);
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

// One think of the duck in hand (gc::q2_acts::duck); once it is done the run takes over next think.
void ducking(Q2Server& s, Q2Monster& m) {
  const Duck& d = m.duck_shoot ? kDuckShoot : *duck_of(m);
  m.duck_pose = d.first + m.duck_frame;
  MonsterHost h{s, m};
  if (acts::duck(m, m, h, d, looks_like(h.kind()))) return;
  m.duck_pose = -1;
  m.busy_until = s.level_time;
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

// What it fires as it falls (gc::q2_acts::dying).
void dying_shot(Q2Server& s, Q2Monster& m) {
  if (m.pose.act != gc::SqMonsterPose::Act::death) return;
  MonsterHost h{s, m};
  acts::dying(h, looks_like(h.kind()), m.pose.span.first, m.pose.frame);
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
  if (lent_row(m.kind) != nullptr) {
    lent_voice(s, m, walking);
    return;
  }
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
