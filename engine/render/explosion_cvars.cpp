// ge:summary The explosions' smoke setting registered: its words, its range, its default
// ge:keywords render explosion smoke cvar r_explosions_smoke_speed register
// ge:skill render
// ge:test tests/render_explosion_test.cpp
#include "render/explosion_cvars.hpp"

#include "console/cvar.hpp"
#include "render/explosion.hpp"

namespace ge::render {

console::Cvar& add_blast_cvars(console::Cvars& cvars, double& speed, uint32_t extra) {
  return cvars.bind(
      {.name = "r_explosions_smoke_speed",
       .fallback = "1",
       .flags = extra,
       .help = "How fast the smoke clears after an explosion. Raise it to see through "
               "a fight sooner, lower it to let the smoke hang.",
       .kind = console::CvarKind::number,
       .min = kSmokeSpeedMin,
       .max = kSmokeSpeedMax,
       .values = "1: as each explosion was made (the default); 2: gone in half the "
                 "time; 0.5: hangs twice as long",
       .related = "r_explosions"},
      &speed);
}

}  // namespace ge::render
