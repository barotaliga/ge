// A MAP'S LIGHTS SORTED BY WHAT THE PLAYER CAN SEE SHINING: which light entities stand at a source
// he sees (a lamp, the sky, a glowing pool) and which hang alone in the air to brighten a room
// (fill), where each fill light's nearest real source is, and which glowing textures are lamps and
// which only bright details (accents). The modern look reads it to light a map from its real
// sources alone (`r_light_sources`) and to give the bright details a glow of their own
// (`r_light_accents`); the classic look never does.
//
// THE TEXTURES (`TextureGlow`, `glow_of`): a texture's glowing texels (the palette's fullbright
// range in 29 and BSP2, the atlas's glowing texels where a renderer reads them) and their mean
// colour in linear light. A texture is a LAMP when its glow is bright, kLampLuminance or more (a
// ceiling light's white or pale yellow, a tube's pale blue), or when the family marks it as a
// light's panel (38's `Texture::lamp`); an ACCENT when it glows dimmer, almost always a saturated
// colour (a button's red, a rune, an exit sign, a medkit's cross); nothing below kGlowLeast of its
// texels. The sky and the liquids are neither: they are sources of their own.
//
// THE LIGHTS (`sort_lights`): each light, in the order given, is
// - `lamp` when the game draws a source at it (a flame, a torch, a globe: `LightAt::fixture`) or a
//   lamp texture's face comes within kFixtureM of it (the lamp's own fitting); it stays where it
//   is. One in front of such a face let into a wall (a sign, a panel deep in a hole) shines from
//   the hole's mouth: from out in the room it would light the wall round the hole, which the
//   hole's sides keep dark.
// - otherwise handed to the NEAREST real source it can see, within its own reach: a point a little
//   way out from a lamp face (kOutM), just under a sky face, just over a glowing pool (lava,
//   slime), or a lamp light of the first kind. The light keeps its brightness and reach; only
//   where it shines from moves (`SourcedLight::at`), so its light and its shadows come from a
//   thing the player sees. Its kind is that source's (`lamp`, `sky`, `liquid`).
//   A lamp face let into a wall gives its light at the niche's mouth, kOutM clear of it: from
//   inside, it would light the niche alone and leave the wall round it black.
// An aimed light is never moved, not even to its niche's mouth: from anywhere else it would point
// at something else. It is `lamp` by a lamp face, else `fill`, and no other light is handed to it.
// - `fill` when no such source is in its sight and reach: it stays, and throws no sharp shadow.
// Sight is a ray through the map's faces (every face but water's, which light passes), and the
// candidates are tried nearest first, kSightTries of them at most.
//
// THE ACCENTS (`accent_lights`): every face of an accent texture in the world (model 0) as a
// small coloured light kOutM out in front of it, faces of one texture facing one way within
// kAccentJoinM of each other joined into one at their area's middle. Its colour is the glow's,
// scaled to a luminance of kAccentLevel; its radius grows as the square root of its glowing area,
// held to [kAccentLeastM, kAccentMostM]. It casts no shadow.
//
// ge:summary A map's lights sorted into lamp, sky, liquid and fill; lamp and accent textures
// ge:keywords light-sources fill-light handed nearest-source lamp-texture accent fullbright glow
// ge:keywords sort_lights glow_of palette_glows accent_lights sourced_bake_lights real-source
// ge:keywords recessed-lamp niche black-wall mouth_of hole widen_sky_lights soft-sky
// ge:keywords lamp-in-the-sky
// ge:keywords r_light_sources r_light_accents sky-light lava-light invisible-light
// ge:skill brush
// ge:test tests/brush_light_sources_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "bake/scene.hpp"
#include "brush/lights.hpp"
#include "brush/map.hpp"
#include "brush/rebake.hpp"

