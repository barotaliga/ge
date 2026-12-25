// Another game's monsters in Quake II's rules: their kinds, their classes as a map is read, and a
// lent one's frame: noticing, thinking, being hurt, lying and getting up (q2_lent_monsters.hpp
// states the rules; the strikes are in q2_lent_monster_strikes.cpp).
//
// ge:summary Lent monsters in Quake II's rules: kind numbers, senses, steps, pain, rising, poses
// ge:keywords q2 lent-monsters cr_monsters monster_kind lent_thinks lent_hurt cover hide rises
// ge:skill shooter bots
// ge:test tests/shooters_edge_q2_lent_monsters_test.cpp
#include "shooters_edge/q2/server/q2_lent_monsters.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#include "shooters_edge/classic/lent_monsters_play.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/q2/server/q2_lent_monsters_internal.hpp"
#include "shooters_edge/q2/server/q2_monsters_internal.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::server {

using namespace monster_ai;
using namespace detail::q2_lent;

namespace {

constexpr std::string_view kLentClass = "lent/";  // `lent/<game>/<name>`: its class and its model
constexpr double kMostHidden = 400;               // a hiding place farther off is an old one

// ---- The kinds ----

struct Row {
  const gc::LentMonster* from = nullptr;
  std::string classname, title;
  Kind kind;
};

// Every row a module has lent so far, in its table's order: told once and kept, so a kind's number
// is the same in every map, save and thread.
constexpr size_t kMostRows = 256;
std::array<std::atomic<const Row*>, kMostRows>& rows() {
  static std::array<std::atomic<const Row*>, kMostRows> all{};
  return all;
}

const Row* row_of(int kind) {
  const int i = kind - kLentKinds;
  return i < 0 || size_t(i) >= kMostRows ? nullptr : rows()[size_t(i)].load();
}

std::unique_ptr<Row> make_row(std::string_view game, const gc::LentMonster& k) {
  auto r = std::make_unique<Row>();
  r->from = &k;
  r->classname = std::string(kLentClass).append(game).append("/").append(k.name);
  r->title = k.title;
  r->kind.classname = r->kind.model = r->classname.c_str();
  r->kind.name = r->title.c_str();
  r->kind.health = static_cast<int>(k.health[1]);
  r->kind.gib = static_cast<int>(k.gib_health);
  r->kind.mass = static_cast<int>(k.mass);
  r->kind.walk = k.walk_speed;
  r->kind.run = k.run_speed;
  r->kind.eye = k.eye;
  r->kind.yaw_speed = k.turn * kStep;
  r->kind.mins = {k.mins[0], k.mins[1], k.mins[2]};
  r->kind.maxs = {k.maxs[0], k.maxs[1], k.maxs[2]};
  return r;
}

// Where table `lent` starts among the rows, told now if it is not in yet; -1: no room for it.
int told(std::string_view game, const gc::LentMonsters& lent) {
  static std::mutex one;
  static size_t count = 0;
  const std::lock_guard<std::mutex> hold(one);
  for (size_t i = 0; i < count; i++)
    if (rows()[i].load()->from == lent.kinds.data()) return static_cast<int>(i);
  if (lent.kinds.empty() || count + lent.kinds.size() > kMostRows) return -1;
  const size_t first = count;
  for (const gc::LentMonster& k : lent.kinds) rows()[count++].store(make_row(game, k).release());
  return static_cast<int>(first);
}

float draw_of(void* s) { return static_cast<float>(random01(*static_cast<Q2Server*>(s))); }

// How far yaw `a` is from `b`, 0 to 180.
float apart(float a, float b) {
  const float d = std::fabs(a - b);
  const float r = d - 360 * std::floor(d / 360);
  return r > 180 ? 360 - r : r;
}

float foe_yaw(const Q2Server& s, int foe) {
  if (foe >= 0) return s.players[foe].view_angles.y;
  const int e = foe_entity(foe);
  return e >= 0 && size_t(e) < s.entities.size() ? s.entities[size_t(e)].angles.y : 0.0f;
}
bool foe_fired(const Q2Server& s, int foe) {
  return foe >= 0 && s.level_time < s.players[foe].hostile_until;
}

// ---- The body the shared think moves ----

struct Body {
  Q2Server& s;
  Q2Monster& m;
  const gc::LentMonster& k;

