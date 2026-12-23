// WHAT A SHOT HITS, in a classic map: a texture's surface class (engine/detail/surfaces.hpp) by
// the words its own game's artists named it with. Sparks off metal, dust and chips off stone,
// splinters off wood are chosen by this class.
//
// Each game names its textures its own way, and most names hold no word a stranger would read:
// Quake's copper is "cop1_1" and Quake II's whole world is rusted steel called "floor", "ceil",
// "blume" or "mine". So each family of maps has its own words, tried first and in order; then the
// engine's plain ones; then what most of that game's walls are (stone in Quake and Quake III
// Arena, steel in Quake II).
//
// ge:summary What a texture of a classic game is made of, for the hit on it
// ge:keywords struck_surface texture-name surface-class material metal copper steel crate hit
// ge:skill classic
// ge:test tests/classic_content_struck_test.cpp
#pragma once

#include <string_view>

#include "brush/map.hpp"
#include "detail/surfaces.hpp"

namespace ge::classic::content {

// The class of the texture `name` on a map of `family`; never `unknown`.
detail::SurfaceClass struck_surface(brush::Family family, std::string_view name);

// The same for a map's texture, whose own marks say a sky or a liquid whatever its name.
detail::SurfaceClass struck_surface(const brush::Map& map, const brush::Texture& texture);

}  // namespace ge::classic::content
