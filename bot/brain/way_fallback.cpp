// Back the way he came: rules in way_fallback.hpp.
//
// ge:summary The trail he leaves, when he steps back along it, where to, and how long he waits
// ge:keywords way_fall_back fall_back_place trail retreat corner monsters
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_fallback_test.cpp
#include "bot/brain/way_fallback.hpp"

#include <algorithm>
#include <vector>

#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/way_parts.hpp"

namespace ge::shooterbots {

using fighter_parts::clear_line;
using fighter_parts::strength;
using way_parts::dist;
using way_parts::say_way;

namespace {

constexpr float kTrailStep = 72;   // a place of the trail this far from the last, units
constexpr size_t kTrailLong = 40;  // and this many of them kept
constexpr float kFoeNear = 1200;   // a monster in sight nearer than this counts
constexpr double kBackWalk_s = 4;  // a place farther back than this walk is not gone to
constexpr float kBackLeast = 96;   // nor one nearer than this: no change of place
constexpr float kLowly = 50;       // with less health and armour than this, one monster is enough
constexpr float kHotLost = 20;     // else several of them and this much lost lately...
constexpr float kForgotten = 8;    // ...of which this much is forgotten a second
constexpr double kQuiet_s = 3;     // no monster in sight this long: on he goes
constexpr double kLongest_s = 14;  // never back longer than this
constexpr double kAgain_s = 5;     // nor again before this long after
constexpr float kEye = 22;
constexpr float kLeapSoon = 400;      // `way_shoot_first`: the jump no further along his way, units
constexpr float kLeapHarm = 32;       // harm this near under the middle of the flight, units
constexpr float kLeapOff = 96;        // he shoots from this far off the lip, units
constexpr float kShootsFar = 200;     // a weapon that reaches further than this shoots
constexpr double kShootNoHarm_s = 8;  // no harm done this long: on he goes
constexpr double kShootAgain_s = 20;  // and waits for none for this long

sh::Vec3f spot_of(const ge::ai::Memory& m) {
  return {static_cast<float>(m.x), static_cast<float>(m.y), static_cast<float>(m.z)};
}

}  // namespace

int32_t fall_back_place(const NavGraph& g, const BotView& s, std::span<const int32_t> trail,
                        sh::Vec3f self, std::span<const sh::Vec3f> foes,
                        const std::function<double(int32_t)>& cost) {
  for (size_t i = trail.size(); i-- > 0;) {
    const sh::Vec3f at = g.nodes[static_cast<size_t>(trail[i])].origin;
    if (dist(at, self) < kBackLeast || cost(trail[i]) > kBackWalk_s) continue;
    const bool seen = std::any_of(foes.begin(), foes.end(), [&](sh::Vec3f eye) {
      return clear_line(s, eye, {at.x, at.y, at.z + kEye});
    });
    if (!seen) return trail[i];
  }
  return -1;
}

bool way_fall_back(WayThrough& w, Fighter& f, const MapNav& nav, const BotView& s, int me,
                   double t) {
  WayThrough::Back& b = w.back;
  const NavGraph& g = nav.graph;
  const sh::Vec3f self = s.sv.edicts[static_cast<size_t>(me)].origin;
  const Stats now = read_stats(s, me, *f.arsenal);
  const float strong = strength(now);
  b.lost = std::max(0.f, b.lost - kForgotten * static_cast<float>(t - b.tick)) +
           std::max(0.f, b.strong - strong);
  b.strong = strong;
  b.tick = t;
  if (now.health <= 0) {
    b = {};
    return false;
  }
  if (b.place < 0 && (b.trail.empty() || dist(b.last, self) >= kTrailStep)) {
    const int32_t n = nav_nearest(g, self);
    if (n >= 0 && !g.nodes[static_cast<size_t>(n)].wet) {
      b.trail.push_back(n);
      if (b.trail.size() > kTrailLong) b.trail.erase(b.trail.begin());
      b.last = self;
    }
  }
  std::vector<sh::Vec3f> foes;
  for (const Contact& c : f.bot.senses.contacts)
    if (c.visible && c.ent >= 0 && dist(spot_of(c.seen), self) < kFoeNear)
      foes.push_back(spot_of(c.seen) + sh::Vec3f{0, 0, kEye});
  if (!foes.empty()) b.quiet_since = t;
  if (b.place >= 0) {
    if (t - b.quiet_since > kQuiet_s || t - b.since > kLongest_s) {
      b.place = -1;
      b.again = t + kAgain_s;
      return false;
    }
    f.objective = b.place;
    return true;
  }
  if (foes.empty() || f.mode != FightMode::fight || t < b.again || b.lost <= 0) return false;
  if (strong >= kLowly && (foes.size() < 2 || b.lost < kHotLost)) return false;
  b.place = fall_back_place(g, s, b.trail, self, foes, [&](int32_t n) { return w.search.cost(n); });
  b.again = t + 1;  // looked for again a second on where there is none
  if (b.place < 0) return false;
  b.since = t;
  w.stats.fallbacks++;
  if (w.log) say_way(w, f, g, s, me, self, b.place, "back the way he came");
  f.objective = b.place;
  return true;
}

int32_t harm_leap(const NavGraph& g, std::span<const int32_t> path, float within) {
  float gone = 0;
  for (size_t i = 0; i + 1 < path.size() && gone <= within; i++) {
    const NavNode& a = g.nodes[static_cast<size_t>(path[i])];
    const sh::Vec3f to = g.nodes[static_cast<size_t>(path[i + 1])].origin;
    for (int32_t li = a.first_link; li < a.first_link + a.links; li++) {
      const NavLink& l = g.links[static_cast<size_t>(li)];
      if (l.to == path[i + 1] && l.kind == NavKind::jump &&
          nav_harm_near(g, (a.origin + to) * 0.5f, kLeapHarm))
        return static_cast<int32_t>(i);
    }
    gone += dist(a.origin, to);
  }
  return -1;
}

int32_t way_shoot_first(WayThrough& w, const Fighter& f, const NavGraph& g, const BotView& s,
                        int me, double t) {
  WayThrough::ShootFirst& first = w.shoot_first;
  if (!w.complete || t < first.again || f.objective < 0 || !w.search.reached(f.objective))
    return -1;
  std::vector<int32_t> path;
  for (int32_t n = f.objective; n >= 0 && path.size() <= g.nodes.size(); n = w.search.prev(n))
    path.push_back(n);
  std::reverse(path.begin(), path.end());
  const int32_t leap = harm_leap(g, path, kLeapSoon);
  if (leap < 0) return -1;
  const Stats now = read_stats(s, me, *f.arsenal);
  const bool shoots = std::ranges::any_of(f.arsenal->weapons, [&](const BotWeapon& bw) {
    return bw.range > kShootsFar && loaded(now, bw);
  });
  if (!shoots) return -1;
  const sh::Vec3f self = s.sv.edicts[static_cast<size_t>(me)].origin;
  int foe = -1;
  sh::Vec3f foe_at;
  for (const Contact& c : f.bot.senses.contacts) {
    if (!c.visible || c.ent < 0 || s.sv.edicts[static_cast<size_t>(c.ent)].health <= 0) continue;
    const sh::Vec3f at = spot_of(c.seen);
    if (dist(at, self) > kFoeNear || (foe >= 0 && dist(at, self) >= dist(foe_at, self))) continue;
    foe = c.ent;
    foe_at = at;
  }
  if (foe < 0) return -1;
  const float health = s.sv.edicts[static_cast<size_t>(foe)].health;
  if (foe != first.ent || health < first.health) {
    first.ent = foe;
    first.since = t;
  }
  first.health = health;
  if (t - first.since > kShootNoHarm_s) {
    first.again = t + kShootAgain_s;
    return -1;
  }
  // The newest place he came by a stride off the lip that sees it; where he is, with none.
  const sh::Vec3f lip = g.nodes[static_cast<size_t>(path[static_cast<size_t>(leap)])].origin;
  for (size_t i = w.back.trail.size(); i-- > 0;) {
    const int32_t n = w.back.trail[i];
    const sh::Vec3f at = g.nodes[static_cast<size_t>(n)].origin;
    if (dist(at, lip) >= kLeapOff && w.search.reached(n) && w.search.cost(n) < kBackWalk_s &&
        clear_line(s, foe_at + sh::Vec3f{0, 0, kEye}, at + sh::Vec3f{0, 0, kEye}))
      return n;
  }
  return path.front();
}

}  // namespace ge::shooterbots
