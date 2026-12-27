// THE LAMPS OF A MAP'S LIVING LIGHT (living.hpp), each family's by what lights its rooms:
//
// - **29 and BSP2**: the light entities, each at the source the player sees (light_sources.hpp),
//   with their light styles.
// - **38**: those and the lamp panels (`Texture::lamp`). A panel is a lamp of its own here, facing
//   out of its wall and as wide as it is, so it throws shadows with an edge; the scene's faces then
//   glow no more for the solver (`LivingInput::panels`), or its light would count twice. The open
//   sky lights through the sky's faces by its texture's value.
// - **46**: the light entities, the sky and its sun as the map's compile reads them
//   (`map46_bake_lights`), and the faces whose material lights as panels too.
//
// UNDER A SKY OF OURS the whole drawn sky is one lamp (LivingInput::dome), so none of what stood in
// for it is there: the lights hung under a sky's face, but those with a light style of their own (a
// storm's flashes), and a 46 map's sun. A version 47 map whose sky names a sun keeps it and its
// sky's own light, whatever sky is seen: its rooms and yards are painted to that hour.
//
// ONE LAMP, ONE LIGHT. A mapper piles lights into one lamp to make it brighter (a torch and a plain
// light in it), and lights nothing shows are handed to the lamp they stand for (light_sources.hpp),
// four to one. A figure throws the shadows of the few lamps that light it most, so a lamp told four
// times would leave none for the others: point lights of one style within kOneLampM are one.
//
// A tile of the field names its few strongest lamps, so what one lamp can stand for is one lamp:
// faces of one texture facing one way are joined where they lie close together (`lit_panels`), a
// long strip cut into a row of lamps kStripUnits apart.
//
// ge:summary Which lamps light a map's living light: entities, lamp panels, sky and sun by family
// ge:keywords bsp brush living-light lamps living_lamps material_lights panel surface-light sky sun
// ge:keywords q3map_surfacelight lamp-panel picture-mean
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#pragma once

#include <array>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "brush/light_sources.hpp"
#include "brush/lights.hpp"
#include "brush/living.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"

namespace ge::brush {

// A picture's mean colour by its name (any ending, or none), as its bytes are stored; false when
// there is no such picture.
using PictureMean = std::function<bool(std::string_view name, double mean[3])>;

// What a 46 map's materials say of its light: each texture's surface light (strength, piece size,
// sky) in the colour the compile gives it (the mean of its light picture, else its editor picture,
// else the picture of its own name, a sky's else its sun's colour or the first picture it is drawn
// with; else white) scaled to a brightest channel of 1, and the sun of the first material that has
// one.
struct MaterialLights {
  std::vector<SurfaceLight> by_texture;  // one a Map::textures entry
  Sun sun;
};
MaterialLights material_lights(const Map& map, const MaterialBook& book,
                               const PictureMean& mean_of);

inline constexpr double kOneLampM = 0.3;    // m: point lights nearer than this are one lamp
inline constexpr double kStripUnits = 128;  // the longest piece of a panel that is one lamp

// `map`'s lamps, with `albedo` (a texture's mean colour, linear) and the textures' glows. `lights`:
// a 46 map's (null: its entities alone); a 38 map's skies' colours (null: white). `dome`: the sky
// it is seen under, laid on its sky faces (none, or a map that shows no sky: lit by the lamps that
// stand in for its own).
LivingInput living_lamps(const Map& map, std::vector<std::array<float, 3>> albedo,
                         std::span<const TextureGlow> glows, const MaterialLights* lights = nullptr,
                         const std::optional<bake::SkyDome>& dome = {});

}  // namespace ge::brush
