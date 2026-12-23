// THE SKIES QUAKE III ARENA'S MAPS STAND UNDER in the modern look: a named sky a map
// (brush/app/sky_moods.hpp), chosen to suit the sky the map was made under and its light.
//
// ge:summary The skies Quake III Arena's maps stand under in the modern look, a row a map
// ge:keywords q3 q3-skies sky-row sky-rows map-sky mood per-map client-module
// ge:skill brush shooter
// ge:test tests/brush_sky_moods_test.cpp
#pragma once

#include <span>

#include "brush/sky_row.hpp"

namespace shooters_edge::client {

std::span<const ge::brush::SkyRow> q3_sky_rows();

}  // namespace shooters_edge::client
