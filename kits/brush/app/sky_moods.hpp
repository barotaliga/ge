// THE SKIES A CLASSIC MAP MAY STAND UNDER, by name: each MOOD is a whole sky (its air, where the
// sun and the moon are, its clouds from the lowest to the highest, how far it takes the map's own
// sky's colour) that a game's row gives a map (brush/sky_row.hpp), a rule deals to a map with no
// row
// (`mood_for`), or a player asks for (r_skies_pick). `mood_over` lays one over a map's pick
// (bsp_sky.hpp): the map keeps its seed, so its wind, its clouds' shapes and which way its sun
// stands are its own and two maps under one mood are two skies.
//
// ge:summary The named skies a classic map may stand under, and the rule that deals them
// ge:keywords bsp brush sky mood sky-row sunset dusk night moonlit storm blue-hour milky-way
// ge:keywords mood_named mood_over mood_for r_skies_pick time-of-day map-sky per-map
// ge:skill brush render
// ge:test tests/brush_sky_moods_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "brush/app/bsp_sky.hpp"

namespace ge::brush::app {

// One layer of a mood's cloud: a kind (render/cloud_kinds.hpp), the share of the sky it covers and
// how far it gathers into islands with clear sky between (0 .. 1).
struct MoodLayer {
  const char* kind = nullptr;
  double cover = 0;
  double patch = 0;
};

struct SkyMood {
  std::string_view name;   // the word a row, r_skies_pick and a lab take
  std::string_view words;  // a player's line about it
  const char* type;        // the air (render/sky_style.hpp)
  double sun;              // the sun's elevation, degrees (negative: under the horizon)
  double moon = -30;       // the moon's, degrees; under -10 there is none
  double moon_turn = 180;  // where it stands round from the sun, degrees
  double moon_lit = 1;     // the share of its disc lit
  double sidereal = -1;    // the stars' turn, degrees (290: the Milky Way overhead); under 0 the
                           // map's own
  MoodLayer layers[kSkyLayers] = {};
  double tint = 0;                 // how far the sky takes the map's own sky's hue, 0 .. 1
  double seen = 1;                 // how bright it is seen through the sky faces, a share
  render::SkyKnobs knobs = {};     // its air's knobs over its type's
  std::string_view land = "auto";  // the far land round the map (r_farland's words)
  // The white its picture is keyed to, cd/m^2, as gpu-bsp's --skies measures it: what the map's
  // own glows (lava, slime, coloured fog) are set against. No cloud changes it.
  double white = 0;
  // What of its type's air is this mood's own (null: nothing).
  void (*air)(render::SkyStyle& style) = nullptr;
  // A PAINTED SKY (render/sky_paint.hpp) by its type's name, seen in place of all the above: the
  // same at every hour, with no cloud, star or land of the frame's. The air and the sun above then
  // only light what is under it (water, mist, the open ground), and `white` is still theirs.
  std::string_view paint = {};
  double sun_pass = 1;  // the share of that sun's direct light that comes down, 0 .. 1
};

// Every mood; the one named `name` (null: none); the names in one line, for a diagnostic.
std::span<const SkyMood> sky_moods();
const SkyMood* mood_named(std::string_view name);
std::string mood_list();

// THE RULE for a map with no row: a mood dealt off its name among those that suit its own sky's
// colours (`pick`, as pick_sky read them).
std::string_view mood_for(const SkyPick& pick, std::string_view map);

// `pick` (pick_sky's, for the same map) under the mood. Under a painted one `SkyPick::type` is its
// air's.
SkyPick mood_over(const SkyPick& pick, const SkyMood& mood);

}  // namespace ge::brush::app
