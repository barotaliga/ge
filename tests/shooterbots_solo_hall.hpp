// A SMALL SINGLE-PLAYER LEVEL OF BOXES for the solo player's tests, a game of its own: the halls'
// rooms (shooterbots_way_halls.hpp) with doors, levers, keys, relays, foes that shoot, guns with
// magazines, a lift and a way out, whose rules are the few lines of `tick` below. It is the solo
// run's host (solo_run.hpp) as any game would be.
//
// ge:summary A box level with its own small rules as host for the solo player: doors, keys, foes
// ge:keywords test fixture solo hall level host door lever key relay foe lift exit magazine
// ge:skill shooterbots testing
#pragma once

#include <algorithm>
#include <deque>
#include <string>
#include <vector>

#include "shooterbots/solo_run.hpp"
#include "shooterbots_way_halls.hpp"

namespace ge::tests {

namespace sb = ge::shooterbots;
using shooter::Vec3f;

struct SoloHall {
  struct Thing {
    sb::SoloKind kind = sb::SoloKind::zone;
    sb::SoloWork work = sb::SoloWork::none;
    sb::SoloState state = sb::SoloState::ready;
    Vec3f lo, hi;
    std::string name, target, needs, sort;
    sb::SoloGive give = sb::SoloGive::nothing;
    float amount = 0, health = 0;
    float harm = 0;      // a foe's, a second, while he has a line to him
    float keep_off = 0;  // a foe who strikes with his hands: runs at him, harms within 60
    bool proof = false;  // nothing hurts him
    int waits_for = 1;   // calls before it does what it does
    float rests = 0;     // a lever: s until it is ready again, 0 never
    float rise = 0;      // a lift
    double until = 0;
    int worked = 0;
  };
  struct All {  // what a saved game holds
    std::vector<Thing> things;
    shooter::MoveState me;
    float health = 100, armour = 0, dead_s = 0;
    float in_it = 8, spare = 40;
    double now = 1, loaded_at = -1, fires_at = 0;
    bool out = false, use_down = false;
    std::vector<std::string> keys;
  };

  Hall hall;
  All s;
  std::deque<All> kept;
  std::vector<sb::SoloThing> rows;
  std::vector<sb::WayZone> zones;
  std::vector<sb::WayCarry> carries;
  std::vector<sb::WayThing> moved;
  sb::BotWeapon gun;
  sb::SoloGun guns[1];
  shooter::MoveWorld solids, unbarred;
  std::vector<int32_t> solid_of;
  int saves_refused = 0;

  SoloHall() {
    gun.bit = 1;
    gun.number = 1;
    gun.name = "rifle";
    gun.curve = sb::WeaponCurve::hitscan;
    gun.range = 2000;
  }

  Thing& add(sb::SoloKind kind, sb::SoloWork work, Vec3f lo, Vec3f hi, const std::string& name,
             const std::string& target = "") {
    Thing t;
    t.kind = kind;
    t.work = work;
    t.lo = lo;
    t.hi = hi;
    t.name = name;
    t.target = target;
    constexpr const char* kSorts[] = {"foe",  "ally", "prize", "lever", "door",
                                      "wall", "lift", "zone",  "exit"};
    t.sort = kSorts[static_cast<size_t>(kind)];
    s.things.push_back(t);
    return s.things.back();
  }
  Thing& foe(Vec3f at, float health, float harm) {
    Thing& t = add(sb::SoloKind::foe, sb::SoloWork::none, at + Vec3f{-16, -16, -24},
                   at + Vec3f{16, 16, 32}, "");
    t.health = health;
    t.harm = harm;
    return t;
  }
  Thing& prize(Vec3f at, sb::SoloGive give, float amount, const std::string& name = "") {
    Thing& t = add(sb::SoloKind::prize, sb::SoloWork::touch, at + Vec3f{-12, -12, -8},
                   at + Vec3f{12, 12, 8}, name);
    t.give = give;
    t.amount = amount;
    return t;
  }

  [[nodiscard]] static bool stops(const Thing& t) {
    using sb::SoloKind;
    using sb::SoloState;
    if (t.kind == SoloKind::door || t.kind == SoloKind::wall)
      return t.state == SoloState::ready || t.state == SoloState::off;
    if (t.kind == SoloKind::lever || t.kind == SoloKind::lift) return true;
    return t.kind == SoloKind::foe && t.health > 0;
  }
  // What his hand, body or gun opens needs no other way.
  [[nodiscard]] bool gives_way(const Thing& t) const {
    if (t.kind != sb::SoloKind::door && t.kind != sb::SoloKind::wall) return false;
    return t.work != sb::SoloWork::none && has(t.needs);
  }
  [[nodiscard]] bool has(const std::string& key) const {
    return key.empty() || std::ranges::find(s.keys, key) != s.keys.end();
  }

