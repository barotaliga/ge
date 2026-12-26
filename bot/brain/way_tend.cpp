// The breather between fights (way_tend.hpp).
//
// ge:summary The way through's breather: what an item is worth in walking time, and the best one
// ge:keywords way_tend way_tend_worth breather heal between-fights campaign mortal
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_tend_test.cpp
#include "bot/brain/way_tend.hpp"

#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/heal_run.hpp"
#include "bot/brain/way_gates.hpp"
#include "bot/brain/way_parts.hpp"

namespace ge::shooterbots {

using fighter_parts::health_part;
using fighter_parts::item_lies;
using fighter_parts::item_value;

namespace {

constexpr double kDying_s = 60, kWeak_s = 40, kHurt_s = 15,
                 kScratch_s = 3;                      // walks to a health box
constexpr float kDying = 40, kWeak = 60, kHurt = 80;  // with less health and armour than this
constexpr double kMega_s = 15, kArmour_s = 10, kGun_s = 12, kAmmo_s = 5;
constexpr double kFallNoted_s = 3;  // a fall is his way's this long after he was last on it
constexpr float kFalling = 350;     // and at least this fast, units/s: 80 units down
constexpr int kFallsLeft = 2;       // an item fallen on the way to this often is left
constexpr int kStartsLeft = 8;      // and one he has set out for this often and never come to
constexpr double kUnseen = 2;       // a second's walk where he has not been: this many more
constexpr double kKept = 1.5;       // the one he is on its way to: worth this much more

double health_worth(const ItemSpot& it, const Stats& now) {
  const float has = heal_strength(now);  // (much armour over little health is weak all the same)
  if (now.health >= 100) return 0;
  if (has < kDying) return kDying_s * health_part(it);
  if (has < kWeak) return kWeak_s * health_part(it);
  if (has < kHurt) return kHurt_s * health_part(it);
  return now.health + it.amount <= 100 ? kScratch_s : 0;  // none of it wasted
}

double ammo_worth(const ItemSpot& it, const Stats& now) {
  const BotArsenal& arsenal = *now.arsenal;
  const int a = arsenal.item_ammo ? arsenal.item_ammo(it.kind) : -1;
  if (a < 0 || a >= arsenal.ammo_count || now.ammo[a] >= arsenal.short_of[a]) return 0;
  for (const BotWeapon& gun : arsenal.weapons)
    if (gun.ammo == a && (now.items & gun.bit) != 0) return kAmmo_s;
  return 0;
}

}  // namespace

double way_tend_walk(const WayThrough& w, int32_t node) {
  double walk = w.search.cost(node);
  for (int32_t n = node, p = w.search.prev(n); p >= 0; n = p, p = w.search.prev(n))
    if (!w.seen[static_cast<size_t>(n)]) walk += kUnseen * (w.search.cost(n) - w.search.cost(p));
  return walk;
}

void way_tend_fall(WayThrough& w, float up_speed, double t) {
  const auto e = static_cast<size_t>(w.tend_last);
  if (w.tend_last < 0 || e >= w.tend_falls.size() || t - w.tend_last_at > kFallNoted_s) return;
  if (up_speed > -kFalling) return;
  w.tend_last = -1;
  if (++w.tend_falls[e] < kFallsLeft) return;
  w.arm_left[e] = 1;
  w.stats.given_up++;
}

bool way_tend_start(WayThrough& w, int ent) {
  const auto e = static_cast<size_t>(ent);
  return e >= w.tend_starts.size() || ++w.tend_starts[e] <= kStartsLeft;
}

double way_tend_worth(const ItemSpot& it, const Stats& now) {
  switch (it.kind) {
    case ItemKind::health:
      return health_worth(it, now);
    case ItemKind::mega:
      return now.health <= 100 ? kMega_s : 0;
    case ItemKind::armor1:
    case ItemKind::armor2:
    case ItemKind::armor3:
      return item_value(it, now) > 0 ? kArmour_s : 0;
    case ItemKind::weapon:
      return (now.items & it.weapon) == 0 ? kGun_s : 0;
    default:
      return ammo_worth(it, now);
  }
}

int32_t way_tend(WayThrough& w, const Fighter& f, const BotView& s, const Stats& now, double t,
                 const std::function<bool(int32_t)>& reach) {
  const int was = w.tend_ent;
  const double tick = w.tend_tick;
  w.tend_ent = -1;
  w.tend_tick = t;
  if (f.mode != FightMode::roam) return -1;
  const ItemSpot* best = nullptr;
  double best_part = 1;  // the walk, as a part of what the item is worth
  for (const ItemSpot& it : f.items) {
    if (!item_lies(s, it) || !reach(it.node)) continue;
    const auto e = static_cast<size_t>(it.ent);
    if (e < w.arm_left.size() && w.arm_left[e] != 0) continue;
    const double worth = way_tend_worth(it, now) * (it.ent == was ? kKept : 1);
    if (worth <= 0 || w.search.cost(it.node) >= worth * best_part) continue;
    const double walk = way_tend_walk(w, it.node);
    if (walk >= worth * best_part) continue;
    // Nothing he could do without is worth a leap over lava (e3m3's cells, up past its lava).
    if (const NavGraph* g = f.bot.pilot.pilot.g; g != nullptr && way_leaps_harm(w, *g, it.node))
      continue;
    best = &it;
    best_part = walk / worth;
  }
  if (best == nullptr) return -1;
  if (const auto e = static_cast<size_t>(best->ent); e < w.arm_spent.size()) {
    // A fight that breaks off his walk each time stops its clock, so the starts are counted too.
    if (best->ent == was) w.arm_spent[e] += t - tick;
    if (w.arm_spent[e] > kWayGiveUp_s + 2 * w.search.cost(best->node) ||
        (best->ent != was && !way_tend_start(w, best->ent))) {
      w.arm_left[e] = 1;
      w.stats.given_up++;
      return -1;
    }
  }
  w.tend_ent = w.tend_last = best->ent;
  w.tend_last_at = t;
  return best->node;
}

}  // namespace ge::shooterbots
