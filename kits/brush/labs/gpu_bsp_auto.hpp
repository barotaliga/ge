// The gpu-bsp lab's map from above and the views a map gets by itself (gpu_bsp_lab.cpp): the
// floors, liquids, sky faces, lights and the start drawn on a raster; an eye at the start, over
// each liquid's largest pool, before the largest teleporter and up at the largest sky.
//
// ge:summary The gpu-bsp lab's overview picture of a map and the views it picks by itself
// ge:keywords lab bsp overview auto-views open-air widest-way back-off gpu-bsp
// ge:skill brush labs
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "brush/labs/gpu_bsp_views.hpp"
#include "lab/raster.hpp"

namespace ge::brush::labs {

// The map from above (`size` pixels square): the floors shaded by height, the liquids in their
// colours, the sky faces blue, each light a dot, the start a ring; a grid every 10 m, labelled.
ge::lab::Picture overview(const ge::brush::app::Scene& s, int size);

// The views a map gets by itself, named after `name`: from the start; over the largest pool of
// each liquid; before its largest teleporter; and up at its largest sky.
std::vector<View> auto_views(const ge::brush::app::Scene& s, size_t map, const std::string& name);

}  // namespace ge::brush::labs
