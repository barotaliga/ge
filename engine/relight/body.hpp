// THE LIGHT ON WHAT STANDS IN THE WORLD (a player, an item, the weapon in hand): the lamps that
// reach its middle, each with the share of it that sees the lamp, and the room's own light from the
// six ways, read off the living lightmap (field.hpp) by a few rays when it has moved. The GPU then
// lights it by the same lamps, at the pixel, as the wall behind it (render/relight.hpp's
// RelightFigure).
//
// A figure with a MEMORY (`BodyMemory`) can be asked for every frame: on the move it looks anew at
// a quarter of the room each time and at the still lamps every fourth, at rest at next to nothing,
// and always at the guests, which come and go in a frame.
//
// Frame by frame a figure's light is CARRIED (`carry_body`) toward what was read last, so a lamp
// that goes behind a pillar fades instead of switching, and a figure at rest costs nothing.
//
// ge:summary A figure's light off the living lightmap: lamps seen, the room's light from six ways
// ge:keywords relight body-light light_body carry_body figure-light ambient-cube probe player item
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "bake/trace.hpp"
#include "relight/field.hpp"

namespace ge::relight {

inline constexpr int kBodyLamps = 4;  // lamps a figure is lit by; the others go in the six ways

struct BodyLight {
  // Into the lamps then the guests, as light_body was given them; kNoLamp: none. `seen`: whether
  // its feet, its middle and its head see the lamp, 0..1.
  uint16_t lamp[kBodyLamps] = {kNoLamp, kNoLamp, kNoLamp, kNoLamp};
  float seen[kBodyLamps][3] = {};
  float middle = 0, half = 1;  // the height of its middle and half its own, m
  float gain = 1;              // what the map's mood makes of its lamps here
  float cube[6][3] = {};  // irradiance on a face turned to +x -x +y -y +z -z, without those lamps
};

// A lamp a figure sees, and how much of it its feet, middle and head see.
struct BodySeen {
  uint16_t lamp = kNoLamp;
  float seen[3] = {0, 0, 0};
};

// What a figure was lit by the last times, one a figure, the caller's to keep: a new one ({}) for a
// new world or somebody else. It starts afresh by itself when the figure has jumped.
struct BodyMemory {
  static constexpr int kParts = 4;
  struct Part {
    uint32_t turn = 0;  // when it was looked at last, and from where
    double at[3] = {0, 0, 0};
    float room[6][3] = {};  // its rays' share of the six ways
  };
  uint32_t turn = 0;  // times asked, near enough
  double at[3] = {0, 0, 0};
  float gain = 1;
  uint32_t lamps = 0;
  BodySeen lamp[16];  // the still ones, the strongest first
  Part part[kParts];
};

struct BodySpec {
  int rays = 32;      // sent round it for the room's light
  int sky_rays = 64;  // the same in a scene whose sky has pieces: a bright hole overhead is small
  // The sky as it is drawn now, in place of the scene's own (bake/dome.hpp); null: as built.
  const bake::SkyDome* sky = nullptr;
  double faint = 0.01;  // a lamp giving it less than this is left out
};

// What stands within `radius` of `centre` (m), the upright half height `half` of it, lit by the
// scene's lamps at their `levels` (empty: all 1) and by the moving `guests`. `tree` is the scene's
// (bake::build_bvh); a face of the scene that takes no light sends back its own `emit`. The two
// strongest guests are named before a still lamp is, so what flies by throws the figure's shadow.
BodyLight light_body(const Field& field, const bake::Scene& scene, const bake::Bvh& tree,
                     const double centre[3], double half, std::span<const float> levels,
                     std::span<const bake::Light> guests, const BodySpec& spec = {},
                     BodyMemory* memory = nullptr);

// The light tile `t` gives back, for a ray that meets it: each of its lamps' mean there at `levels`
// (empty: all 1) and the bounce at its middle, times its paint.
void given_back(const Field& field, const bake::Scene& scene, uint32_t t,
                std::span<const float> levels, float out[3]);

// The gain the map's mood has where a ray down from `p` lands (1: nothing under it).
double gain_under(const Field& field, const bake::Bvh& tree, const double p[3]);

// `shown` moved toward `now` by `share` (0..1): lamps matched by number, a new one faded in where
// there is room, one no longer named faded out.
void carry_body(BodyLight& shown, const BodyLight& now, float share);

}  // namespace ge::relight
