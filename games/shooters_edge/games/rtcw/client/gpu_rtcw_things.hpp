// RETURN TO CASTLE WOLFENSTEIN'S THINGS AS A FRAME DRAWS THEM: the characters posed with what they
// hold and wear, and the items, missiles and furniture of a level's scene (rtcw_scene.hpp), as
// meshes of the map's own material scene.
//
//   ClientModule-side: load.figures = book.figures; load.listed = book.models;
//   things = client::make_rtcw_things(read);   // the FxModule's `make_things`
//   frame: fx.scene = &scene;
//
// - Every figure the book lists, every weapon and every model it numbers is read once, with its
//   materials, as the world is read. What does not read is not drawn; a look the book has
//   and the read had not is told by `stood_in`, met yet or not.
// - A character's parts are lit at one point, 31 units over its origin, so no seam shows where two
//   parts meet; an item is lit at its own and keeps a little light in the dark.
// - The motion of each character (rtcw_figure_motion.hpp) is kept by its entity.
//
// Not here yet: flames on the burning, blood, a gun's own hands in the view.
//
// ge:summary Return to Castle Wolfenstein's characters, items and furniture as a frame's meshes
// ge:keywords rtcw return-to-castle-wolfenstein things make_rtcw_things figures items models
// ge:keywords placed-mesh world-things client gpu
// ge:skill render
// ge:test tests/rtcw_scene_test.cpp
#pragma once

#include <memory>

#include "shooters_edge/client/figures/fallen.hpp"  // ThingsFrame holds a span of its movers
#include "shooters_edge/client/world/world_things.hpp"

namespace shooters_edge::client {

// Null when the read hands no map or files.
std::unique_ptr<WorldThings> make_rtcw_things(const ThingsRead& read);

}  // namespace shooters_edge::client
