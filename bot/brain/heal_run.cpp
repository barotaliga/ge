// A fight broken off for health (heal_run.hpp).
//
// ge:summary Weak in a campaign's fight: the health box near enough to run for, and holding to it
// ge:keywords heal_run heal weak health-box retreat break-off campaign monster fight
// ge:skill shooterbots bots
// ge:test tests/bot_heal_run_test.cpp
#include "bot/brain/heal_run.hpp"

#include <cmath>

#include "bot/brain/way_parts.hpp"

namespace ge::shooterbots {

using way_parts::dist;

namespace {

constexpr float kWeak = 50, kDying = 30;            // health and armour under this
constexpr double kWeakRun_s = 6, kDyingRun_s = 10;  // and the run he makes for a box then
constexpr double kKnown_s = 3;                      // a foe seen this lately stands where he was
constexpr float kAtTheBox = 120;                    // a foe this near the box has it, units
constexpr float kSameWay = 0.6f;                    // the cosine under which he is run past
constexpr double kHold_s = 12;                      // a box not had in this is given up,
constexpr double kTired_s = 15;                     // and none run for this long

// Someone he would run into on the way: standing at the box, or nearer it and in its direction. One
// off to the side or behind him is run from, however near the box he is.
bool foe_in_the_way(const Fighter& f, ge::shooter::Vec3f box, ge::shooter::Vec3f at, double t) {
  const float mine = dist(at, box);
  const float bx = box.x - at.x, by = box.y - at.y;
  for (const Contact& k : f.bot.senses.contacts) {
    if (k.ent < 0 || !ai::known(k.seen) || ai::age(k.seen, t) > kKnown_s) continue;
    const ge::shooter::Vec3f foe{static_cast<float>(k.seen.x), static_cast<float>(k.seen.y),
                                 static_cast<float>(k.seen.z)};
    const float left = dist(foe, box);
    if (left < kAtTheBox) return true;
    const float fx = foe.x - at.x, fy = foe.y - at.y;
    const float along = bx * fx + by * fy;
    const float both = std::sqrt((bx * bx + by * by) * (fx * fx + fy * fy));
    if (left < mine && along > kSameWay * both) return true;
  }
  return false;
}

bool there(const BotView& s, const ItemSpot& it) {
  if (!it.present || it.node < 0 || it.ent < 0 || it.ent >= s.sv.num_edicts) return false;
  const ge::shooter::Edict& d = s.sv.edicts[static_cast<size_t>(it.ent)];
  return !d.free && d.modelindex > 0 && d.solid != ge::shooter::kSolidNot;
}

}  // namespace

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
    if ((it.kind != ItemKind::health && it.kind != ItemKind::mega) || !there(s, it) ||
        !f.reach.reached(it.node) || foe_in_the_way(f, it.at, at, t))
      continue;
    // The one he is on his way to is kept unless another is clearly nearer.
    const double run = f.reach.cost(it.node) * (static_cast<int32_t>(i) == was ? 0.6 : 1);
    if (run >= best) continue;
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
