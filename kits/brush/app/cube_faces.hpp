// THE FACES A LIGHT'S SHADOW CUBE DRAWS (bsp_draw.hpp's cubes): a light sees no further than its
// reach, and each side of its cube a quarter of the ways round it, so a side draws only the map's
// faces whose box comes into both. A rocket's light reaches a few dozen faces of a map's
// thousands, and its cube is drawn again every frame it flies. A side drawn from these runs holds
// the same depths, to the bit, as one that drew the whole map: a face left out lies beyond the
// reach (where a depth is the clear's) or off the side. Pure CPU.
//
// ge:summary The map's faces each side of a light's shadow cube draws: those its reach comes to
// ge:keywords bsp brush shadow cube-shadow cube_runs shadow_faces reach moving-light bsp.shadows
// ge:skill brush render
// ge:test tests/brush_bsp_cube_faces_test.cpp
#pragma once

#include <cstdint>
#include <vector>

namespace ge::brush::app {

// A run of the map's indices that casts, and its box, world m; `sky` a sky face's.
struct ShadowFace {
  float lo[3], hi[3];
  uint32_t first = 0, count = 0;
  bool sky = false;
};

// The map's faces that cast, by rising `first`; each one's box again a column an axis, for the walk
// over all of them that finds the few in reach.
struct ShadowFaces {
  std::vector<ShadowFace> face;
  std::vector<float> lo[3], hi[3];
  void add(const ShadowFace& f) {
    face.push_back(f);
    for (int k = 0; k < 3; ++k) lo[k].push_back(f.lo[k]), hi[k].push_back(f.hi[k]);
  }
};

// Faces of one sort nearer than this in the index buffer go in one draw with what lies between
// them, indices: the triangles between cost less than another draw, and change no depth.
inline constexpr uint32_t kCubeRunGap = 96;

// Each side's draws for a light at `key` (its place, then its reach, m), side f in cube_uv's
// order (+x, -x, +y, -y, +z, -z): first and count pairs appended to `runs`, side f's from
// face_first[f] to face_first[f + 1].
void cube_runs(const ShadowFaces& faces, const float key[4], std::vector<uint32_t>& runs,
               uint32_t face_first[7]);

}  // namespace ge::brush::app
