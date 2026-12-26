// A fight broken off for health (heal_run.hpp).
//
// ge:summary Weak in a campaign's fight: the health box near enough to run for, and holding to it
// ge:keywords heal_run heal weak health-box retreat break-off campaign monster fight
// ge:skill shooterbots bots
// ge:test tests/bot_heal_run_test.cpp
#include "bot/brain/heal_run.hpp"

#include <cmath>

#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/way_parts.hpp"

namespace ge::shooterbots {

using way_parts::dist;

namespace {

constexpr float kWeak = 50, kDying = 30;            // health and armour under this
constexpr float kLowHealth = 35;                    // health alone under this is weak
constexpr double kWeakRun_s = 6, kDyingRun_s = 10;  // and the run he makes for a box then
constexpr double kKnown_s = 3;                      // a foe seen this lately stands where he was
constexpr float kAtTheBox = 120;                    // a foe this near the box has it, units
constexpr float kBeside = 72;                       // and one this near the way there bars it
constexpr float kSameWay = 0.7f;  // the cosine under which box and foe are one way
constexpr float kNearerFoe = 48;  // and that much nearer him at the box, units
constexpr double kHold_s = 12;    // a box not had in this is given up,
constexpr double kTired_s = 15;   // and none run for this long

// Someone he would run into on the way: standing at the box, or beside a node of the way there and
// nearer it than he is, or a monster he runs at to get there, box and monster the same way. One off
// to the side or behind him is run from, however near the box he is.
bool foe_in_the_way(const Fighter& f, const ItemSpot& box, ge::shooter::Vec3f at, double t) {
  const NavGraph& g = *f.bot.pilot.pilot.g;
  for (const Contact& k : f.bot.senses.contacts) {
    if (k.ent < 0 || !ai::known(k.seen) || ai::age(k.seen, t) > kKnown_s) continue;
    const ge::shooter::Vec3f foe{static_cast<float>(k.seen.x), static_cast<float>(k.seen.y),
                                 static_cast<float>(k.seen.z)};
    if (dist(foe, box.at) < kAtTheBox) return true;
    // (bunk1's hall: three small boxes between the guard he had in sight and him, and beside them
    // two more guards waiting for whoever came for one.)
    const ge::shooter::Vec3f to = box.at - at, away = foe - at;
    const float along = to.x * away.x + to.y * away.y;
    if (f.range_fall && dist(foe, box.at) + kNearerFoe < dist(foe, at) &&
        along > kSameWay * dist(box.at, at) * dist(foe, at))
      return true;
    for (int32_t n = box.node; n >= 0; n = f.reach.prev(n)) {
      const ge::shooter::Vec3f node = g.nodes[static_cast<size_t>(n)].origin;
      const float off = dist(foe, node);
      if (off < kBeside && off < dist(at, node)) return true;
    }
  }
  return false;
}

}  // namespace

float heal_strength(const Stats& st) {
  constexpr float kMostShare = 0.9f;
  const float share = std::fmin(std::fmax(st.armortype, 0.f), kMostShare);
  const float bears = std::fmin(st.health / (1 - share), st.health + st.armor);
  return st.health < kLowHealth ? std::fmin(bears, kWeak - 1) : bears;
}

double heal_run_most_s(float strong) {
  return strong < kDying ? kDyingRun_s : strong < kWeak ? kWeakRun_s : 0;
}

int32_t heal_run(Fighter& f, const BotView& s, float strong, ge::shooter::Vec3f at, double t) {
  const double most = heal_run_most_s(strong);
  const int32_t was = f.heal_item;
  f.heal_item = -1;
  if (!f.items_once || most <= 0 || f.reach_at < 0 || t < f.heal_tired_until) return -1;
  double best = most;
  for (size_t i = 0; i < f.items.size(); i++) {
    const ItemSpot& it = f.items[i];
    if ((it.kind != ItemKind::health && it.kind != ItemKind::mega) ||
        !fighter_parts::item_lies(s, it) || !f.reach.reached(it.node) ||
        foe_in_the_way(f, it, at, t))
      continue;
    // The one he is on his way to is kept unless another is clearly nearer.
    const double run = f.reach.cost(it.node) * (static_cast<int32_t>(i) == was ? 0.6 : 1);
    if (run >= most * fighter_parts::health_part(it) || run >= best) continue;
    best = run;
    f.heal_item = static_cast<int32_t>(i);
  }
  if (f.heal_item < 0) return -1;
  if (was < 0) f.heal_since = t;
  if (t - f.heal_since > kHold_s) {
    f.heal_tired_until = t + kTired_s;
    f.heal_item = -1;
  }
  return f.heal_item;
}

}  // namespace ge::shooterbots
