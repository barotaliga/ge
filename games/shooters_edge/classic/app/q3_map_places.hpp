// WHERE A QUAKE III MAP'S OWN THINGS STAND AT REST, read off its entities: the brush models
// (doors, lifts, buttons) each at its entity's origin, and what stands at its portal surfaces
// (a mirror, or a camera with the way it looks). A game that plays the map moves the first and
// sends the second each frame; a picture of the map with no game running (a lab's, the window
// before a match's first frame) stands them here.
//
//   std::vector<ba::PlacedModel> doors = app::q3_rest_models(map);
//   std::vector<ba::PortalPlace> portals = app::q3_rest_portals(map);
//   view.models = doors;  view.portals = portals;     // material_draw.hpp's MaterialView
//
// A camera's direction is the one a game would send: the nearest of the protocol's 162
// directions, and its roll in 256ths of a turn.
//
// ge:summary A 46 map's brush models and portal cameras at rest, from its entities
// ge:keywords q3 map-places rest brush-model door portal mirror camera misc_portal_surface
// ge:keywords q3_rest_models q3_rest_portals placed-model portal-place entities classic-picture
// ge:skill classic brush
// ge:test tests/classic_q3_map_places_test.cpp
#pragma once

#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/app/material_portal.hpp"
#include "brush/map.hpp"

namespace ge::classic::app {

// Every entity of `map` that names a brush model of its own ("*n", n over 0), at its origin.
std::vector<brush::app::PlacedModel> q3_rest_models(const brush::Map& map);

// Every portal surface entity of `map`: one with no target mirrors; one with a target shows its
// camera's view (the camera aimed at its own target, else by its angle: −1 straight up, −2
// straight down), swaying, spinning or still by its flags.
std::vector<brush::app::PortalPlace> q3_rest_portals(const brush::Map& map);

}  // namespace ge::classic::app