  Q2Entity& e() const { return body(s, m); }
  sh::Vec3f to_foe() const { return foe_at(s, m.enemy) - e().origin; }

  float now() const { return static_cast<float>(s.level_time); }
  gc::LentRoll roll() const { return {draw_of, &s}; }

  bool sense(gc::LentSense& of) const {
    if (m.enemy == -1 || !foe_alive(s, m.enemy)) return false;
    const sh::Vec3f to = to_foe();
    const float yaw = yaw_to(to);
    of.health = static_cast<float>(e().health);
    of.full = static_cast<float>(e().max_health);
    of.skill = static_cast<int16_t>(skill(s));
    of.dist = sh::length(to);
    of.rise = to.z;
    of.turned = apart(e().angles.y, yaw);
    of.watched = apart(foe_yaw(s, m.enemy), yaw + 180);
    of.sees = reaches(s, m, m.enemy, kOpaque);
    of.clear = of.sees && reaches(s, m, m.enemy, kShotMask);
    of.foe_fired = foe_fired(s, m.enemy);
    return true;
  }

  void face(float /*degrees*/) const {  // as fast as its kind turns
    m.ideal_yaw = yaw_to(m.last_sight - e().origin);
    turn(e(), kind(m), m.ideal_yaw);
  }

  bool moved_from(sh::Vec3f was) const {
    const sh::Vec3f d = e().origin - was;
    return d.x * d.x + d.y * d.y > 1;
  }
  // Toward him, or where it takes him to be; to its combat point first, and never off the place
  // it was told to hold.
  bool go(float step_len) const {
    const sh::Vec3f was = e().origin;
    if (m.combat >= 0) {
      to_combat_point(s, m);
      return true;
    }
    const sh::Vec3f goal = m.lost ? m.goal : m.last_sight;
    sh::Vec3f d = goal - was;
    d.z = 0;
    if (m.hold || (!m.lost && sh::length(d) < 40)) {
      turn(e(), kind(m), yaw_to(m.last_sight - was));
      return !m.hold;
    }
    go_to(s, m, goal, step_len / kStep);
    return moved_from(was);
  }
  bool walks(float yaw, float step_len) const {
    return !m.hold && step(s, m, forward_of(yaw) * step_len);
  }
  bool aside(float step_len, int side) const {
    return walks(yaw_to(to_foe()) + (side < 0 ? 90.0f : -90.0f), step_len);
  }
  bool back(float step_len) const { return walks(yaw_to(to_foe()) + 180, step_len); }

  // Whether he can't see a place its eye would be at.
  bool hidden(sh::Vec3f at) const {
    const sh::Vec3f from = at + sh::Vec3f{0, 0, k.eye};
    return map_trace(s, from, {}, {}, foe_eye(s, m.enemy), sh::kSqSolid, m.entity).fraction < 1;
  }
  // The nearest place out of his sight it can walk straight to, of 16 ways and 3 distances.
  bool find_cover(sh::Vec3f& spot) const {
    const sh::Vec3f from = e().origin, up{0, 0, kStepUp};
    for (const float r : {96.0f, 192.0f, 320.0f})
      for (int i = 0; i < 16; i++) {
        const sh::Vec3f at = from + forward_of(22.5f * static_cast<float>(i)) * r;
        if (!hidden(at) || sweep(s, m, from + up, at + up).fraction < 1) continue;
        spot = at;
        return true;
      }
    return false;
  }
  gc::LentCover hide(float step_len) const {
    if (m.hold) return gc::LentCover::none;
    const auto flat = [&] {
      const sh::Vec3f d = m.lent_spot - e().origin;
      return sh::length(sh::Vec3f{d.x, d.y, 0});
    };
    if (double(flat()) > kMostHidden || !hidden(m.lent_spot)) {  // none yet, or he sees into it now
      sh::Vec3f spot;
      if (!find_cover(spot)) return gc::LentCover::none;
      m.lent_spot = spot;
    }
    if (flat() <= step_len) return gc::LentCover::there;
    const float yaw = yaw_to(m.lent_spot - e().origin);
    m.ideal_yaw = yaw;
    turn(e(), kind(m), yaw);
    return walks(yaw, step_len) ? gc::LentCover::going : gc::LentCover::none;
  }

