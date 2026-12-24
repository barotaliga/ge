// A body's wake rings handed to the surface (render/water.hpp's `set_water_wakes`): kept for its
// sheet to set off (render/water_sheet.cpp).
//
// ge:summary The water pass's wakes: a body's rings still alive, staged for its sheet
// ge:keywords render water wake rings crater set_water_wakes
// ge:skill render water
// ge:test tests/render_water_sheet_test.cpp
#include <algorithm>
#include <vector>

#include "render/water.hpp"

namespace ge::render {

void set_water_wakes(gpu::Device& /*device*/, Water& water, int index, const water::Wakes& wakes,
                     int body, double now) {
  Water::Slot& slot = water.bodies[static_cast<size_t>(index)];
  // The newest rings of the body's still alive.
  std::vector<const water::Ring*> alive;
  alive.reserve(size_t{kWaterRings});
  double until = 1e300;
  for (auto r = wakes.rings.rbegin(); r != wakes.rings.rend() && alive.size() < kWaterRings; ++r) {
    if (r->body != body) continue;
    // A ring done by `now` (its far field faded out at its own life, its crater and jet over)
    // adds nothing anywhere: left out, so nothing loops over it.
    const double life = r->life > 0 ? r->life : wakes.life;
    const double done = r->t0 + std::max(life, water::crater_time(*r));
    if (done <= now) continue;
    until = std::min(until, done);
    alive.push_back(&*r);
  }
  slot.alive.clear();
  for (const water::Ring* r : alive) slot.alive.push_back(*r);
  slot.staged.wake[0] = static_cast<float>(alive.size());
  slot.staged.wake[1] = static_cast<float>(wakes.life);
  slot.staged.wake[2] = static_cast<float>(wakes.shortest);
  slot.staged.wake[3] = static_cast<float>(wakes.viscosity);
  slot.rings_until = until;
  slot.rings_body = body;
}

}  // namespace ge::render
