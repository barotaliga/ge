// The melt's drops, and its strips put on a draw list.
//
// ge:summary The melt: each strip's drop at a tick, the seeded waits, the strips drawn
// ge:keywords melt strips drop waits walk draw_melt
// ge:skill ui
// ge:test tests/ui_melt_test.cpp
#include "ui/melt.hpp"

#include <algorithm>
#include <cmath>

#include "core/prng.hpp"

namespace ge::ui {

namespace {

// How far a strip has fallen `ticks` whole ticks after it set off.
double fallen(const Melt& melt, uint32_t ticks) {
  if (melt.falls.empty()) return 0;
  double down = 0;
  const auto listed = static_cast<uint32_t>(melt.falls.size());
  for (uint32_t i = 0; i < std::min(ticks, listed); ++i) down += double{melt.falls[i]};
  if (ticks > listed) down += double{melt.falls.back()} * (ticks - listed);
  return down;
}

uint32_t wait_of(const Melt& melt, uint32_t strip) {
  return melt.waits.empty() ? 0 : melt.waits[strip % melt.waits.size()];
}

}  // namespace

std::vector<uint16_t> uneven_waits(uint32_t seed, uint32_t count, uint16_t most) {
  std::vector<uint16_t> out;
  out.reserve(count);
  core::Rng r = core::make_rng(seed);
  int32_t at = core::int_in(r, 0, most);
  for (uint32_t i = 0; i < count; ++i) {
    out.push_back(static_cast<uint16_t>(at));
    at = std::clamp(at + core::int_in(r, -1, 1), 0, int32_t{most});
  }
  return out;
}

uint32_t melt_strips(const Melt& melt) {
  const uint32_t wide = std::max(melt.strip, 1u);
  return (melt.width + wide - 1) / wide;
}

float melt_drop(const Melt& melt, uint32_t strip, double tick) {
  const double since = tick - wait_of(melt, strip);
  if (since <= 0) return 0;
  const double whole = std::floor(std::min(since, 1e6));
  const auto n = static_cast<uint32_t>(whole);
  const double at = fallen(melt, n), part = since - whole;
  const double down = part > 0 ? at + (fallen(melt, n + 1) - at) * part : at;
  return static_cast<float>(std::min(down, static_cast<double>(melt.height)));
}

uint32_t melt_ticks(const Melt& melt) {
  uint32_t wait = 0;
  for (uint32_t s = 0; s < melt_strips(melt); ++s) wait = std::max(wait, wait_of(melt, s));
  uint32_t n = 0;
  double down = 0;
  // A list that never gets there ends with its last fall.
  while (down < melt.height && n < 100000 && !melt.falls.empty()) {
    const size_t i = std::min(size_t{n++}, melt.falls.size() - 1);
    down += double{melt.falls[i]};
  }
  return wait + n;
}

void draw_melt(DrawList& list, const Image& old, const Melt& melt, double tick, const Rect& over) {
  if (old.empty() || melt.width == 0 || melt.height == 0) return;
  const float sx = over.w / static_cast<float>(melt.width);
  const float sy = over.h / static_cast<float>(melt.height);
  const float ux = static_cast<float>(old.width) / over.w;
  const float uy = static_cast<float>(old.height) / over.h;
  const uint32_t wide = std::max(melt.strip, 1u);
  // Every edge on a whole pixel, so two strips side by side leave no seam between them.
  auto edge = [&](uint32_t strip) {
    return std::floor(static_cast<float>(std::min(strip * wide, melt.width)) * sx + 0.5f);
  };
  for (uint32_t s = 0; s < melt_strips(melt); ++s) {
    const float x = edge(s), w = edge(s + 1) - x;
    const float drop = std::floor(melt_drop(melt, s, tick) * sy + 0.5f), left = over.h - drop;
    if (w <= 0 || left <= 0) continue;
    Box box;
    box.rect = {over.x + x, over.y + drop, w, left};
    box.image = &old;
    box.uv = {x * ux, 0, w * ux, left * uy};
    box.nearest = true;
    box.feather = 0;
    list.box(box);
  }
}

}  // namespace ge::ui
