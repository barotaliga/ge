// THE SKY AS A LAMP: the light the sky a frame draws throws on the world under it, by its pieces
// (bake/dome.hpp), worked out on the CPU from the same FrameView, so the ground is lit by what is
// seen overhead: blue from the zenith and red from a sunset's side, a broad patch round the sun or
// the moon, a dull lid under an overcast, and dimmer with a softer sun the moment a cloud drifts
// before it. relight/field.hpp holds which pieces each spot of a world can see;
// `set_relight_sky` hands them over, and `relight::BodySpec::sky` gives them to figures.
//
// WHAT IT ADDS UP.
// - THE AIR of the sky's style, lit by the sun or the moon at its height: single scattering along
//   each piece's ways and an even share for the light scattered again (the picture's own tables
//   live on the GPU; this stays within a fifth of their light on the ground, tests).
// - THE SUN'S AND THE MOON'S OWN LIGHT, what of it comes straight. `SkyLampSpec::beam` on: it is
//   laid in the pieces round the disc, a lamp some 20 degrees wide with no edge to its shade. Off:
//   it is left out and told in `SkyLight::beam`, for a world that lights itself by a sun of its own
//   with sharp shadows.
// - THE CLOUDS: each layer's column over each piece dims the air behind it and shows its own grey
//   belly. Those before the sun take its straight light by their depth, and what thin cloud takes
//   it throws on AHEAD (droplets are far wider than light's waves, so they bend it little): a broad
//   bright patch round the disc, wider as the cloud thickens, until the whole lid is one lamp.
// - THE DECK of a grey day (Weather), the dark sky's glow, and a PAINTED SKY's backdrop, sheets,
//   blazes and moons as they are drawn (render/sky_paint.hpp).
//
// HOW BRIGHT. A piece is as bright as the picture shows it: the eye's exposure is in it, so a white
// face under noon's sky shows white and a night's is dim. A screen's sky is far dimmer than it
// looks beside a lit room, though, so `strength` and `curve` say how much light a map makes of it:
// all pieces alike are multiplied by strength x (their mean on level ground) ^ (curve - 1), and
// level ground is never lit past `most`, neared softly: a dim lid can light a yard well and noon
// not burn it white.
//
// `update_sky_lamp` is the frame's call: the air is kept until the sun has moved, the clouds are
// asked a few ways a frame. A few microseconds, no allocation.
//
// ge:summary The drawn sky's light by its pieces: air, sun, moon, clouds, aureole, painted skies
// ge:keywords render sky-lamp skylight sky-light dome sun moon clouds aureole diffraction
// ge:keywords forward-scatter overcast cloud-shadow painted-sky update_sky_lamp sky_light
// ge:keywords broad-lamp ambient outdoor-light
// ge:skill render
// ge:test tests/render_sky_lamp_test.cpp
#pragma once

#include <array>

#include "bake/dome.hpp"
#include "render/view.hpp"

namespace ge::render {

// `strength` for a map: a painted lid that shows a seventh as bright as white is then the brightest
// lamp of an open yard, and what stands under it is lit from every side.
inline constexpr double kMapSky = 10;

struct SkyLampSpec {
  double strength = 1;  // how much light a sky as bright as the display's white gives
  double curve = 0.75;  // 1: in proportion to how bright it shows; less: a dim sky gives more
  double most = 4;      // the most light a whole sky gives level ground
  bool beam = true;     // the sun's and moon's straight light laid in the pieces round them
};

struct SkyLight {
  bake::SkyDome dome;
  // The straight light of the sun (or the moon, when it is the key) on a face turned to it, in the
  // dome's units, and the way toward it. In the dome already when SkyLampSpec::beam.
  double beam[3] = {0, 0, 0};
  double toward[3] = {0, 1, 0};
  double pass = 1;   // the share of it the clouds before it let straight through
  double level = 0;  // the whole sky's light on level ground, its luminance
  // How bright the eye leaves a white face lit full by this sky, 1 a clear day's (less under a deck
  // and at night, when it no longer adapts all the way). The dome has it in it already; what shows
  // the world's light (RelightSettings::bright) is divided by it, walls and figures alike.
  double white = 1;
};

inline constexpr int kSkyLampWays = 4;  // ways looked along in a piece
struct SkyLamp {
  bool set = false;
  // The air as last worked out, and for what.
  struct Air {
    double elevation = -9, azimuth = 0, altitude = 0;
    SkyStyle style{};
    std::array<std::array<double, 3>, bake::kDomePieces> light{};  // per unit of the lamp's
    double through[3] = {0, 0, 0};                                 // its straight light's share
    bool set = false;
  } sun, moon;
  // The clouds along each way: what they let by, and how bright their bellies are (1: as the lit
  // top's whole light come through).
  std::array<std::array<float, 2>, size_t{bake::kDomePieces} * kSkyLampWays> cloud{};
  int turn = 0;
  bool clouded = false;
  SkyLight light;
};

// The light of `view`'s sky now, `lamp` the caller's to keep from frame to frame (a new one for a
// new world). The first call works all of it out.
const SkyLight& update_sky_lamp(SkyLamp& lamp, const FrameView& view, const SkyLampSpec& spec = {});
// The same at once, for a map's load and for tests: the dome a field is built under.
SkyLight sky_light(const FrameView& view, const SkyLampSpec& spec = {});

}  // namespace ge::render
