// A MAP'S ROW IN ITS GAME'S TABLE OF SKIES: which named sky (brush/app/sky_moods.hpp) the modern
// look stands it under. Plain data, so a game's table needs none of the renderer.
//
// ge:summary A map's row in its game's table of skies: the map's name and its sky's
// ge:keywords bsp brush sky-row row_for map-sky per-map mood
// ge:skill brush
// ge:test tests/brush_sky_moods_test.cpp
#pragma once

#include <span>
#include <string_view>

namespace ge::brush {

struct SkyRow {
  std::string_view map;        // the map's file's name, no folder and no extension, in lower case
  std::string_view mood;       // the sky's (brush/app/sky_moods.hpp's `mood_named`)
  std::string_view land = {};  // the far land round the map (r_farland's words); empty: the mood's
};

// The row of `map` in `rows`; one of empty words when it has none.
constexpr SkyRow row_for(std::span<const SkyRow> rows, std::string_view map) {
  for (const SkyRow& r : rows)
    if (r.map == map) return r;
  return {};
}

}  // namespace ge::brush
