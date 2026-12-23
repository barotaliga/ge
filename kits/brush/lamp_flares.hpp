// A LAMP'S FLARES AS ONE GLOW. A 46 map's compiler leaves a flare at each lit face of a lamp (and
// each piece a face was cut into), so one lampshade may carry a dozen within a hand's breadth.
// Drawn one glow each they pile up into a white blot over the lamp; `lamp_flares` puts those that
// stand together into one:
//
//   for (const LampFlare& lamp : lamp_flares(map.flares)) ...  // once, as the map is read
//
// - Flares within `kLampReach` of a lamp's first join it, in the map's order, whatever way each
//   faces; a flare with none near it is a lamp of its own and is handed on as it stands.
// - Its middle lies inside the shade, so `lamp_flare_at` gives the point the glow is drawn at:
//   just out of the lamp toward the eye.
//
// ge:summary The flares a map's compiler left on one lamp joined into one glow
// ge:keywords flare flares lamp lamp-flare lamp_flares r_flares glow billboard cluster 46-map
// ge:skill brush
// ge:test tests/brush_lamp_flares_test.cpp
#pragma once

#include <span>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

inline constexpr float kLampReach = 40;  // map units from a lamp's first flare to its others

// One lamp's glow: `flare` its middle, its mean colour and the way it faces (zero: every way, for
// a lamp lit on several sides); `radius` how far its flares stand from the middle, 0 for one.
struct LampFlare {
  Flare flare;
  float radius = 0;
};

std::vector<LampFlare> lamp_flares(std::span<const Flare> flares);

// Whether the lamp's light reaches an eye at `eye` (map units): from behind a one-sided one it is
// dark.
bool lamp_faces(const LampFlare& lamp, const float eye[3]);
// Where the glow is drawn for that eye: a lamp of several flares clear of its own shade, any
// other at its flare.
void lamp_flare_at(const LampFlare& lamp, const float eye[3], float out[3]);

}  // namespace ge::brush