namespace ge::brush {

// A texture's glow: the share of its texels that glow and their mean colour, linear 0..1.
struct TextureGlow {
  double share = 0;
  double colour[3] = {0, 0, 0};
};

enum class Glow : uint8_t { none, lamp, accent };

inline constexpr double kLampLuminance = 0.3;  // a glow this bright or brighter is a lamp's
inline constexpr double kGlowLeast = 0.01;     // a texture with fewer glowing texels glows not

// What `texture` is by its glow (above).
Glow glow_of(const Texture& texture, const TextureGlow& glow);

// Each texture's glow from its palette indices (29, BSP2): the texels at `fullbright_first` and
// up glow, their colours from `palette` (768 bytes, sRGB). Textures without pixels glow not.
std::vector<TextureGlow> palette_glows(const Map& map, std::span<const uint8_t> palette,
                                       int fullbright_first);

enum class LightSource : uint8_t { lamp, sky, liquid, fill };

// A light to sort: where it is (engine m), how far it reaches (m), and whether the game draws a
// source at it (a flame, a torch, a globe).
struct LightAt {
  double pos[3] = {0, 0, 0};
  double reach = 7.5;
  bool fixture = false;
  bool aimed = false;  // a spot: it lights one thing from where it is
};

struct SourcedLight {
  LightSource kind = LightSource::fill;
  double at[3] = {0, 0, 0};  // engine m: where it shines from (its own place unless handed)
  bool handed = false;       // moved to the source it was handed to
};

inline constexpr double kFixtureM = 1.0;    // a lamp face this near is the light's own fitting
inline constexpr double kOutM = 0.2;        // a handed light this far out from its face
inline constexpr double kNicheM = 0.6;      // walls this near on most sides make a lamp's niche
inline constexpr double kNicheDeepM = 1.2;  // the deepest niche a light is brought out of
inline constexpr int kSightTries = 24;      // the nearest candidates a light tries to see

// Each of `lights` sorted (above); `glows` one a Map::textures entry (missing: glows not).
std::vector<SourcedLight> sort_lights(const Map& map, std::span<const LightAt> lights,
                                      std::span<const TextureGlow> glows);

// The map's light entities as lights to sort, in light_entities' order.
std::vector<LightAt> lights_at(std::span<const LightEntity> lights);

// A bright detail's light (above).
struct AccentLight {
  double pos[3] = {0, 0, 0};     // engine m
  double colour[3] = {1, 1, 1};  // its light at its middle, linear, luminance kAccentLevel
  double radius = 1;             // m: where its light ends
  uint32_t texture = 0;          // its faces' Map::textures entry
};

inline constexpr double kAccentLevel = 0.35;
inline constexpr double kAccentJoinM = 1.6;
inline constexpr double kAccentLeastM = 1.0;
inline constexpr double kAccentMostM = 3.0;
inline constexpr double kAccentRadiusPerM = 6.0;  // m of radius a metre of glowing side

std::vector<AccentLight> accent_lights(const Map& map, std::span<const TextureGlow> glows);

// The map's light entities as a bake's lights, each where `sort_lights` puts it: a lamp's where it
// stands, a handed one at its source, and a fill light that is not aimed softened over kFillSoftM
// so it throws no sharp shadow (`strength` as bake_light_of's). `kinds`: each one's kind, when
// asked for.
inline constexpr double kFillSoftM = 2.0;
std::vector<bake::Light> sourced_bake_lights(const Map& map, std::span<const TextureGlow> glows,
                                             double strength = 1,
                                             std::vector<LightSource>* kinds = nullptr);

// THE SKY'S LIGHT AS A SKY GIVES IT (`widen_sky_lights`): a light handed to a sky face stands for
// the piece of sky round it, so it is made as wide as that piece: no hot spot on the wall beside
// it, no hard edge under it, no lamp's glint on the floor. As wide as the way is clear along the
// face (the mean of kSkyWays ways), up to kSkyWideM; and that much stronger that kSkyMeetsM off,
// about where a room meets it, it gives what it gave as a point.
inline constexpr double kSkyWideM = 4.0;
inline constexpr double kSkyMeetsM = 5.0;
inline constexpr int kSkyWays = 12;
void widen_sky_lights(const Map& map, std::span<const LightSource> kinds,
                      std::span<bake::Light> lights);

// THE SOURCED BAKE'S SHARE (`fold_source_gain`): a renderer keeps each face's brightness from the
// map's own lightmap and takes only colour and direction from a rebake, so the bake from the
// sorted lights would change nothing a player sees. Folded in, each luxel of `sourced` carries how
// much brighter or darker it came out than the same luxel of `plain` (the bake from the lights
// where the map put them), in its direction's fourth byte: 128 + kGainStep * log2(ratio), the
// ratio held to [2^-kGainOctaves, 2^kGainOctaves]; an uncovered luxel 128 (unchanged). The ratio
// is of the light gathered over the luxels within kGainRadius, each weighted by how near its
// plain light is to the luxel's (kGainEdgeOctaves apart: half the weight): a luxel by luxel ratio
// of two bakes' grain came out in bright and dark blotches (e1m1's lift shaft, Niclas 12-17),
// where the gathered one keeps only the change the moved lights make. False (and `sourced`
// untouched) when the two bakes are not of one layout.
inline constexpr double kGainStep = 32.0;
inline constexpr double kGainOctaves = 3.5;
inline constexpr int kGainRadius = 3;
inline constexpr double kGainEdgeOctaves = 0.5;
bool fold_source_gain(Rebaked* sourced, const Rebaked& plain);

}  // namespace ge::brush