  void show(int /*frame*/) const {}  // lent_pose shows it, once the frame is done
  void say(std::string_view sound) const { lent_say(s, m, sound); }
  void strike(const gc::LentAttack& a, int /*shot*/, float spread, float harm) const {
    if (!m.dead && m.lent_down == 0 && !e().gone) lent_strikes(s, m, a, spread, harm);
  }
};

// What a blow was dealt with, as far as these rules know: a player's by the weapon he holds.
gc::LentHarm harm_of(const Q2Server& s, int attacker, bool splash) {
  if (attacker == -1) return gc::LentHarm::other;
  if (splash) return gc::LentHarm::blast;
  if (attacker < 0) return gc::LentHarm::shot;
  const SqLentArm* arm = sq_lent_arm(s.lent, s.players[attacker].hand.weapon);
  if (arm == nullptr) return gc::LentHarm::shot;
  switch (arm->row->shot) {
    case gc::LentShot::blade:
      return gc::LentHarm::blade;
    case gc::LentShot::arc:
      return gc::LentHarm::arc;
    case gc::LentShot::flame:
      return gc::LentHarm::fire;
    default:
      return gc::LentHarm::shot;
  }
}

double run_s(const gc::LentMonster& k, int run) {
  return double(gc::lent_frames(k, run).count) * double(gc::kLentThink);
}

// Its run `run` shown from now on.
void shows(const Q2Server& s, Q2Monster& m, int run) {
  m.lent.run_from = 0;
  gc::lent_shows(m.lent, run, static_cast<float>(s.level_time));
}

int one_death(Q2Server& s, const gc::LentMonster& k) {
  return k.first_death + std::min(k.deaths - 1, static_cast<int>(random01(s) * k.deaths));
}

}  // namespace

namespace detail::q2_lent {

void lent_say(Q2Server& s, const Q2Monster& m, std::string_view sound, int channel, float reach) {
  if (sound.empty()) return;
  NetEvent ev;
  ev.kind = EventKind::sound;
  ev.to = kEveryone;
  ev.ent = map_row(m.entity);
  ev.level = channel;
  ev.origin = body(s, m).origin;
  ev.values[0] = 255;
  ev.values[1] = reach;
  ev.text = sound;
  event(s, std::move(ev));
}

}  // namespace detail::q2_lent

const Kind& monster_kind(int kind) {
  if (!lent_kind(kind)) return kKinds[kind];
  const Row* r = row_of(kind);
  static const Kind kNone{.classname = "", .name = "", .model = ""};
  return r != nullptr ? r->kind : kNone;
}

const gc::LentMonster* lent_row(int kind) {
  const Row* r = lent_kind(kind) ? row_of(kind) : nullptr;
  return r != nullptr ? r->from : nullptr;
}

int lent_kind_named(std::string_view classname) {
  if (!classname.starts_with(kLentClass)) return -1;
  const std::string_view of = classname.substr(kLentClass.size());
  const std::string_view game = of.substr(0, of.find('/'));
  const gc::LentMonsters* lent = lent_monsters(game);
  const int first = lent != nullptr ? told(game, *lent) : -1;
  if (first < 0) return -1;
  for (size_t i = 0; i < lent->kinds.size(); i++)
    if (rows()[size_t(first) + i].load()->classname == classname)
      return kLentKinds + first + static_cast<int>(i);
  return -1;
}

void lent_restored(const Q2Server& s, Q2Monster& m) {
  const int kind = lent_kind_named(s.entities[size_t(m.entity)].classname);
  if (kind >= 0) m.kind = kind;
  const gc::LentMonster* k = lent_row(m.kind);
  const float attack = m.lent.attack;
  if (k == nullptr || !(attack >= 0) || attack >= static_cast<float>(k->attacks.size()))
    m.lent = {};
}

