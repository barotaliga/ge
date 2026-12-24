// A ROW OF A GAME'S TABLE OF SKIES: which named sky (brush/app/sky_moods.hpp) the modern look
// stands a map under, by the map's name or by the name of the sky the map asks for (so every map
// that shares an original sky, one made by a player too, shares ours). Plain data, so a game's
// table needs none of the renderer.
//
// ge:summary A row of a game's table of skies: a map's name or its sky's, and the sky it gets
// ge:keywords bsp brush sky-row row_for map-sky per-map per-sky sky-name mood
// ge:skill brush
// ge:test tests/brush_sky_moods_test.cpp
#pragma once

#include <span>
#include <string_view>

namespace ge::brush {

struct SkyRow {
  std::string_view map;   // the map's file's name, no folder and no extension, in lower case
  std::string_view mood;  // the sky's (brush/app/sky_moods.hpp's `mood_named`)
  // With `map` empty, the row is for every map whose own sky has this name: its sky texture's, its
  // sky box's or its sky material's, in lower case.
  std::string_view sky = {};
  // Where in the map the painting's brightest light stands: a yaw in the map's own degrees, 0 ..
  // 360, as its entities' angles have it. Every light and moon of the painting turns with it, and
  // the light on the ground. Below 0: as painted.
  double light_yaw = -1;
};

// The row of `map`, whose own sky is named `sky`, in `rows`: the map's own row before its sky's;
// one of empty words when it has neither.
constexpr SkyRow row_for(std::span<const SkyRow> rows, std::string_view map,
                         std::string_view sky = {}) {
  for (const SkyRow& r : rows)
    if (!r.map.empty() && r.map == map) return r;
  for (const SkyRow& r : rows)
    if (r.map.empty() && !sky.empty() && r.sky == sky) return r;
  return {};
}

}  // namespace ge::brush
