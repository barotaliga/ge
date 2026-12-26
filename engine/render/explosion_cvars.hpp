// THE PLAYER'S SETTING OF THE EXPLOSIONS: `r_explosions_smoke_speed`, how fast the smoke a blast
// leaves clears. A game registers it on its console with the number its blasts read, and gives each
// blast it sets off that number (`Blast::smoke_speed`, render/explosion.hpp).
//
// ge:summary The setting for how fast an explosion's smoke clears, bound to a game's own number
// ge:keywords render explosion smoke cvar r_explosions_smoke_speed dissipate clear fade setting
// ge:keywords add_blast_cvars
// ge:skill render
// ge:test tests/render_explosion_test.cpp
#pragma once

#include <cstdint>

namespace ge::console {
struct Cvar;
class Cvars;
}  // namespace ge::console

namespace ge::render {

// `r_explosions_smoke_speed` bound to `speed` (1 by default), with `extra` flags beside. The
// setting itself comes back for a game that marks it further (held in a classic mode).
console::Cvar& add_blast_cvars(console::Cvars& cvars, double& speed, uint32_t extra = 0);

}  // namespace ge::render
