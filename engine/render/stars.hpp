// THE REAL STARS: the stars the eye can see (a bright-star catalogue's 9,096 with a magnitude, to
// the eighth), each at its place on the celestial sphere (J2000), its visual magnitude and its
// colour index B-V, as the star pass draws them (render/stars.wgsl).
//
// - THE TABLE is generated (render/star_data.cpp, by the `stars` lab's --bake off the catalogue's
//   text) and decoded once here: six bytes a star, brightest first.
// - THE FIELD the GPU draws (`star_field`): every star of the catalogue, and after them
//   kFaintStars more, fainter than it goes, dealt where the galaxy's light is (render/sky_maps.hpp)
//   and as many more a magnitude as the sky has. Each is one small quad blended over the sky
//   (render/stars.wgsl), so a night costs its stars and not a search of a map in every pixel.
// - THE SPHERE turns with the sky as render/view.hpp's `Night` says (the sidereal angle about
//   the pole the latitude lifts), so the constellations stand where the place and the hour put
//   them. The positions are the catalogue's epoch's: the precession since then, under half a
//   degree, is not applied.
//
// ge:summary Real stars: the catalogue decoded and the faint ones after it as the GPU draws them
// ge:keywords render stars star-catalogue bright-star magnitude colour-index b-v constellations
// ge:keywords celestial-sphere right-ascension declination star-field star_field faint-stars
// ge:keywords star_catalogue
// ge:skill render
// ge:test tests/render_stars_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"

namespace ge::render {

struct Star {
  double ra = 0;   // right ascension, rad (J2000)
  double dec = 0;  // declination, rad (J2000)
  double mag = 0;  // visual magnitude
  double bv = 0;   // colour index B-V
};

// The catalogue, brightest first, decoded once from the generated table.
const std::vector<Star>& star_catalogue();

// The unit vector toward a star on the celestial sphere: x toward the vernal equinox, z toward
// the north pole (render/sky.wgsl's `celestial` frame).
void star_direction(const Star& s, double out[3]);

// ── The field the star pass draws ──

inline constexpr int kFaintStars = 24000;      // the stars dealt past the catalogue
inline constexpr double kFaintestDealt = 8.3;  // their faintest magnitude

// Four floats a star, the catalogue's first: its direction on the celestial sphere, and its
// magnitude (in 64ths over -2, whole) plus its B-V (over -0.5, in quarters: 0 up to 1). Worked once
// a process (render/bakes.hpp starts it early); the same every run.
const std::vector<float>& star_field();
// Packs and unpacks the last of the four.
float pack_star(double mag, double bv);
void unpack_star(float packed, double* mag, double* bv);

// The field on the GPU, a storage buffer.
wgpu::Buffer create_star_buffer(gpu::Device& device);

// ── The table's bake (the `stars` lab) ──

// One line of the catalogue's fixed-width text as a star; false for a line with no position or
// no magnitude (a nova's or a cluster's left in the catalogue's numbering).
bool parse_catalogue_line(std::string_view line, Star& out);
// The stars as the generated table's base64 (six bytes each: right ascension in 2^16ths of a
// turn, declination in 32767ths of a right angle, the magnitude in twentieths over -2 and B-V
// in seventieths over -0.5), and back.
std::string encode_stars(const std::vector<Star>& stars);
bool decode_stars(std::string_view base64, std::vector<Star>& out);

}  // namespace ge::render
