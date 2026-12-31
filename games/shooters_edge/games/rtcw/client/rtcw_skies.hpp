// THE SKIES RETURN TO CASTLE WOLFENSTEIN'S MAPS STAND UNDER in the modern look: a named sky
// (bsp/app/sky_moods.hpp) for each sky of its own, chosen to suit the picture and the light that
// sky gives its map.
//
// ge:summary The skies Return to Castle Wolfenstein's maps stand under in the modern look
// ge:keywords rtcw rtcw-skies sky-row sky-rows map-sky mood per-sky night client-module
// ge:skill bsp shooter
// ge:test tests/rtcw_looks_test.cpp
#pragma once

#include <span>

#include "bsp/sky_row.hpp"

namespace shooters_edge::client {

std::span<const ge::bsp::SkyRow> rtcw_sky_rows();

}  // namespace shooters_edge::client
