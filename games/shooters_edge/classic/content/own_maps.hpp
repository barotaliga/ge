// THE MAPS A PLAYER GIVES WITH A TEXTURE: pictures beside his own (or beside the game's own
// texture's name) that say how the surface is shaped, how it shines and what of it glows. Each is
// looked for next to the picture found, then in every place the texture itself is
// (own_pictures.hpp), so a set may lie in one folder or be spread. For `city4_2`:
//
//   city4_2_norm    (or _normal)     the normal map, red to the right, green up the picture; its
//                                    alpha the height when it has one
//   city4_2_bump    (or _height)     the height, white the top; the normals too when no normal map
//                                    is there
//   city4_2_gloss                    how it shines, bright smooth, dark dull
//   city4_2_rough   (or _roughness)  the same the other way: white dull; wins over `_gloss`
//   city4_2_luma    (or _glow)       the light it gives by itself, in its colours, black none
//
// Any may be left out. The first spelling found wins. They are read as brush::SurfaceMaps, the
// relief's channels at the size of the largest given.
//
// ge:summary The normal, height, gloss, roughness and glow pictures a player puts beside a texture
// ge:keywords own-maps companion normal-map bump-map height-map gloss roughness luma glow
// ge:keywords norm-map gloss-map luma-map rough-map suffix surface-maps replacement-texture
// ge:skill classic
// ge:test tests/classic_content_own_maps_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>

#include "brush/surface_maps.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic::content {

// The maps at `places` (stems, the most wanted first); `over` as in own_pictures.hpp.
brush::SurfaceMaps own_maps(const SearchPath& files, std::span<const std::string> places,
                            std::string_view over = {});

}  // namespace ge::classic::content