  void fill_solids() {
    solids = hall.world;
    unbarred = hall.world;
    solid_of.assign(1, sb::kSoloWalls);
    for (size_t i = 0; i < s.things.size(); i++) {
      const Thing& t = s.things[i];
      if (!stops(t)) continue;
      shooter::Solid b;
      b.kind = shooter::SolidKind::box;
      b.mins = t.lo;
      b.maxs = t.hi;
      solids.solids[solids.count++] = b;
      solid_of.push_back(static_cast<int32_t>(i));
    }
  }

  static int32_t meets(const void* ctx, Vec3f from, Vec3f to) {
    const auto& h = *static_cast<const SoloHall*>(ctx);
    int32_t met = sb::kSoloNobody;
    float share = 1;
    for (int i = 0; i < h.solids.count; i++) {
      shooter::MoveWorld one;
      one.count = 1;
      one.solids[0] = h.solids.solids[i];
      const shooter::HullTrace t = shooter::player_trace(one, from, to, {}, {});
      if (t.startsolid || t.fraction >= share) continue;
      share = t.fraction;
      met = h.solid_of[static_cast<size_t>(i)];
    }
    return met;
  }

  static bool look(void* ctx, sb::SoloView& v) {
    auto& h = *static_cast<SoloHall*>(ctx);
    h.fill_solids();
    h.rows.clear();
    h.zones.clear();
    h.carries.clear();
    h.moved.clear();
    sb::WayWorld& way = h.hall.way;
    // The search's own walls: those that give way are zones, foes are nobody's walls.
    static shooter::MoveWorld shut, open;
    shut = open = h.hall.world;
    for (size_t i = 0; i < h.s.things.size(); i++) {
      const Thing& t = h.s.things[i];
      const auto id = static_cast<int32_t>(i);
      sb::SoloThing r;
      r.id = id;
      r.kind = t.kind;
      r.work = t.work;
      r.state = t.state;
      r.lo = t.lo;
      r.hi = t.hi;
      r.mark = (t.lo + t.hi) * 0.5f;
      r.health = t.health;
      r.name = t.name;
      r.target = t.target;
      r.needs = h.has(t.needs) ? std::string_view{} : std::string_view(t.needs);
      r.sort = t.sort;
      r.give = t.give;
      r.amount = t.amount;
      r.gun = 1;
      r.keep_off = t.keep_off;
      r.awake = true;
      h.rows.push_back(r);
      if (t.kind == sb::SoloKind::lift) {
        // From where it rests, wherever it is; up there and still it is a floor.
        const Vec3f in{16, 16, 0};
        const float top = t.hi.z - t.amount;
        h.carries.push_back({Vec3f{t.lo.x, t.lo.y, top} + in, Vec3f{t.hi.x, t.hi.y, top + 40} - in,
                             Vec3f{t.hi.x + 20, (t.lo.y + t.hi.y) * 0.5f, top + t.rise + 24}, 3,
                             id});
        if (t.state != sb::SoloState::done) continue;
        shooter::Solid b;
        b.kind = shooter::SolidKind::box;
        b.mins = t.lo;
        b.maxs = t.hi;
        shut.solids[shut.count++] = open.solids[open.count++] = b;
        continue;
      }
      if (t.kind == sb::SoloKind::foe || !stops(t)) continue;
      const bool gives = h.gives_way(t);
      if (t.kind == sb::SoloKind::door || t.kind == sb::SoloKind::wall)
        h.zones.push_back({t.lo, t.hi, gives ? 1.f : 0.f, id,
                           gives ? sb::WayZoneKind::open : sb::WayZoneKind::bar});
      h.moved.push_back({id, t.lo, t.hi, gives ? 1 : 0});
      shooter::Solid b;
      b.kind = shooter::SolidKind::box;
      b.mins = t.lo;
      b.maxs = t.hi;
      if (!gives) shut.solids[shut.count++] = b;
      if (t.kind == sb::SoloKind::lever) open.solids[open.count++] = b;
    }
    way.world = &shut;
    way.unbarred = &open;
    v.now = h.s.now;
    v.way = way.level();
    v.way.zones = h.zones;
    v.way.carries = h.carries;
    v.way.things = h.moved;
    v.body = way.body;
    for (sb::SoloThing& r : h.rows)
      if (r.kind == sb::SoloKind::lever) r.mark = sb::solo_open_side(v.way, r.lo, r.hi);
    v.things = h.rows;
    h.guns[0] = {&h.gun, h.s.in_it + h.s.spare, h.s.in_it, 8};
    v.guns = h.guns;
    v.ctx = &h;
    v.meets = meets;
    sb::SoloSelf& me = v.me;
    me = {};
    me.at = h.s.me.origin;
    me.velocity = h.s.me.velocity;
    me.yaw = h.s.me.angles.y;
    me.pitch = h.s.me.angles.x;
    me.health = h.s.health;
    me.armour = h.s.armour;
    me.ground = h.s.me.ground >= 0;
    me.water = h.s.me.waterlevel >= 2;
    me.dead = h.s.health <= 0;
    me.loading = h.s.loaded_at >= 0;
    me.gun = 1;
    if (h.s.me.ground > 0) me.on = h.solid_of[static_cast<size_t>(h.s.me.ground)];
    return true;
  }

