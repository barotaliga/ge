// A MAP'S HOT SPOTS DRAWN FROM ABOVE: a hot spot file's layers (genres/shooterbots/hotspots.hpp)
// over the live map's plate (live_map.hpp `build_plate`: the map's own floors, its liquids, the
// blueprint round them), so where a map is dangerous reads at a glance:
// - DANGER (where players took damage and died) red circles, ATTACK (where the damage and the
//   kills came from) blue ones: each layer's points merged within `merge` units into one circle a
//   place, its area by its weight against the layer's heaviest, the `labels` heaviest numbered
//   (1 the hottest), so thousands of dots read as a few places;
// - a CAMPING SPOT (an attack spot of many kills by slow attackers, `is_camp`) ringed gold;
// - DEATHS IN A LIQUID a cross in the liquid's colour (lava orange, slime green, water light
//   blue), larger where more died;
// - ROCKET JUMPS a pink line from a filled take-off to a ringed landing, the jumps between the
//   same two places drawn once, thicker by how many;
// - TIME SPENT (`stay`) each cube players stood in a green square, brighter by its seconds.
// With `rate` a circle's area is its weight a minute players spent there (`rate_spots`), so a
// corridor everyone runs through no longer outshines a corner few survive.
//
// `name_liquids` gives the deaths and hurts of cause `world` the liquid the plate shows at that
// place when the player stood in it (`lava`, `slime`, `water`).
//
// ge:summary A hot spot file drawn over the live map's plate: merged danger and attack circles,
// ge:summary camping spots, liquid deaths, rocket jumps, time spent; deaths named by liquid
// ge:keywords hot-map hotspots hot-spots picture circles danger attack camp liquid-deaths lava
// ge:keywords rocket-jump time-spent rate draw_hot_map name_liquids hot_map_spots heat overview
// ge:skill map-design bots
// ge:test tests/shooters_edge_hot_map_test.cpp
#pragma once

#include <vector>

#include "shooterbots/hotspots.hpp"
#include "shooters_edge/livemap/live_map.hpp"
#include "ui/image.hpp"

namespace shooters_edge::livemap {

struct HotMapView {
  bool attack = true, danger = true, liquid = true, jumps = true, stay = false;
  bool rate = false;        // circles by weight a minute spent there
  float merge = 96;         // points this near are one circle, units
  float rate_least_s = 20;  // with `rate`: a place players spent less than this at is left out
  int labels = 5;           // the heaviest circles of a layer numbered
};

inline constexpr float kFeetBelow = 24;  // a player's feet under his origin, units

// The causes named; how many.
int name_liquids(ge::shooterbots::HotSpots& h, const Plate& plate);

// A layer's circles as the picture draws them: merged within `v.merge`, weighed by rate with
// `v.rate`, the heaviest first.
std::vector<ge::shooterbots::HotSpot> hot_map_spots(const ge::shooterbots::HotSpots& h,
                                                    ge::shooterbots::HotLayer layer,
                                                    const HotMapView& v);

// The plate's picture with `h` drawn over it.
ge::ui::Image draw_hot_map(const Plate& plate, const ge::shooterbots::HotSpots& h,
                           const HotMapView& v);

}  // namespace shooters_edge::livemap
