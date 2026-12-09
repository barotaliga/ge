// A BOT MAP BUILT FROM A MAP FILE, ITS SECOND STEP: THE AREAS (M83c phase 2). The space
// (q3_botmap_space.hpp) is a tree whose open leaves are the places a player's box fits; a bot map
// (q3_aas.hpp) is those places as convex areas with faces, settings and a tree that finds them.
//
// - **Areas from leaves**: each open leaf an area, each portal of one a face. A face onto solid is
//   a wall, and a floor when it faces up more steeply than a player can stand (0.7); a face from a
//   liquid into open air is the liquid's top.
// - **Ladder faces**: a face onto solid near upright whose middle a standing box at it would touch
//   a ladder brush with (a version 38 map's) is a ladder face, and its area a ladder area.
// - **Floors kept apart from drops**: an area that has both a floor and an opening below it (a
//   face down into another area) is cut by an upright plane through an edge of one of them that
//   leaves the floor on one side and the opening on the other, the cut that splits fewest faces
//   (and fewest floors) taken, again until none is left. A bot standing in an area so stands on
//   its floor, and walks off it only through a face.
// - **Areas joined**: two areas sharing a face join when they fit the same boxes, hold the same,
//   their union stays convex (no corner of one more than 0.3 behind a face of the other), and it
//   would not put a floor beside a drop; floored areas first, then all, until none joins.
// - **Faces joined**: two faces of an area on one plane, between the same areas and of one kind,
//   join where their union is convex.
// - **Stored** as the bot map's records: planes in pairs (a plane, then it turned round), corners
//   shared within 0.1, edges shared, faces wound the way the bot map's tests read them, each area's
//   bounds, middle and settings (on the ground, in a liquid, the boxes, what it holds), and the
//   tree with every part that leads to one area (or to solid) folded into it. No ways or clusters
//   yet: a cluster 0 stands in for them.
//
// Each step is a pure function of the space, in a fixed order, so the bot map is the same bytes on
// every machine.
//
// ge:summary A bot map's areas built from its space: leaves to areas, floor cuts, joins, stored
// ge:keywords q3 bot-map aas-build botmap areas gravity-cut area-merge face-merge ground-face
// ge:keywords gap-face q3_botmap_areas q3_aas_bytes m83c ladder-face ladder-area
// ge:skill bots shooter brush
// ge:test tests/shooters_edge_q3_botmap_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_botmap_space.hpp"

namespace shooters_edge::server {

struct Q3BotAreas {
  Q3Aas aas;
  // How it went: the leaves taken as areas, the floor cuts, the areas and faces joined, the faces
  // left out as too small to keep.
  int32_t leaves = 0, cuts = 0, joins = 0, face_joins = 0, tiny = 0;
  // What came out (area 0 and face 0 not counted): floored areas, areas only a ducked box fits,
  // floor faces, areas against a ladder (a version 38 map's).
  int32_t areas = 0, grounded = 0, ducked_only = 0, faces = 0, floors = 0, ladders = 0;
};

// The bot map of `space` into `out` (its checksum `map_checksum`); false with why when the space
// has no open leaf.
bool q3_botmap_areas(const Q3BotSpace& space, int32_t map_checksum, Q3BotAreas& out,
                     std::string& error);

}  // namespace shooters_edge::server