  void call(const std::string& name) {
    if (name.empty()) return;
    for (size_t i = 0; i < s.things.size(); i++) {
      Thing& t = s.things[i];
      if (t.name != name || --t.waits_for > 0) continue;
      if (t.state == sb::SoloState::off)
        t.state = sb::SoloState::ready;
      else if (t.kind == sb::SoloKind::door || t.kind == sb::SoloKind::wall)
        t.state = sb::SoloState::done;
      else if (t.kind == sb::SoloKind::zone)
        call(t.target);
    }
  }
  void work(Thing& t) {
    if (t.state != sb::SoloState::ready || !has(t.needs)) return;
    t.worked++;
    t.state = t.rests > 0 ? sb::SoloState::going : sb::SoloState::done;
    t.until = s.now + static_cast<double>(t.rests);
    call(t.target);
  }

  [[nodiscard]] bool against(const Thing& t, float spare) const {
    const Vec3f lo = s.me.origin + hall.way.body.mins, hi = s.me.origin + hall.way.body.maxs;
    for (int k = 0; k < 3; k++)
      if (lo[k] > t.hi[k] + spare || hi[k] < t.lo[k] - spare) return false;
    return true;
  }

  static bool play(void* ctx, const sb::SoloKeys& keys, int msec) {
    auto& h = *static_cast<SoloHall*>(ctx);
    All& s = h.s;
    const float tick = static_cast<float>(msec) * 0.001f;
    s.now += static_cast<double>(tick);
    if (s.health <= 0) return true;
    h.fill_solids();
    shooter::player_move(s.me, sb::way_command(keys, h.hall.way.body, msec), h.hall.move, h.solids);
    const Vec3f eye = s.me.origin + Vec3f{0, 0, 22};
    const Vec3f ahead = shooter::angle_vectors({keys.pitch, keys.yaw, 0}).forward;
    // The gun: ten shots a second, twelve of harm each, a second and a half to load.
    if (s.loaded_at >= 0 && s.now >= s.loaded_at) {
      const float more = std::min(8 - s.in_it, s.spare);
      s.in_it += more;
      s.spare -= more;
      s.loaded_at = -1;
    }
    if (s.loaded_at < 0 && s.spare > 0 && (keys.reload || (s.in_it == 0 && keys.fire)))
      s.loaded_at = s.now + 1.5;
    if (keys.fire && s.loaded_at < 0 && s.in_it >= 1 && s.now >= s.fires_at) {
      s.in_it--;
      s.fires_at = s.now + 0.1;
      const int32_t met = meets(&h, eye, eye + ahead * 2000);
      if (met >= 0) {
        Thing& t = s.things[static_cast<size_t>(met)];
        if (t.kind == sb::SoloKind::foe) {
          if (!t.proof) t.health -= 12;
          if (t.health <= 0) h.call(t.target);
        } else if (t.work == sb::SoloWork::shot) {
          h.work(t);
        }
      }
    }
    if (keys.use && !s.use_down) {
      const int32_t met = meets(&h, eye, eye + ahead * 70);
      if (met >= 0 && s.things[static_cast<size_t>(met)].work == sb::SoloWork::hand)
        h.work(s.things[static_cast<size_t>(met)]);
    }
    s.use_down = keys.use;
    for (size_t i = 0; i < s.things.size(); i++) {
      Thing& t = s.things[i];
      if (t.state == sb::SoloState::going && t.kind != sb::SoloKind::lift && s.now >= t.until)
        t.state = sb::SoloState::ready;
      if (t.kind == sb::SoloKind::foe && t.health > 0) {
        const Vec3f middle = (t.lo + t.hi) * 0.5f;
        Vec3f to = s.me.origin - middle;
        const float far = shooter::length(to);
        const bool sees = meets(&h, middle + Vec3f{0, 0, 22}, eye) == static_cast<int32_t>(i) ||
                          meets(&h, eye, middle) == static_cast<int32_t>(i);
        if (sees && (t.keep_off == 0 || far < 60)) s.health -= t.harm * tick;
        if (sees && t.keep_off > 0 && far > 50) {
          to.z = 0;
          shooter::normalize(to);
          t.lo = t.lo + to * (150 * tick);
          t.hi = t.hi + to * (150 * tick);
        }
      } else if (t.kind == sb::SoloKind::exit) {
        if (t.state == sb::SoloState::ready && h.against(t, 0)) s.out = true;
      } else if (t.kind == sb::SoloKind::prize) {
        if (t.state != sb::SoloState::ready || !h.against(t, 0)) continue;
        if (t.give == sb::SoloGive::health) {
          if (s.health >= 100) continue;
          s.health = std::min(100.f, s.health + t.amount);
        }
        if (t.give == sb::SoloGive::key) s.keys.push_back(t.name);
        if (t.give == sb::SoloGive::rounds) s.spare += t.amount;
        t.state = sb::SoloState::gone;
      } else if (t.kind == sb::SoloKind::lift) {
        // Up as soon as he stands on it, there for two seconds, and down again.
        const float speed = 100 * tick;
        const bool on = s.me.ground > 0 &&
                        h.solid_of[static_cast<size_t>(s.me.ground)] == static_cast<int32_t>(i);
        if (t.state == sb::SoloState::ready && on) t.state = sb::SoloState::going;
        if (t.state == sb::SoloState::done && s.now >= t.until) {
          t.worked = 2;
          t.state = sb::SoloState::going;
        }
        if (t.state != sb::SoloState::going) continue;
        const bool down = t.worked == 2;
        const float by = down ? -speed : speed;
        t.lo.z += by;
        t.hi.z += by;
        if (on) s.me.origin.z += by;
        t.amount += by;
        if (!down && t.amount >= t.rise) {
          t.state = sb::SoloState::done;
          t.until = s.now + 2;
        } else if (down && t.amount <= 0) {
          t.worked = 0;
          t.state = sb::SoloState::ready;
        }
      } else if (t.work == sb::SoloWork::touch && h.against(t, 1)) {
        h.work(t);
      }
    }
    return true;
  }

