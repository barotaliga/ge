// CLASSIC ENHANCE'S SETTINGS OVER THE CLASSIC LOOK: every classic-enhance switch (the catalog is
// the classic plugin's, shooters_edge/classic/enhance_switches.hpp), `r_enhance` (all of it at
// once) and the three dear switches' levels (`r_shadows_live_quality`, `r_water_quality`,
// `r_skies_quality`), bound over a game's `Picture`. Registered by a game that links classic
// enhance, after the look's own (`look::add_cvars`); a build without it never registers them and
// sets `Picture::enhance` 0, so the look reads every switch off: the game as its packs have it.
//
// ge:summary Classic enhance's settings bound over the classic look's Picture: switches, r_enhance
// ge:keywords classicenhance cvars settings switches r_enhance quality levels look picture plugin
// ge:skill classicenhance console
#pragma once

#include "console/console.hpp"
#include "shooters_edge/classic/app/look.hpp"

namespace ge::classicenhance {

// Every classic-enhance switch, r_enhance and the three levels over `picture` (it must outlive
// `con`), each default the value `picture` holds now.
void add_look_cvars(ge::console::Console& con, ge::classic::look::Picture& picture);

}  // namespace ge::classicenhance
