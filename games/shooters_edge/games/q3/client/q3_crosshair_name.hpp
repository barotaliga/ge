// WHO IS UNDER THE CROSSHAIR in Quake III Arena: the player whose box the line of sight meets
// first, when nothing of the world stands between. The HUD prints that player's name under the
// crosshair while the eye stays on them and for a second after (hud/q3_hud.hpp).
//
// A figure's box is the player's own: 15 units each way round its origin, 24 below it and 32
// above (16 crouched). The viewer's own figure, the dead and anyone invisible are passed over.
// The world is asked one question: whether the line from the eye to where it meets the box is
// clear; with no world to ask, every line is.
//
// ge:summary Quake III Arena: which player the line of sight meets first, for the crosshair's name
// ge:keywords q3 crosshair-name q3_under_crosshair line-of-sight player-box ray-box clear-line
// ge:keywords invisibility crouched aimed-at
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_crosshair_name_test.cpp
#pragma once

#include <functional>

#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"

namespace shooters_edge::client {

inline constexpr float kQ3SightReach = 131072;  // units: how far the line of sight is followed

// Whether nothing solid stands on the line between two points.
using Q3ClearLine = std::function<bool(ge::shooter::Vec3f from, ge::shooter::Vec3f to)>;

// The client whose figure the view from `eye` along `angles` (degrees) meets first, or -1.
// `clear` empty: the world hides nobody.
int q3_under_crosshair(const Q3Scene& scene, ge::shooter::Vec3f eye, ge::shooter::Vec3f angles,
                       const Q3ClearLine& clear);

}  // namespace shooters_edge::client