  static bool save(void* ctx, std::vector<uint8_t>& out) {
    auto& h = *static_cast<SoloHall*>(ctx);
    const auto n = static_cast<uint32_t>(h.kept.size());
    h.kept.push_back(h.s);
    out.assign({static_cast<uint8_t>(n), static_cast<uint8_t>(n >> 8)});
    return true;
  }
  static bool load(void* ctx, const std::vector<uint8_t>& from) {
    auto& h = *static_cast<SoloHall*>(ctx);
    h.s = h.kept[from[0] | static_cast<size_t>(from[1]) << 8];
    return true;
  }
  static sb::SoloEnd end(void* ctx) {
    return static_cast<SoloHall*>(ctx)->s.out ? sb::SoloEnd::out : sb::SoloEnd::plays_on;
  }

  void start(Vec3f at, float yaw = 0) {
    hall.build();
    s.me.origin = at;
    s.me.angles.y = yaw;
    s.me.maxspeed = hall.move.maxspeed;
  }
  sb::SoloHost host() { return {this, look, play, save, load, end, nullptr}; }
  sb::SoloReport run(const char* steps = "", sb::SoloRules rules = {}) {
    sb::SoloPlan plan;
    std::string error;
    CHECK_MSG(sb::solo_plan(steps, &plan, &error), error);
    return sb::solo_run(host(), plan, rules);
  }
};

}  // namespace ge::tests
