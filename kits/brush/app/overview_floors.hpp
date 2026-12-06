// A CLASSIC BSP MAP SEEN FROM ABOVE (engine/overview): the map's faces that look up drawn straight
// down into the overview's floors (`overview_floors`: each column's highest floor in its texture
// under its lightmap; water, slime and lava as a liquid's surface over what lies under it), the
// frame that fits the map (`overview_frame`), and a small map (a health or ammo box) as a mesh the
// overview draws as a figure (`overview_box`). Any game on these map families gets its overview
// from here; it adds only what its things mean.
//
// ge:summary A brush map's up-facing faces drawn straight down into the overview's floors
// ge:keywords overview map-floors top-down plan-view lightmap live-map box-model overview_floors
// ge:keywords under-beams beam overhead second-floor
// ge:skill brush map-design
// ge:test tests/brush_overview_floors_test.cpp
#pragma once

#include "brush/app/draw_data.hpp"
#include "overview/mesh_picture.hpp"
#include "overview/plate.hpp"

namespace ge::brush::app {

// A beam that crosses a room overhead: the highest floor of a column when it is at most
// `kBeamWide` units across one way and another floor lies `kBeamOver` units or more under it.
inline constexpr float kBeamWide = 40, kBeamOver = 56;

// Every face of `scene` that looks up drawn straight down (`ss` samples a pixel each way). With
// `under_beams` a column whose highest floor is a beam overhead shows the floor under it instead.
ge::overview::Floors overview_floors(const Scene& scene, const ge::overview::Frame& fr, int ss,
                                     bool under_beams = false);
// The frame that fits `scene`'s bounds at `max_px` on its long side (map units: x, y; z up).
ge::overview::Frame overview_frame(const Scene& scene, int max_px);
// A small map's faces as one textured mesh (map units, z up), its atlas the texture.
ge::overview::Mesh overview_box(const Scene& scene);

}  // namespace ge::brush::app
