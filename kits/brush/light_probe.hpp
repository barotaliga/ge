// THE BAKED LIGHT UNDER A POINT: what a map's lightmaps say the floor straight below a point is
// lit by, for whatever stands there and is not part of the map (a held weapon, a model, an item)
// to be lit as the room round it is. The classic way: a ray straight down to the nearest upward
// face of the world model, and that face's lightmap read where the ray met it.
//
// - THE PROBE (`make_light_probe`): the world model's upward faces that carry a lightmap (no sky,
//   no liquid), binned once on a grid seen from above, `kProbeCell` units a cell, so a ray tests
//   only its cell's triangles. A floor with no lightmap whose vertices are lit instead (46: a
//   terrain, a mesh) counts too; one a compiler left white, or that light passes through, does not.
// - ON A FACE (`lightmap_at`): a surface's own lightmap read at a point's lightmap coordinates.
// - THE READ (`light_below`): the highest of those faces under the point within `reach` units,
//   its lightmap coordinates by the triangle's barycentric weights, the first style's luxels
//   blended bilinearly, or the triangle's vertex colours by the same weights; 0..1 a channel (a
//   byte over 255: a map stores both alike).
// - THE TREE'S READ (`light_point`): the classic renderers' own walk, for a picture that must
//   match theirs: a line from the point 2048 units straight down through the world's tree, and
//   at the first node it crosses whose faces hold the crossing inside a face's lightmap extents
//   (the face's polygon is not asked, so a face across the room on the same plane can answer),
//   that face's luxel there, unblended.
//
// ge:summary The baked light on the floor under a point, off the map's lightmaps
// ge:keywords light-probe lightmap light_below make_light_probe floor-light luxel ray-down
// ge:keywords vertex-lit terrain-light lightpoint held-weapon lighting grid bin lightmap_at
// ge:keywords face-light light_point recursive-light-point node-surfaces model-light
// ge:skill brush
// ge:test tests/brush_light_probe_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

inline constexpr float kProbeCell = 128;  // units across a cell of the grid

struct LightProbe {
  float lo[2] = {0, 0};  // the grid's corner, file units (x, y)
  int nx = 0, ny = 0;
  std::vector<uint32_t> start;    // a cell's first entry in `tris`; nx * ny + 1
  std::vector<uint32_t> tris;     // a triangle's first index into Map::indices
  std::vector<int32_t> lightmap;  // its surface's lightmap, one a `tris` entry (-1: its vertices)
};

// The probe over `map`'s world model (an empty one when the map stores no light).
LightProbe make_light_probe(const Map& map);

// The first style's light on the highest upward face under `p` (file units, z up) within `reach`
// units, into `rgb` (0..1 a channel). False when there is none.
bool light_below(const LightProbe& probe, const Map& map, const float p[3], float rgb[3],
                 float reach = 4096);

// The first style's light of the lightmap `lightmap` (into Map::lightmaps) at `uv` (a vertex's
// `lm`, 0..1 across it), bilinear, into `rgb` (0..1 a channel): the light on a face where a round
// hit it, say. False for no such lightmap.
bool lightmap_at(const Map& map, int32_t lightmap, const float uv[2], float rgb[3]);

// The tree's read under `p` (file units, z up): the first style's luxel of the first face the
// line 2048 units down meets, the way the classic renderers light a model, into `rgb` (0..1 a
// channel, a byte over 255, the nearest luxel). Sky, liquid and unlit faces are passed over.
// False, `rgb` black, when the line meets no face (or the map
// keeps no node faces: 46).
bool light_point(const Map& map, const float p[3], float rgb[3]);

// A LIGHT GRID FROM THE FLOORS (`Map::light_grid`'s form) for a map whose family stores none: at
// each point 64 by 64 by 128 units apart over the world model, the light on the floor under it,
// half of it all round and half from above, in the grid's own bytes (64 lights a texture as
// painted, a floor's lightmap at 128), so that a thing the grid lights is as bright as the floor. A
// point in solid, or over no lit floor, stores none.
LightGrid floor_light_grid(const LightProbe& probe, const Map& map);

}  // namespace ge::brush
