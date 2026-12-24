// THE SKIES A CLASSIC MAP MAY STAND UNDER, by name: each MOOD is a PAINTED SKY
// (render/sky_paint.hpp) made after one of the games' own, with the air and the sun that light what
// is under it. A game's row gives a map its mood (brush/sky_row.hpp), and a rule deals one to a map
// with no row
// (`mood_for`). `mood_over` lays one over a map's pick (bsp_sky.hpp).
//
// ge:summary The named skies a classic map may stand under, and the rule that deals them
// ge:keywords bsp brush sky mood sky-row painted-sky mood_named mood_over mood_for map-sky per-map
// ge:skill brush render
// ge:test tests/brush_sky_moods_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "brush/app/bsp_sky.hpp"

namespace ge::brush::app {

// One of them: seen the same at every hour, with no cloud, star or land of the frame's before it.
struct SkyMood {
  std::string_view name;   // the word a row and a lab take
  std::string_view words;  // what it looks like, a line
  // The air (render/sky_style.hpp) and the sun's elevation, degrees: they light only what is under
  // the sky (the water, the mist, the open ground).
  const char* type;
  double sun;
  // The white its picture is keyed to, cd/m^2, as gpu-bsp's --skies measures it: what the map's
  // own glows (lava, slime, coloured fog) are set against.
  double white = 0;
  std::string_view paint;  // the painted sky's type (render/sky_style.hpp)
  double sun_pass = 1;     // the share of the sun's direct light that comes down, 0 .. 1
  // Where that light comes from, degrees, when not from where the painting's cloud is lit (a moon
  // before the eye whose cloud is lit from behind it). Below 0: from there.
  double from = -1;
  // What the mood has other than its type's painting; null: nothing.
  void (*repaint)(render::SkyPaint& paint) = nullptr;
};

// Every mood; the one named `name` (null: none); the names in one line, for a diagnostic.
std::span<const SkyMood> sky_moods();
const SkyMood* mood_named(std::string_view name);
std::string mood_list();

// THE RULE for a map with no row: a mood dealt off its name among those that suit its own sky's
// colours (`pick`, as pick_sky read them).
std::string_view mood_for(const SkyPick& pick, std::string_view map);

// `pick` (pick_sky's, for the same map) under the mood; `SkyPick::type` is its air's.
SkyPick mood_over(const SkyPick& pick, const SkyMood& mood);

// Turns a mood's painting until its light stands at `map_yaw`, the map's degrees (SkyRow's
// `light_yaw`): its lights and moons together, and where the ground is lit from. Below 0: as it is.
void turn_mood(SkyPick& pick, double map_yaw);

}  // namespace ge::brush::app
