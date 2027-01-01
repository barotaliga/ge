// A PART OF A MAP FROM ABOVE, and the map file read into what draws it: for the live map's plate
// (live_map.hpp) and for a film seen from above (client/movie/movie_reel.hpp `above`).
//
// ge:summary A map's file as a scene to draw from above; any part of it below a height as a plate
// ge:keywords level_above level_scene map-from-above top-down plate ceiling cutaway movie_map
// ge:skill map-design ui movie
// ge:test tests/bsp_overview_floors_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "bsp/app/draw_data.hpp"
#include "overview/plate.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"

namespace shooters_edge::livemap {

// The map file `bytes` (`maps/<name>.bsp`) ready to be drawn from above; false with the reason. The
// arguments are `build_plate`'s.
bool level_scene(std::span<const uint8_t> bytes, const std::string& name,
                 std::span<const uint8_t> palette, ge::bsp::app::Scene& scene, std::string* error,
                 const client::SearchPath* files, const ge::classic::content::Profile* game);

// The part of it inside `lo` and `hi` (map units, z up) as a plate `px` on its long side: floors
// over `hi[2]` are left out, so a roof hides nothing under it.
bool level_above(std::span<const uint8_t> bytes, const std::string& name,
                 std::span<const uint8_t> palette, const double lo[3], const double hi[3], int px,
                 ge::overview::Picture& out, std::string* error, const client::SearchPath* files,
                 const ge::classic::content::Profile* game);

}  // namespace shooters_edge::livemap
