// A BRUSH MAP'S LIGHT ENTITIES: every `light*` entity read once (where it is, how bright, how far
// it reaches, its colour by its kind or its `_color`, its style number, how it falls off, and the
// cone it is aimed in), and the same light as a bake's
// (`bake::Light`) at the strength the real-time path gives it. The renderer's point lights
// (`kits/brush/app/draw_data`), the rebake (rebake.hpp) and the classic-enhance lightmap stage
// all read the lights here, so a light baked and a light drawn live are the same light.
//
// THE FALL-OFF (`delay`): 0 or none falls in a straight line to nothing at value / wait units (the
// real-time path matches it by an inverse square at half that reach); 1 as one over the distance,
// 2 as one over its square, 5 the same eased over 128 units round the source, and 3 not at all,
// each the light's value at 128 / wait units (`wait` 1 for 3) and matched there by an inverse
// square (`gain` against the straight one's); 4 is a floor of light under the rest, which the
// real-time path's own floor stands for, so it is skipped, as is a light that only says where a
// texture's lights go (`_surface`). A lightmap holds no more than 255, so a light that never falls
// off is one of 255 at most, and it is matched not at 128 units but at what it is aimed at (its
// `target`), its light level from there back to it. A bright light of a falling kind would
// otherwise be lit as a straight one of its value, whose strength grows as the cube of it: a 2500
// nearly 600 times a 300, the rooms white.
//
// THE SPOT: a light with `mangle` (yaw, pitch up, roll in degrees) or a `target` (the entity whose
// `targetname` it names) is aimed: full light inside its cone (`angle`, the whole cone in degrees,
// 40 when unset; `_softangle` the full-light part, else its axis alone, dimming toward the rim),
// none outside it. That is how a bake lights it; the real-time path (bsp.wgsl's `spot_edge`) draws
// the beam as a bell instead, brightest on its axis and fading past the cone's edge, since a lamp
// far past white on a near wall would otherwise show a flat white disc with a hard rim.
//
// A FLAME'S HUE: re-lit maps give their torches a pale yellow that is near white beside the flame
// the game draws, and aim a pale light at the wall behind one. A flame's own light, and an aimed
// one within kByFlameM of a flame, burn in the flame's hue unless the map's colour is a strong one
// (a tint past kPaleTint: a blue torch stays blue).
//
// ge:summary A brush map's light entities read once, and each as a bake's light
// ge:keywords bsp brush light-entity light torch flame fluoro colour reach bake-light strength
// ge:keywords light_entities bake_light_of map_bake_lights delay falloff inverse-square spotlight
// ge:keywords mangle cone softangle color-key overexposed spot-beam spot_edge
// ge:keywords panel_lights lamp-panel surface-light panel-shadow
// ge:skill brush
// ge:test tests/brush_lights_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "bake/scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"

