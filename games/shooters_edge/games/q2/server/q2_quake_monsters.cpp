// QUAKE'S MONSTERS' ATTACKS UNDER QUAKE II'S RULES (classic remix's `cr_monsters q1`): Quake's own
// steps (games/q1/defs/q1_monster_attacks.hpp, which Quake's campaign runs too) over Quake II's
// world. Which attack is taken is Quake's mind's (`quake_choose`); here one is begun, stepped a
// tenth of a second at a time in the monster's think, and what it throws is made one of the
// missiles another game's monsters fly (q2_lent_monster_strikes.cpp's `lent_missile`).
//
// The attack in hand: `m.attack` is its slot, `m.burst_frame` the step last played (0 none),
// `m.busy_until` a little past that step until its last, `m.loops` the shambler's claw.
//
// ge:summary Quake's monsters' attacks in Quake II's rules: the host of Quake's shared attack code
// ge:keywords q2 cr_monsters q1-monsters q1_acts host one-path monster-attack knight-charge
// ge:keywords scrag-spit vore-ball zombie-flesh leap shambler-lightning
// ge:skill shooter
// ge:test tests/shooters_edge_q1_monster_attacks_test.cpp
#include "shooters_edge/games/q2/server/q2_monsters_internal.hpp"

#if SE_BUILT_Q1

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q1/defs/q1_monster_attacks.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_deaths.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"
#include "shooters_edge/games/q2/server/q2_fight_internal.hpp"
#include "shooters_edge/games/q2/server/q2_lent_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_lent_monsters_internal.hpp"
#include "shooters_edge/games/q2/server/q2_monster_host.hpp"

namespace shooters_edge::server {

namespace q1_acts = gc::q1_acts;

namespace {

constexpr float kBlowReach = 60;  // origin to origin, where a blow lands and a charge stops
constexpr float kPelletReach = 2048;
constexpr double kNextStep = 0.15;  // s: held past the next think, let go by the one after
constexpr double kLongestLeap = 3;  // s in the air before it may think again
constexpr std::string_view kBoom = "weapons/r_exp3.wav", kBounce = "weapons/bounce.wav";

// A thrown thing as the row the lent missiles fly by.
constexpr gc::LentAttack flown(const q1_acts::Thrown& t) {
  gc::LentAttack a;
  const bool bounces = t.what == q1_acts::Throw::grenade;
  a.strike = bounces ? gc::LentStrike::grenade : gc::LentStrike::bolt;
  a.damage = t.hit;
  a.splash = t.splash;
  a.speed = t.speed;
  a.rise = t.lob;
  a.life_s = t.life;
  a.missile = t.model;
  a.falls = t.lob > 0;
  a.turns_s = t.turns;
  if (t.splash > 0) a.blast_sound = kBoom;
  if (bounces) a.bounce_sound = kBounce;
  return a;
}
// By `Throw`.
constexpr gc::LentAttack kFlown[] = {flown(q1_acts::kLaser),   flown(q1_acts::kSpit),
                                     flown(q1_acts::kMagic),   flown(q1_acts::kFlesh),
                                     flown(q1_acts::kGrenade), flown(q1_acts::kBall)};

// The row of Quake's roster kind `k` is, or null.
const gc::Q1MonsterKind* quake_row(int k) {
  if (!q1_mind::runs(monster_kind(k).model)) return nullptr;
  const std::string_view name = monster_kind(k).classname;
  return gc::q1_monster(name == "monster_ogre_marksman" ? "monster_ogre" : name);
}

}  // namespace

const gc::LentAttack* detail::q2_lent::quake_thrown(int place) {
  return place >= 0 && size_t(place) < std::size(kFlown) ? &kFlown[size_t(place)] : nullptr;
}

namespace monster_ai {

namespace {

sh::Vec3f unit(sh::Vec3f v) {
  sh::normalize(v);
  return v;
}

struct QuakeHost {
  Q2Server& s;
  Q2Monster& m;