void lent_monsters_named(Q2Server& s) {
  // A dry floor not far under `at`, for one that walks where one hung.
  const auto floor_below = [&s](sh::Vec3f at) {
    const gc::Q2Trace t = map_trace(s, at, {}, {}, at - sh::Vec3f{0, 0, 512}, kOpaque, -1);
    return t.fraction < 1 && !wet(s, t.end + sh::Vec3f{0, 0, 4});
  };
  for (size_t i = 0; i < s.entities.size() && i + 1 < s.map->entities.size(); i++) {
    Q2Entity& e = s.entities[i];
    if (e.classname != profiles::kLentMonster) continue;
    const ge::brush::Entity& keys = s.map->entities[i + 1];  // the world's block is the first
    const std::string was = keys.get_any_case("was");
    const std::string name = keys.get_any_case("lent");  // `<game>/<name>`
    const std::string classname = std::string(kLentClass).append(name);
    const bool stands =
        lent_kind_named(classname) >= 0 && (!profiles::flies(was) || floor_below(e.origin));
    e.classname = stands ? classname : was;
  }
}

void lent_precache(Q2Server& s, int kind) {
  const gc::LentMonster* k = lent_row(kind);
  if (k == nullptr) return;
  const auto add_to = [](std::vector<std::string>& list, std::string_view name) {
    if (std::find(list.begin(), list.end(), name) == list.end()) list.emplace_back(name);
  };
  gc::lent_each_word(
      *k, [&](std::string_view w) { add_to(s.sounds, w); },
      [&](std::string_view w) { add_to(s.models, w); });
}

void lent_spawned(Q2Server& s, Q2Monster& m) {
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr) return;
  Q2Entity& e = body(s, m);
  e.health = e.max_health = static_cast<int>(k->health[size_t(skill(s))]);
  m.lent = {};
  m.lent_down = 0;
  const gc::LentFrames f = gc::lent_frames(*k, k->stand);
  m.pose.frame = f.first + std::min(f.count - 1, static_cast<int>(random01(s) * f.count));
}

void lent_wakes(Q2Server& s, Q2Monster& m, bool saw) {
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr || m.lent_down != 0) return;
  gc::lent_wakes(m.lent, static_cast<float>(s.level_time), static_cast<float>(body(s, m).health));
  if (saw) lent_say(s, m, gc::lent_one_of(k->sight, {draw_of, &s}));
}

bool lent_notices(Q2Server& s, const Q2Monster& m, int slot) {
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr) return false;
  const Q2Entity& e = body(s, m);
  const sh::Vec3f to = foe_at(s, slot) - e.origin;
  gc::LentGlance g;
  g.dist = sh::length(to);
  g.turned = apart(e.angles.y, yaw_to(to));
  g.skill = static_cast<int16_t>(skill(s));
  g.clear = reaches(s, m, slot, kOpaque);
  g.fired = foe_fired(s, slot);
  return gc::lent_notices(*k, g, {draw_of, &s});
}

void lent_voice(Q2Server& s, Q2Monster& m, bool walking) {
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr || (m.ambush && !walking)) return;
  if (m.idle_at == 0) {
    m.idle_at = s.level_time + random01(s) * 15;
    return;
  }
  if (s.level_time < m.idle_at) return;
  lent_say(s, m, gc::lent_one_of(k->idle, {draw_of, &s}), kVoice, 2);
  m.idle_at = s.level_time + 15 + random01(s) * 15;
}

bool lent_down(Q2Server& s, Q2Monster& m) {
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr || m.lent_down == 0) return false;
  if (s.level_time + 0.001 < double(m.lent.until)) return true;
  Q2Entity& e = body(s, m);
  if (m.lent_down == 1) {  // up again, once nobody stands there
    const gc::Q2Trace t = sweep(s, m, e.origin, e.origin);
    if (t.start_solid || t.fraction < 1) return true;
    m.lent_down = 2;
    e.box = true;
    e.health = e.max_health;
    shows(s, m, k->gets_up);
    m.lent.until = static_cast<float>(s.level_time + run_s(*k, k->gets_up));
    return true;
  }
  m.lent_down = 0;
  lent_wakes(s, m, false);
  return false;
}

void lent_thinks(Q2Server& s, Q2Monster& m) {
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr) return;
  Body b{s, m, *k};
  if (!gc::lent_think(*k, m.lent, b)) m.enemy = -1;
}