namespace ge::brush {

inline constexpr double kByFlameM = 2.0;
inline constexpr double kPaleTint = 0.5;  // how far a colour is from grey, 0..1

struct LightEntity {
  double pos[3] = {0, 0, 0};  // engine metres
  double value = 300;         // the entity's brightness (its `light` key)
  double reach = 7.5;         // m: where its light ends (value / wait map units)
  // Linear, luminance 1: a flame's (about 1900 K), a warm bulb's (2900 K) or a cool tube's.
  double colour[3] = {1, 1, 1};
  bool flame = false;  // a torch or a flame
  bool torch = false;  // a wall torch (a flame too)
  bool large = false;  // a large flame: a brazier's on the floor (a flame too)
  bool globe = false;  // a globe: a lamp the game draws as a glowing sprite at it
  int style = 0;       // the entity's light style number
  // The light a metre off over a straight fall-off's of the same value (1 for a straight one, but
  // a version 47 map's that `fade` stretches: 1 / fade^2).
  double gain = 1;
  // m: where a falling light is matched, and its near limit; 0 for a straight one.
  double match_m = 0, near_m = 0;
  double soft_m = 0;           // m: its light eased round the source over this (`delay` 5), 0 none
  bool spot = false;           // aimed: lit only inside its cone
  double dir[3] = {0, -1, 0};  // spot: the way it points (unit, engine frame)
  double cone_cos[2] = {-1, -1};  // spot: full inside the first's cosine, none outside the second's
  bool own_colour = false;        // the map gives its colour (`_color`)
  bool fitted = false;            // moved into a lamp the renderer hangs for it (fittings.hpp)
  size_t entity = 0;              // its Map::entities entry
};

// Every light entity of `map` with an origin, in the order the file lists them, but the floors
// (`delay` 4) and the surface lights' templates (`_surface`).
std::vector<LightEntity> light_entities(const Map& map);

// `light` as a bake's light: the classic's light at half its reach (value / 2 of 128) matched by an
// inverse square that stops growing within 0.71 of that distance (`bake::Light::core`, so a torch
// on a wall does not blow the wall out; a falling light's own `near_m`, or a bright one would be a
// ball of light many metres wide and light the floor it grazes as if it hung over it), times its
// `gain` and `strength`, reaching 1.5 times as far, its shadow soft over 0.2 m (or its `soft_m`), a
// spot when aimed.
bake::Light bake_light_of(const LightEntity& light, double strength = 1);

// Every light entity of `map` as a bake's light.
std::vector<bake::Light> map_bake_lights(const Map& map, double strength = 1);

// THE PANELS' LIGHTS (38): a family that lights its rooms from lamp panels (`Texture::lamp`, the
// light flag with its texinfo's value) has few light entities, and those small (q2dm1's reach 80
// to 150 units), so nothing would throw a figure's shadow where most of the light falls. Each
// panel of the world (model 0) is a point light here, never a liquid's or the sky's: its faces of
// one texture facing one way (within kPanelJoinUnits of each other's middle, normals within 25
// degrees) joined into one light at their middle, area-weighted, kPanelOutUnits out in front.
// Its value (straight fall-off, `reach` = value map units) grows as the square root of the
// panel's strength times its area: kPanelScale of it, held to [kPanelLeast, kPanelMost], so a
// ceiling lamp of 10000 over 16 x 16 units reaches 160 units and a bank of them past 300. The
// colour is the bulb's until the caller tints it by the texture (`PanelLight::texture`). These
// stand for the panels in the shadows alone: the map's lightmaps hold their light already, and a
// rebake lights the panels' faces themselves (rebake.hpp), so neither reads them.
struct PanelLight {
  LightEntity light;
  uint32_t texture = 0;  // its faces' Map::textures entry
  double area = 0;       // its faces' area, map units squared
  uint32_t faces = 0;    // how many faces were joined
};

inline constexpr double kPanelJoinUnits = 96;
inline constexpr double kPanelOutUnits = 8;
inline constexpr double kPanelScale = 0.1;
inline constexpr double kPanelLeast = 96;
inline constexpr double kPanelMost = 512;

std::vector<PanelLight> panel_lights(const Map& map);

// Faces of one lighting texture joined as above.
struct Panel {
  uint32_t texture = 0;
  double area = 0;                                      // map units squared
  double centre[3] = {0, 0, 0}, normal[3] = {0, 0, 0};  // the file's frame; the normal unit
  uint32_t faces = 0;                                   // the faces joined; 0 with `piece`
  double given = 0;  // with `piece`: each part's area times its face's own value (Surface::lamp)
};
// The world's (model 0) panels of the textures `lit` marks (a byte a Map::textures entry). `piece`
// above 0: a face is cut into pieces no longer than it (map units) first, so a long strip is a row
// of panels and not one at its middle; and a 38 map's faces that give no light are left out.
std::vector<Panel> lit_panels(const Map& map, std::span<const uint8_t> lit, double piece = 0);

// THE THIRD FAMILY'S LIGHT (46): such a map is lit by its compile from three sources, each read
// here the way that compile reads it, in the bake's units (1 = a lightmap byte of 128):
// - **Its light entities** fall off as one over the distance's square: a `light` (or `_light`,
//   300 when unset) of v gives v x 7500 / d^2 bytes at d units, held at d = 16 units nearest;
//   the `spawnflags` bit 1 makes it straight instead (0.9375 v - d). The colour is `_color`
//   scaled to a brightest channel of 1, white when unset. One aimed at a `target` is a spot whose
//   cone is `radius` (64) + 16 units wide at the target, soft over its last 32.
// - **Its faces whose material lights** (`SurfaceLight`, by texture): each face cut into pieces
//   no longer than the material's `subdivide` (and kPieceUnits), each piece a lamp facing out of
//   the face of strength x its area x 1/4, soft over the piece's own size; a face left whole
//   also throws a twentieth of its light from a point a short way out in front of it (the
//   compile's backsplash). A sky's material that lights lights through the sky faces instead
//   (`sky`: three quarters of its strength under an open sky).
// - **Its sky's sun** (`Sun`, the sky material's): the colour scaled to unit length times its
//   intensity, from the yaw `degrees` (0 east, 90 north) and the `elevation` (90 overhead).
// A VERSION 47 MAP'S ENTITIES are read by rules of their own, here and in light_entities: the
// `spawnflags` bit 1 is turned round (set: by the distance's square; clear: straight, the common
// kind); `fade` is how many times as fast a straight one falls, so it ends at its reach / fade; one
// aimed at a `target` is a cone whichever way it falls; a `lightJunior` lights figures and no wall,
// and one that takes light away (bit 4 of a cone's, 8 of any other's) has no lamp: both left out.
// Not kept: a straight light there lights a face alike however it is turned (unless bit 2 or an
// `angle` says otherwise), where a bake's light weakens on a face aslant.
struct SurfaceLight {
  double strength = 0;           // 0: the texture's faces light nothing
  double subdivide = 0;          // map units; 0: the compile's own (faces whole)
  double colour[3] = {1, 1, 1};  // the light's colour, brightest channel 1
  bool sky = false;              // the texture is the sky's
};

struct Map46Lights {
  std::vector<bake::Light> lights;
  float sky[3] = {0, 0, 0};                           // RebakeInput::sky
  uint32_t entities = 0, pieces = 0, backsplash = 0;  // how many of each were made
};

// The longest edge of a piece a lighting face is cut into, map units.
inline constexpr double kPieceUnits = 128;

// `map`'s lights as its compile reads them (above). `by_texture` has one row a Map::textures
// entry (missing rows light nothing); `sun` is the sky's, or null.
Map46Lights map46_bake_lights(const Map& map, std::span<const SurfaceLight> by_texture,
                              const Sun* sun);

// Whether surface `s` is of a lamp's model a version 47 map set into itself (a pendant's shade, a
// cage), lit by its corners. A lamp's light stands within it or by it.
bool lamp_model_47(const Map& map, const Surface& s);

}  // namespace ge::brush