  Q2Entity& e() { return body(s, m); }
  sh::Vec3f muzzle(int n) { return muzzle_of(s, m, attack_at(m, 2), n, 0).from; }
  sh::Vec3f to_foe() { return foe_at(s, m.enemy) - e().origin; }

  float roll() { return static_cast<float>(random01(s)); }
  float foe_dist() { return sh::length(to_foe()); }
  bool sees_foe() { return reaches(s, m, m.enemy, kOpaque); }
  void aim() {
    m.ideal_yaw = yaw_to(to_foe());
    turn(e(), kind(m), m.ideal_yaw);
  }
  void charge(float dist) {
    aim();
    if (foe_dist() > kBlowReach) step(s, m, forward_of(m.ideal_yaw) * dist);
  }
  void say(q1_acts::Voice v, std::string_view name) {
    detail::q2_lent::lent_say(
        s, m, name,
        v == q1_acts::Voice::weapon ? detail::q2_lent::kWeapon : detail::q2_lent::kVoice);
  }
  void flash(bool lit) {
    if (!lit) return;
    const sh::Vec3f from = muzzle(0);
    fight_monster_line(s, "te_monster_flash.gun", m.entity, from,
                       from + forward_of(e().angles.y) * 16.0f);
  }
  void pellets(int count, float points, float spread) {
    const sh::Vec3f from = muzzle(0);
    const sh::Vec3f ahead = unit(foe_eye(s, m.enemy) - from);
    const sh::Vec3f right = forward_of(yaw_to(ahead) - 90);
    const sh::Vec3f up = sh::cross(right, ahead);
    const int hit = static_cast<int>(points);
    for (int i = 0; i < count; i++) {
      const float x = crandom(s) * spread;
      const float y = crandom(s) * spread;
      fight_monster_bullet(s, m.entity, from, from + (ahead + right * x + up * y) * kPelletReach,
                           hit, hit, cause_of(m));
    }
  }
  void blow(int draws, float factor) {
    if (foe_dist() > kBlowReach || !sees_foe()) return;
    float sum = 0;
    for (int i = 0; i < draws; i++) sum += roll();
    hurt_foe(s, m, static_cast<int>(std::lround(sum * factor)), unit(to_foe()));
  }
  void claws(float points) { hurt_foe(s, m, static_cast<int>(points), unit(to_foe())); }
  void hurl(const q1_acts::Thrown& t, int n, float aside) {
    const int place = static_cast<int>(t.what);
    const sh::Vec3f from = muzzle(n);
    sh::Vec3f to = foe_eye(s, m.enemy) - from;
    if (t.lob > 0) to.z += from.z - eye(e(), kind(m)).z;  // level with its hand
    sh::Vec3f way = unit(to);
    way = unit(way + forward_of(yaw_to(way) - 90) * aside);
    detail::q2_lent::lent_throws(s, m, kFlown[size_t(place)], place, cause_of(m), from, way, 1);
  }
  void stroke(float reach, float points) {
    const sh::Vec3f from = muzzle(0);
    const sh::Vec3f dir = unit(foe_eye(s, m.enemy) - from);
    const Line l = detail::q2_fight::shoot_line(s, from, from + dir * reach, 0, m.entity);
    fight_monster_line(s, "q1_lightning2", m.entity, from, l.end);
    const int hit = static_cast<int>(points);
    if (l.player >= 0) {
      const FightBlowFrom by(s, m.entity);
      fight_hurt(s, l.player, -1, dir, hit, 0, cause_of(m));
    } else if (l.fraction < 1 && l.mover >= 0 && monster_index(s, l.mover) >= 0) {
      monster_damage(s, l.mover, foe_of_entity(m.entity), hit, dir);
    }
  }
  float claw() { return static_cast<float>(m.loops); }
  void set_claw(float factor) { m.loops = static_cast<int>(factor); }
};

q1_acts::Leap leap_of(const Q2Monster& m) { return q1_acts::leap_of(kind(m).classname); }

// Off the ground at him.
void leaps(Q2Server& s, Q2Monster& m) {
  QuakeHost h{s, m};
  const q1_acts::Leap l = leap_of(m);
  h.aim();
  h.e().origin.z += 1;
  m.velocity = forward_of(h.e().angles.y) * l.along + sh::Vec3f{0, 0, l.up};
  m.on_ground = false;
  m.leaping = true;
  m.struck = false;
  m.busy_until = s.level_time + kLongestLeap;
  h.say(q1_acts::Voice::voice, l.goes);
}

}  // namespace

void quake_begins(Q2Server& s, Q2Monster& m, int i) {
  MonsterHost h{s, m};
  m.attack = i;
  m.burst_frame = 0;
  m.loops = 0;
  m.burst_until = 0;
  h.begins(attack_at(m, i));
  if (i == 2 && leap_of(m).leaps()) {
    leaps(s, m);
    return;
  }
  m.busy_until = s.level_time + kNextStep;
  m.burst_frame = 1;
  quake_attacks(s, m);
}

void quake_attacks(Q2Server& s, Q2Monster& m) {
  if (m.burst_frame <= 0) return;
  if (s.level_time + 0.001 >= m.busy_until || !foe_alive(s, m.enemy)) {  // cut short
    m.burst_frame = 0;
    m.busy_until = std::min(m.busy_until, s.level_time);
    return;
  }
  QuakeHost h{s, m};
  const q1_acts::Slot slot = m.attack == kQuakeCharge ? q1_acts::Slot::charge
                             : m.attack == 0          ? q1_acts::Slot::melee
                                                      : q1_acts::Slot::missile;
  if (q1_acts::step(h, std::string_view(kind(m).classname), slot, m.burst_frame)) {
    m.burst_frame++;
    m.busy_until = s.level_time + kNextStep;
  } else {
    m.burst_frame = 0;
    m.busy_until = s.level_time;
  }
}

void quake_lands_on(Q2Server& s, Q2Monster& m, int slot) {
  const q1_acts::Leap l = leap_of(m);
  if (sh::length(m.velocity) <= l.fast) return;
  m.struck = true;
  const int hit = static_cast<int>(l.hit + l.hit_more * static_cast<float>(random01(s)));
  const FightBlowFrom by(s, m.entity);
  fight_hurt(s, slot, -1, m.velocity, hit, hit, cause_of(m));
  detail::q2_lent::lent_say(s, m, l.strikes, detail::q2_lent::kWeapon);
}

void quake_landed(Q2Server& s, Q2Monster& m) {
  m.busy_until = s.level_time;
  detail::q2_lent::lent_say(s, m, leap_of(m).lands, detail::q2_lent::kBody);
}

// Thrown apart as Quake throws them: its own pieces and its head, which bounce and lie, the head
// for good; the body's own speed no part of theirs. False: not one of Quake's.
bool quake_apart(Q2Server& s, const Q2Monster& m) {
  namespace gibs = gc::q1_gibs;
  const gc::Q1MonsterKind* k = quake_row(m.kind);
  if (k == nullptr) return false;
  const Q2Entity& e = s.entities[size_t(m.entity)];
  const auto roll = [&s] { return static_cast<float>(random01(s)); };
  const float health = std::max(static_cast<float>(e.health), gibs::kLeastHealth);
  const auto put = [&](std::string_view model, bool head) {
    Q2Gib g;
    g.live = g.metal = true;  // every one of Quake's pieces bounces
    g.model =
        static_cast<int>(std::find(s.models.begin(), s.models.end(), model) - s.models.begin());
    g.origin = e.origin - sh::Vec3f{0, 0, head ? gibs::kHeadDrop : 0.0f};
    g.velocity = gibs::speed_of(health, roll);
    g.spin = head ? gibs::head_spin(roll) : gibs::spin_of(roll);
    g.dies_at = head ? 1e9 : s.level_time + 10 + double(roll() * 10);
    gibs_put(s, g);
  };
  const auto pieces = [&] {
    for (int n = 0; n < 3; n++) put(gibs::piece_of(*k, n), false);
  };
  sound(s, m.entity, k->gib_noise.empty() ? gibs::kTornApart.data() : k->gib_noise.data(), 1.0f);
  if (k->gib_first) pieces();
  put(k->head, true);
  if (!k->gib_first) pieces();
  return true;
}

// Dead `kind`: whether a blow that left it at `health` tears it apart (Quake's: below its gib
// health, not at it).
bool quake_torn(int kind, int health, bool& torn) {
  const gc::Q1MonsterKind* k = quake_row(kind);
  if (k != nullptr) torn = gc::q1_gibs::torn(*k, static_cast<float>(health));
  return k != nullptr;
}

// A falling body's step: Quake's bodies stop nothing once a few frames down (each kind's
// `death_solid`), and no blow finds them again.
void quake_falls(Q2Server& s, const Q2Monster& m) {
  const gc::Q1MonsterKind* k = quake_row(m.kind);
  if (k == nullptr) return;
  if (static_cast<float>(m.pose.frame - m.pose.span.first) > k->death_solid) body(s, m).box = false;
}

int quake_worn(const Q2Server& s, Q2Monster& m, int damage) {
  if (m.mends_left < 0) return damage;
  m.mends_left -= damage;
  return m.mends_left > 0 ? damage : std::max(damage, s.entities[size_t(m.entity)].health);
}

bool quake_knocked(Q2Server& s, Q2Monster& m, int damage) {
  if (!q1_mind::gets_up(kind(m).classname)) return false;
  body(s, m).health = kind(m).health;  // given back, whatever it took
  if (m.down_step > 0) return true;
  const bool reels = s.level_time + 0.001 < m.pain_at + kPainEvery;
  if (!q1_mind::knocked_down(static_cast<float>(damage), reels, s.level_time, m.stagger_until))
    return false;
  if (!reels) sound(s, m.entity, kind(m).pain);
  m.down_step = 1;
  m.run_shoot = -1;
  m.pain_hold = 0;
  m.busy_until = m.burst_until = std::min(m.burst_until, s.level_time);
  return true;
}

bool quake_down(Q2Server& s, Q2Monster& m) {
  if (m.down_step == 0) return false;
  Q2Entity& e = body(s, m);
  const int at = m.down_step + 1;
  if (at == q1_mind::kKnockdown.soft_from) {
    sound(s, m.entity, "zombie/z_fall.wav");
    e.box = false;
  } else if (at == q1_mind::rises_at()) {
    if (sweep(s, m, e.origin, e.origin).start_solid) return true;  // no room yet: it lies on
    e.health = kind(m).health;
    e.box = true;
    sound(s, m.entity, "zombie/z_idle.wav", 2);
  }
  m.down_step = at >= q1_mind::kKnockdown.over ? 0 : at;
  return m.down_step > 0;
}

}  // namespace monster_ai

void quake_precache(Q2Server& s, int k) {
  const gc::Q1MonsterKind* row = quake_row(k);
  if (row == nullptr) return;
  const auto add = [](std::vector<std::string>& list, std::string_view word) {
    if (!word.empty() && std::find(list.begin(), list.end(), word) == list.end())
      list.emplace_back(word);
  };
  for (const std::string_view w : row->sounds) add(s.sounds, w);
  add(s.models, row->thrown);
  if (row->gib > gc::kQ1NeverGibbed) {
    add(s.models, row->head);
    for (int n = 0; n < 3; n++) add(s.models, gc::q1_gibs::piece_of(*row, n));
    add(s.sounds, row->gib_noise.empty() ? gc::q1_gibs::kTornApart : row->gib_noise);
  }
  if (row->thrown == q1_acts::kGrenade.model || row->thrown == q1_acts::kBall.model)
    add(s.sounds, kBoom);
  if (row->thrown == q1_acts::kGrenade.model)
    for (const std::string_view w : {kBounce, std::string_view("weapons/grenade.wav")})
      add(s.sounds, w);
}

}  // namespace shooters_edge::server

#endif  // SE_BUILT_Q1
