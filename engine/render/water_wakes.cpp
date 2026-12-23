// A body's wake rings handed to the surface (render/water.hpp's `set_water_wakes`): kept for its
// sheet to set off (render/water_sheet.cpp) and uploaded for the churn over a crater.
//
// ge:summary The water pass's wakes: a body's rings still alive, staged for its sheet and the churn
// ge:keywords render water wake rings churn crater set_water_wakes
// ge:skill render water
// ge:test tests/render_water_sheet_test.cpp
#include <algorithm>
#include <iterator>
#include <vector>

#include "render/water.hpp"

namespace ge::render {

namespace {

// s: how long a crater's churn is drawn (render/water.wgsl's `churn_at`: four of its kChurnLife).
constexpr double kChurned = 4.4;

}  // namespace

void set_water_wakes(gpu::Device& device, Water& water, int index, const water::Wakes& wakes,
                     int body, double now) {
  Water::Slot& slot = water.bodies[static_cast<size_t>(index)];
  // The newest rings of the body's still alive; those whose crater still churns before the rest.
  std::vector<const water::Ring*> alive;
  alive.reserve(size_t{kWaterRings});
  double until = 1e300, churn_until = -1e300;
  for (auto r = wakes.rings.rbegin(); r != wakes.rings.rend() && alive.size() < kWaterRings; ++r) {
    if (r->body != body) continue;
    // A ring done by `now` (its far field faded out at its own life, its crater and jet over)
    // adds nothing anywhere: left out, so nothing loops over it.
    const double life = r->life > 0 ? r->life : wakes.life;
    const double done = r->t0 + std::max(life, water::crater_time(*r));
    if (done <= now) continue;
    until = std::min(until, done);
    if (r->crater > 0) churn_until = std::max(churn_until, r->t0 + kChurned);
    alive.push_back(&*r);
  }
  const auto churns = [&](const water::Ring* r) { return r->crater > 0 && r->t0 + kChurned > now; };
  const auto still = std::stable_partition(alive.begin(), alive.end(), churns);
  const auto churning = static_cast<float>(std::distance(alive.begin(), still));
  slot.alive.clear();
  for (const water::Ring* r : alive) slot.alive.push_back(*r);
  std::vector<float> data;
  data.reserve(alive.size() * 16);
  for (const water::Ring* r : alive) {
    data.insert(
        data.end(),
        {static_cast<float>(r->x), static_cast<float>(r->z), static_cast<float>(r->t0),
         static_cast<float>(r->volume), static_cast<float>(r->size),
         static_cast<float>(r->shortest), static_cast<float>(r->crater),
         static_cast<float>(r->depth), static_cast<float>(r->lean_x), static_cast<float>(r->lean_z),
         static_cast<float>(r->reach), static_cast<float>(r->life), static_cast<float>(r->edge),
         static_cast<float>(wakes.steepest), static_cast<float>(water::crater_time(*r)),
         r == alive.front() ? churning : 0.0f});
  }
  slot.staged.wake[0] = static_cast<float>(alive.size());
  slot.staged.wake[1] = static_cast<float>(wakes.life);
  slot.staged.wake[2] = static_cast<float>(wakes.shortest);
  slot.staged.wake[3] = static_cast<float>(wakes.viscosity);
  slot.rings_until = until;
  slot.churn_until = churn_until;
  slot.rings_body = body;
  if (!data.empty())
    device.queue.WriteBuffer(slot.rings, 0, data.data(), data.size() * sizeof(float));
}

}  // namespace ge::render
