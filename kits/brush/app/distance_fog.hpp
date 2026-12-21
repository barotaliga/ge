// THE FOG THAT GROWS WITH DISTANCE in the classic picture (material_draw.hpp): not a volume of the
// map but all its air, mixed into every pass of the world, its models and what moves by how far
// each point lies from the eye. A game hands one in each frame (`MaterialView::distance`):
//
//   view.distance.air = distance_fog(sky_material.map_fog);   // the map's own words
//   view.distance.sky = distance_fog(sky_material.sky_fog);
//   view.distance.measure = FogMeasure::from_eye;
//
// - **Two forms**: `linear` from nothing at `start` to whole at `end`; `exponential`, 1 -
// e^(-density
//   * distance), never quite whole. The amount is worked out a pixel from the distance measured at
//   the corners: the straight line from the eye, or the depth straight ahead of it (`FogMeasure`).
// - **Which passes**: every stage of a material, but on one with `no_fog` only the stages that ask
//   for it (`Stage::fog_on`); a volume's cover after them as the last stage was. A moving light's
//   pass takes none: what it multiplies is fogged already.
// - **How**: each pass's own colour turns toward the fog's, its alpha kept, before it is blended,
//   whatever its blend: an added glow brightens toward the fog's colour far away and a multiplied
//   shade darkens by it, which is why materials of glows ask for none.
// - **The colour** is the frame's before the display's brightening, as every stage's is.
// - **The sky**: `linear` air hides it: it is not drawn, the frame starts as the fog's colour, and
//   nothing past the fog's end is drawn. Under exponential air the sky's clouds take the sky's own
//   fog when one is given (`sky`), on a cube round the eye `kSkyFogReach` units to a face, else the
//   air's, on a cube as far as the view reaches (`sky_reach`). The sky box's six pictures take
//   none.
//
// Only the classic picture reads it: a draw played over another frame stands in that frame's own
// fog (`MaterialView::flat_fog`).
//
// ge:summary The classic picture's distance fog: its two forms, the passes that take it, the sky
// ge:keywords distance-fog fog global-fog linear-fog exponential-fog fogvars skyfogvars map_fog
// ge:keywords sky_fog no_fog fog_on fog-measure from-eye quality-0 classic-picture far-plane
// ge:skill brush render
// ge:test tests/brush_distance_fog_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"

namespace ge::brush::app {

enum class FogForm : uint8_t { none, linear, exponential };

struct DistanceFog {
  FogForm form = FogForm::none;
  float colour[3] = {};      // 0..1, the frame's
  float start = 0, end = 0;  // map units, of the linear form
  float density = 0;         // a map unit, of the exponential one
  bool on() const { return form != FogForm::none; }
};

// How far a point is: the straight line from the eye, or the depth straight ahead of it.
enum class FogMeasure : uint8_t { from_eye, ahead };

// A frame's: the air's, and the sky's own (none: the air's lies over the sky too).
struct FrameFog {
  DistanceFog air, sky;
  FogMeasure measure = FogMeasure::from_eye;
};

// Half the side of the cube a sky with a fog of its own is drawn on, map units.
inline constexpr float kSkyFogReach = 8;

// A material's fog words as a fog: linear from the eye to its far distance, or its density. Words
// unset, or a far distance or density not above 0: none.
DistanceFog distance_fog(const FogVars& words);
// The share of the fog's colour at `distance` map units, 0..1.
float fog_share(const DistanceFog& fog, float distance);
// Whether stage `stage` of a material takes the distance fog.
bool stage_takes_fog(const Material& m, int stage);

// How far the view reaches from `eye`: to the farthest corner of the box round every leaf in its
// sight (the map's visibility and `areas`, as `potentially_visible` reads them, and the view's four
// edges, each a plane whose dot with a point less its fourth is negative outside). 0: no leaf seen.
float sky_reach(const Map& map, const float eye[3], std::span<const uint8_t> areas,
                std::span<const float[4]> edges);

}  // namespace ge::brush::app
