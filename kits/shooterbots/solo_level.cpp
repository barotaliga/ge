// What a single-player level's rows are asked (solo_level.hpp, solo_sense.hpp).
//
// ge:summary Gun rows off an arsenal, a walled-in lever's open side, his distance from a box
// ge:keywords solo gun-rows arsenal open-side mark distance floor step-aside
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_player_test.cpp
#include "shooterbots/solo_level.hpp"

#include <algorithm>
#include <cmath>

#include "shooterbots/solo_sense.hpp"

namespace ge::shooterbots {

size_t solo_guns(const Stats& st, std::span<SoloGun> out) {
  size_t n = 0;
  for (const BotWeapon& w : st.arsenal->weapons) {
    if (n >= out.size() || (st.items & w.bit) == 0) continue;
    SoloGun g;
    g.row = &w;
    g.shots = w.ammo < 0 ? 1 : std::floor(ammo_of(st, w.ammo) / std::max(w.cost, 1.f));
    out[n++] = g;
  }
  return n;
}

Vec3f solo_open_side(const WayLevel& level, Vec3f lo, Vec3f hi) {
  constexpr float kOff = 2;     // beside it
  constexpr float kClear = 24;  // and so far on nothing in the way
  const Vec3f middle = (lo + hi) * 0.5f;
  Vec3f best = middle;
  float widest = 0;
  // Its sides before its top and its foot, the largest first.
  constexpr int kAxis[] = {0, 0, 1, 1, 2, 2};
  for (int side = 0; side < 6; side++) {
    const int k = kAxis[side];
    Vec3f at = middle, on = middle;
    at[k] = side % 2 == 0 ? hi[k] + kOff : lo[k] - kOff;
    on[k] = side % 2 == 0 ? hi[k] + kClear : lo[k] - kClear;
    const Vec3f size = hi - lo;
    const float area = size.x * size.y * size.z / std::max(size[k], 1.f) * (k == 2 ? 0.1f : 1.f);
    if (area <= widest || !level.sweep(level.ctx, at, on, WayPose::point, false).free()) continue;
    best = at;
    widest = area;
  }
  return best;
}

float solo_apart(const SoloView& v, Vec3f lo, Vec3f hi) {
  Vec3f gap;
  for (int k = 0; k < 3; k++)
    gap[k] =
        std::max({lo[k] - (v.me.at[k] + v.body.maxs[k]), v.me.at[k] + v.body.mins[k] - hi[k], 0.f});
  return length(gap);
}

bool solo_touches(const SoloView& v, Vec3f lo, Vec3f hi, float spare) {
  return solo_apart(v, lo, hi) <= spare;
}

bool solo_floor(const SoloView& v, Vec3f dir, float far) {
  constexpr float kDeepest = 56;
  const WayLevel& l = v.way;
  const Vec3f to = mad(v.me.at, far, dir) + Vec3f{0, 0, 1};
  if (!l.sweep(l.ctx, v.me.at + Vec3f{0, 0, 1}, to, WayPose::stand, false).free()) return false;
  const WayTouch down = l.sweep(l.ctx, to, to - Vec3f{0, 0, kDeepest}, WayPose::stand, false);
  if (down.share >= 1 || down.inside) return false;
  return l.liquid(l.ctx, down.at + Vec3f{0, 0, v.body.mins.z + 2}) != WayLiquid::burning;
}

float solo_turned(float degrees) {
  while (degrees > 180) degrees -= 360;
  while (degrees < -180) degrees += 360;
  return degrees;
}

}  // namespace ge::shooterbots
