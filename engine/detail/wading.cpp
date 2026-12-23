// Who wades, the rings they leave, the squares drawn for them and a ring's picture.
//
// ge:summary Defines the wading step, the squares it gives and a left ring's mask
// ge:keywords detail wade wading ripple ring swell pool mask
// ge:skill detail water
// ge:test tests/detail_wading_test.cpp
#include "detail/wading.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/noise.hpp"

namespace ge::detail {
namespace {

void leave_ring(WadeRings& r, WadeRings::Known& who) {
  who.last = who.at;
  who.last_s = r.now_s;
  if (r.pool.empty()) return;
  // A free slot's serial is 0, so the lowest is a free one or else the oldest.
  auto slot = std::ranges::min_element(r.pool, {}, &WadeRings::Left::serial);
  *slot = {who.at, r.now_s, ++r.serial};
}

}  // namespace

double swell_at(const Swell& s, double now_s) {
  const double turns = s.period_s > 0 ? now_s / s.period_s + s.ahead : s.ahead;
  return s.mean + s.swing * core::libm::sin((turns - std::floor(turns)) * core::kTau);
}

void reset_wading(WadeRings& rings, uint32_t most) {
  rings.pool.assign(most, {});
  rings.known.clear();
  rings.serial = 0;
  rings.frame = 0;
  rings.now_s = 0;
}

void step_wading(WadeRings& rings, const WadeLaw& law, const WadeWater& water,
                 std::span<const Wader> bodies, double now_s) {
  if (now_s < rings.now_s) reset_wading(rings, static_cast<uint32_t>(rings.pool.size()));
  rings.now_s = now_s;
  ++rings.frame;
  for (WadeRings::Left& ring : rings.pool)
    if (ring.serial != 0 && now_s - ring.born >= law.left.life_s) ring.serial = 0;
  const bool leaves = law.left.life_s > 0;
  for (const Wader& body : bodies) {
    double y = 0;
    if (!water.surface(water.ctx, body.head, body.soles, &y)) continue;
    const Vec3 at{body.soles.x, y, body.soles.z};
    auto who = std::ranges::find(rings.known, body.key, &WadeRings::Known::key);
    if (who == rings.known.end()) {
      rings.known.push_back({body.key, at, at, now_s, rings.frame});
      if (leaves) leave_ring(rings, rings.known.back());
      continue;
    }
    who->at = at;
    who->frame = rings.frame;
    const bool far = length(sub(at, who->last)) >= law.left.every_m;
    if (leaves && (far || now_s - who->last_s >= law.left.every_s)) leave_ring(rings, *who);
  }
  std::erase_if(rings.known, [&](const WadeRings::Known& k) { return k.frame != rings.frame; });
}

void wade_quads(const WadeRings& rings, const WadeLaw& law, std::vector<WadeQuad>& out) {
  if (law.with.half_m > 0) {
    const double size = swell_at(law.with.size, rings.now_s);
    const double light = swell_at(law.with.light, rings.now_s);
    const size_t n = std::min<size_t>(rings.known.size(), law.with.most);
    for (size_t i = 0; i < n; ++i)
      out.push_back({rings.known[i].at, law.with.half_m, size, light, law.with.cover, 0, true});
  }
  for (const WadeRings::Left& ring : rings.pool) {
    if (ring.serial == 0) continue;
    const double age = (rings.now_s - ring.born) / law.left.life_s;
    if (age >= 1) continue;
    const double half = law.left.from_m + (law.left.to_m - law.left.from_m) * age;
    const double left = 1 - age;
    out.push_back(
        {ring.at, half, 1, law.left.light, law.left.cover * left * left, ring.serial, false});
  }
}

double ring_mask(uint32_t variant, double u, double v) {
  const double x = 2 * u - 1, y = 2 * v - 1;
  const double r = std::sqrt(x * x + y * y);
  if (r >= 1 || r < 1e-6) return 0;
  // Noise read round the circle, so the breaks close on themselves.
  const double cx = 3 * x / r, cy = 3 * y / r;
  const double seed = 911 + (variant % 64) * 7;
  const double waver = 0.05 * (core::value_noise(cx, cy, 1.5, seed) - 0.5);
  const double whole = 0.35 + 0.65 * ramp(0.3, 0.6, core::value_noise(cx, cy, 0.9, seed + 3));
  const auto crest = [&](double at, double wide) {
    const double d = std::fabs(r - at - waver);
    return ramp(wide, 0, d);
  };
  return whole * std::max(crest(0.86, 0.09), 0.5 * crest(0.6, 0.08));
}

}  // namespace ge::detail
