// THE HELD WEAPON'S LIGHT AS ITS WALLS'. The modern look multiplies a map's own light with the
// walls' painted colours in the display's values (brush/app/bsp_draw.hpp's `painted_light`), so a
// wall in half light shows half its colour and one in a tenth of it next to nothing. The gun
// multiplies its light as light is, where a tenth still shows a third: taken as it is, it stood
// bright in a room whose walls were black. `held_as_walls` turns the light worked out at the grip
// into the light that shows the gun's colour as the walls round it show theirs, a channel at a
// time, so a deep orange lamp is as deep on it.
//
// ge:summary The held weapon's light shown as the walls round it show theirs, dark where they are
// ge:keywords held_as_walls held-weapon view-model-light painted_light dark-room display-values
// ge:keywords painted_gain software_brightest too-bright
// ge:skill render shooter
// ge:test tests/shooters_edge_held_light_test.cpp
#pragma once

#include "viewmodel/light.hpp"

namespace shooters_edge::client {

// THE MOST LIGHT A HELD WEAPON THAT SAYS WHAT IT IS MADE OF SHOWS in the living light, where
// world_models.hpp's kMaterialMost holds it in the painted one: a lamp there throws three to five
// whites on the gun in most rooms, so the lower limit held it at one brightness in all of them.
inline constexpr float kHeldLivingMost = 2.2f;

// How the walls show the map's light: bsp_draw.hpp's `painted_gain` and `software_brightest`.
struct WallLight {
  double gain = 1;         // the light times this first
  bool brightest = false;  // a coloured light shown as bright as its brightest channel
};

// `light` (viewmodel::light_held's, its lights in the view's frame) scaled to what the walls show
// of the light it throws on the grip at `grip` (view, m). Its floor is the caller's.
void held_as_walls(ge::viewmodel::Lighting& light, const float grip[3], const WallLight& walls);

}  // namespace shooters_edge::client
