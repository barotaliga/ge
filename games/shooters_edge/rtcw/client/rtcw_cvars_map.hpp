// Return to Castle Wolfenstein's settings over the light of its map's picture.
//
//   add_rtcw_map_cvars(c.cvars(), picture.q3fx);   // while the game is the one loaded
//
// THE FRAME IS NOT BRIGHTENED BY DEFAULT. `r_overBrightBits` (1) asks the screen to show the
// finished frame twice as bright, which only a display's own brightness ramp can do, and the game
// leaves that ramp alone unless told otherwise (`r_ignorehwgamma` 1). So the picture is drawn at
// its full light and both of `r_mapOverBrightBits`' doublings go into the map's stored light. A
// material that says its stage is as bright as the light allows is then drawn twice as bright as
// it would be with the ramp in use.
//
// `r_gamma` (1.3) BRIGHTENS THE PICTURES, NOT THE FRAME: every material's picture is made brighter
// as it is read, and the map's stored light, the models' and the fog's colours stay as they are.
//
// THE REST IS ITS GENERATION'S (classic/gen3_map_switches.hpp): what the map is drawn without
// (`r_novis`, `r_nocurves`), what is shown of it (`r_showtris`), its curves and its films.
//
// ge:summary Return to Castle Wolfenstein's map light settings: overbright bits, model light
// ge:keywords rtcw add_rtcw_map_cvars r_overbrightbits r_mapoverbrightbits r_ignorehwgamma
// ge:keywords r_novis r_showtris r_subdivisions r_gamma r_ambientscale r_directedscale
// ge:keywords overbright map-light brightness
// ge:skill console render
// ge:test tests/rtcw_cvars_map_test.cpp
#pragma once

#include "shooters_edge/classic/app/q3_fx_switches.hpp"

namespace ge::console {
class Cvars;
}  // namespace ge::console

namespace shooters_edge::client {

// The settings registered on `v` in the layer now open, bound onto `on`, which starts at its
// defaults (another game's values are dropped). `on` must outlive the settings.
void add_rtcw_map_cvars(ge::console::Cvars& v, ge::classic::Q3FxSwitches& on);

}  // namespace shooters_edge::client
