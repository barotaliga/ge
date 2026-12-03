// CLIP HULLS: the tree of planes a world, a door or a box is swept through, the contents at a
// point, and the line trace that finds where a segment first passes into solid.
//
// A hull is `planes` (a normal, a dist and a type: 0, 1, 2 when the normal is exactly +x, +y,
// +z, else 3) and `nodes` (a plane and two children). A child is a node index, or a leaf: a
// negative contents number (`kContents*`). A point goes to the FRONT child when
// `normal . p - dist >= 0`, to the back child otherwise. A world keeps three hulls: hull 0 for
// points, hull 1 for the player's box (-16, -16, -24)..(16, 16, 32), hull 2 for large boxes; a
// box hull (`BoxHull`) is six axial planes built on the fly for a box grown by the mover's box.
//
// TWO WALKS OF ONE TREE, one per host (porting notes: movement.md § Clip hulls, frame-move.md
// § The original trace), which differ only where an impact's split lands within 1/32 of another
// plane, as at a slope meeting a wall:
//
// THE NETWORKED WALK (`trace_hull`: the arena host and the predicted move). Where the segment
// straddles a node's plane it splits ON it at `clamp(t1 / (t1 - t2), 0, 1)` in float, traces the
// part on the start's side first, then the far part. An IMPACT is a near part that ended in the
// open and a far part that is solid: the plane faces the near side and the end point is placed
// 1/32 unit back toward the start within that split's segment. A trace whose first leaf is solid
// STARTED IN SOLID; one that never reached an open or liquid leaf is ALL SOLID, ends at its start
// with fraction 1, and may still leave the solid. Held by tests/golden/shooter_recording.txt.
//
// THE ORIGINAL WALK (`trace_hull_original`: the campaign host, and the original move's own traces
// on the arena host). Every split already stands 1/32 back on the start's side (`(t1 -+ 1/32) /
// (t1 - t2)`, clamped); the near part is traced to it, then, when that point is not solid by the
// far child, the far part FROM it (never from the plane). An impact is a split point solid by
// the far child after some open or liquid leaf: the plane faces the near side, and the end point
// steps back by 0.1 of the split's segment while it is solid by the whole hull
// (`HullTrace::backups`). Any solid leaf reached sets STARTED IN SOLID; an ALL SOLID trace keeps
// fraction 1 with the end point at the segment's end. Held by tests/golden/shooter_hulltrace.txt
// and shooter_framemove.txt.
//
// Both are pure and allocation-free; the recursion is as deep as the tree.
//
// ge:summary Clip hulls: planes and nodes, point contents, the box hull, the hull line trace
// ge:keywords clip-hull hull clipnode plane contents point-contents box-hull trace line-trace
// ge:keywords startsolid allsolid inopen inwater fraction impact dist-epsilon solid water
// ge:keywords slime lava trace_hull point_contents contents_cells contents-grid
// ge:skill shooter
// ge:test tests/shooter_hull_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"

namespace ge::shooter {

// The format's contents numbers. "Water or worse" is a number of kContentsWater or less.
constexpr int kContentsEmpty = -1;
constexpr int kContentsSolid = -2;
constexpr int kContentsWater = -3;
constexpr int kContentsSlime = -4;
constexpr int kContentsLava = -5;
constexpr int kContentsCurrent0 = -9;      // the six currents: 0, 90, 180, 270 degrees,
constexpr int kContentsCurrentDown = -14;  // up and down

// How far back toward the start an impact's end point is placed, units.
constexpr float kDistEpsilon = 0.03125f;

struct Plane {
  Vec3f normal;
  float dist = 0;
  uint8_t type = 3;  // 0, 1, 2: the normal is exactly +x, +y, +z; 3 otherwise
};

// The type a plane with this normal takes.
uint8_t plane_type(Vec3f normal);

struct ClipNode {
  int32_t plane = 0;
  int32_t children[2] = {kContentsEmpty, kContentsEmpty};  // [0] front, [1] back
};

// A view of a hull's arrays; the arrays belong to whoever built it (a map, `BoxHull`,
// brush_hull.hpp).
struct ContentsCells;

struct Hull {
  const Plane* planes = nullptr;
  const ClipNode* nodes = nullptr;
  int32_t first_node = 0;
  int32_t last_node = -1;
  // The contents by cubes (`contents_cells`); null: every point walks the tree. Owned, like the
  // arrays, by whoever built the hull.
  const ContentsCells* cells = nullptr;
};

// The leaf a point falls into: its contents number.
int point_contents(const Hull& hull, Vec3f p);

struct HullTrace {
  bool allsolid = true;       // never reached an open or liquid leaf
  bool startsolid = false;    // the first leaf reached was solid
  bool inopen = false;        // passed through an empty leaf
  bool inwater = false;       // passed through a liquid leaf
  float fraction = 1;         // share of the segment travelled before the impact
  Vec3f endpos;               // where the segment stops (the start when all solid)
  Plane plane;                // the plane hit, facing the start's side
  int ent = -1;               // which solid of a move's list (the mover fills it; -1 none)
  int backups = 0;            // the impact's 0.1 steps back out of solid (feeds no rule)
  int32_t brush_bits = 0;     // a brush map's hit brush's or patch's contents bits (0 a hull's)
  int32_t surface_flags = 0;  // and the surface flags of the side or the patch hit (0 a hull's)
};

// Sweeps the segment p1 -> p2 (in the hull's own space) through the hull: the networked walk, and
// the original.
HullTrace trace_hull(const Hull& hull, Vec3f p1, Vec3f p2);
HullTrace trace_hull_original(const Hull& hull, Vec3f p1, Vec3f p2);

// THE SIX-PLANE BOX HULL of a box (mins, maxs): planes +x at maxs.x and mins.x, +y at maxs.y and
// mins.y, +z at maxs.z and mins.z; node i uses plane i; an even node's front child is empty and
// its back child the next node, an odd node's back child is empty and its front child the next
// node, and the last node's front child is solid. So a point is solid when mins <= p < maxs on
// every axis.
struct BoxHull {
  Plane planes[6];
  ClipNode nodes[6];

  Hull hull() const { return {planes, nodes, 0, 5}; }
};
BoxHull make_box_hull(Vec3f mins, Vec3f maxs);

// THE CONTENTS BY CUBES: a grid of cubes over a hull's extent, each holding the one contents
// number every point in it (and within a unit of it) falls into, or 0 where the cube's points
// fall into leaves of more than one. Found once by walking the tree with each cube's box: a box
// wholly on one side of a plane goes down that side alone, else both. `point_contents` answers a
// point in a cube of one contents without its walk down the tree, with the same number. A point
// off the grid is 0 (walk).
struct ContentsCells {
  Vec3f lo;                // the grid's low corner
  float cell = 32;         // a cube's side, units
  int32_t n[3] = {};       // cubes along x, y, z
  std::vector<int8_t> at;  // x fastest, then y, then z

  int contents(Vec3f p) const;
};
// The grid over `mins`..`maxs` (the hull's space) in cubes of `cell` units, grown by one cube a
// side; a huge extent takes bigger cubes.
ContentsCells contents_cells(const Hull& hull, Vec3f mins, Vec3f maxs, float cell = 16);
// The same grid with every cube walked down from the head on its own: what `contents_cells`
// answers by halving ranges of cubes, kept to hold it to (tests/shooter_hull_test.cpp).
ContentsCells contents_cells_by_cube(const Hull& hull, Vec3f mins, Vec3f maxs, float cell = 16);

}  // namespace ge::shooter
