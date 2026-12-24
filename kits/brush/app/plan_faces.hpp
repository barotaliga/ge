// THE FACES OVER A POINT of a map's scene, asked straight up: whether a pool lies open to the sky,
// how high the room over it is. The faces are sorted once into a grid over the map's plan, so a ray
// meets the few over its square and not every triangle of the map (a large one has hundreds of
// thousands, and its pools ask thousands of rays: that held its first frame for half a minute).
//
// ge:summary The scene's faces by the square of the plan they lie over: the first one straight up
// ge:keywords plan_faces first_over ray-up plan-grid sky-share room-over slime-haze
// ge:skill brush
// ge:test tests/brush_plan_faces_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/app/draw_data.hpp"

namespace ge::brush::app {

struct PlanFaces {
  const Scene* scene = nullptr;
  double x0 = 0, z0 = 0;        // the grid's corner (engine m)
  double cell = 1;              // a square's side (m)
  int nx = 0, nz = 0;           // squares; none when the scene has no such face
  std::vector<uint32_t> at;     // nx * nz + 1: where each square's faces start in `faces`
  std::vector<uint32_t> faces;  // each face's first index in Scene::indices, in the scene's order
};

// The grid of the scene's solid and sky faces. `scene` must stand as long as it is asked.
PlanFaces plan_faces(const Scene& scene);

struct Over {
  double y = 1e30;  // where the ray meets it (engine m); 1e30 for nothing
  int kind = -1;    // the face's Kind; -1 for nothing
};

// The lowest solid or sky face over the plan's point (x, z) higher than `y0`.
Over first_over(const PlanFaces& faces, double x, double z, double y0);

}  // namespace ge::brush::app
