// THE LIGHT LEANED ON ITS LAMPS. Where a field is held to a painted lightmap, much of a room's
// light is soft light from all round: what no lamp explains, and what the walls give back. A figure
// takes one lamp's light away and all of that stays, so its shadow is faint. Here the lamps at each
// spot take over the soft light they can stand in for: the spot is as bright and of the hue it was,
// and what stands in a lamp's way throws a darker shadow. A spot no lamp reaches keeps its soft
// light.
//
// It changes a finished field and costs the frame nothing. The field kept on disk stays as solved.
//
// ge:summary The living light leaned on its lamps: rooms as bright, figures' shadows clearer
// ge:keywords bsp brush living-light lean_on_lamps r_living_shadows soft-light figure-shadow faint
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#pragma once

#include "bake/scene.hpp"
#include "relight/field.hpp"

namespace ge::brush {

// `share` 0..1: how much of the soft light the lamps can stand in for they take (0: nothing
// changes, bit for bit).
void lean_on_lamps(relight::Field& field, const bake::Scene& scene, double share);

}  // namespace ge::brush