void lent_pose(Q2Server& s, Q2Monster& m, bool moved) {
  using Act = gc::SqMonsterPose::Act;
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr) return;
  gc::SqMonsterPose& p = m.pose;
  const float now = static_cast<float>(s.level_time);
  if (!m.dead && m.lent_down == 0 && m.enemy == -1) {
    const int run = moved ? k->walk : k->stand;
    if (static_cast<int>(m.lent.run) != run || m.lent.run_from <= 0) shows(s, m, run);
  }
  const int run = static_cast<int>(m.lent.run);
  const gc::LentFrames f = gc::lent_frames(*k, run);
  p.act = m.dead                                      ? Act::death
          : run == k->stand                           ? Act::stand
          : run == k->walk                            ? Act::walk
          : run == k->run                             ? Act::run
          : m.lent.doing == float(gc::LentDo::attack) ? Act::attack
                                                      : Act::pain;
  p.span = {static_cast<int16_t>(f.first), static_cast<int16_t>(f.first + f.count - 1)};
  p.frame = gc::lent_frame_at(*k, m.lent, now);
}

void lent_lands(Q2Server& s, Q2Monster& m, int slot) {
  const gc::LentMonster* k = lent_row(m.kind);
  const size_t i = static_cast<size_t>(m.lent.attack);
  if (k == nullptr || i >= k->attacks.size()) return;
  const gc::LentAttack& a = k->attacks[i];
  const int points = static_cast<int>(lent_points(s, a) * m.lent.harm);
  const FightBlowFrom by(s, m.entity);
  fight_hurt(s, slot, -1, m.velocity, points, points, lent_cause(m, a));
  lent_say(s, m, a.land_sound, kBody);
}

void lent_hurt(Q2Server& s, Q2Monster& m, int attacker, int damage, sh::Vec3f dir, bool splash) {
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr || m.lent_down == 1) return;
  Q2Entity& e = body(s, m);
  react(s, m, attacker);
  gc::LentBlow b;
  b.harm = harm_of(s, attacker, splash);
  b.points = static_cast<float>(damage);
  b.health = static_cast<float>(e.health);
  b.skill = static_cast<int16_t>(skill(s));
  if (attacker != -1 && foe_alive(s, attacker))
    b.turned = apart(e.angles.y, yaw_to(foe_at(s, attacker) - e.origin));
  const gc::LentRoll roll{draw_of, &s};
  const gc::LentTaken t = gc::lent_struck(*k, m.lent, b, static_cast<float>(s.level_time), roll);
  damage = static_cast<int>(std::lround(b.points * t.share));
  if (damage > 0) {
    fight_dealt(s, attacker, m.entity, damage);
    e.health -= damage;
    if (sh::normalize(dir) > 0) {  // pushed as the game's own are
      m.velocity = m.velocity + dir * (500.0f * float(damage) / std::max(50.0f, k->mass));
      m.on_ground = false;
    }
  }
  if (e.health > 0) {
    lent_say(s, m, t.says);
    return;
  }
  if (!gc::lent_will_rise(*k, m.lent, static_cast<float>(e.health))) {
    die(s, m, attacker, damage);
    return;
  }
  // Down, with nothing to shoot at, for as long as its row has it lie there.
  const int run = one_death(s, *k);
  lent_say(s, m, gc::lent_one_of(k->death, roll));
  shows(s, m, run);
  m.lent.doing = gc::kLentNothing;
  m.lent.until = static_cast<float>(s.level_time + run_s(*k, run)) + k->lies_s;
  m.lent_down = 1;
  m.leaping = false;
  e.box = false;
  e.health = 0;
}

void lent_dies(Q2Server& s, Q2Monster& m) {
  const gc::LentMonster* k = lent_row(m.kind);
  if (k == nullptr) return;
  m.lent_down = 0;
  shows(s, m, one_death(s, *k));
  const bool apart_now = float(body(s, m).health) <= k->gib_health;
  lent_say(s, m,
           apart_now && !k->gibbed.empty() ? k->gibbed : gc::lent_one_of(k->death, {draw_of, &s}));
}

}  // namespace shooters_edge::server
