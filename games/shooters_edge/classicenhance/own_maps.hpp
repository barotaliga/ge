// THE MAPS MADE FOR A PLAYER'S OWN TEXTURES: a high-resolution picture he put in the game's place
// (classic/content/own_pictures.hpp) comes with no relief unless he gives one, and a wall that is
// only sharper looks flatter than the enhanced ones round it. What he left out is made here from
// his own picture: its broad shapes by the grower that draws the packs' textures, from the picture
// made small (`kReadSide`, what it knows how to read), and over them the fine marks only his
// picture has, from its light and dark. His picture itself is never touched, nor is a map he gave.
//
//   std::vector<OwnMapsWanted> left = fill_own_maps(pictures, root);   // at a map's read
//   for (const OwnMapsWanted& w : left) make_own_maps_file(w, root, how);  // beside the game
//
// THE FILES are the player's, never the game's: `<cache root>/own-textures/<key>.png`, the relief
// as brush::SurfaceMaps holds it, the key of his picture's texels and kMakesOwnMaps. The enhanced
// packs' folders are neither read nor written, and his pictures are never read by their stages.
//
// ge:summary Makes the bumps and shine a player's own texture came without, in a cache of its own
// ge:keywords own-textures own-maps generated normal-map height-map roughness replacement-texture
// ge:keywords fill_own_maps make_own_maps make_own_maps_file cache companion
// ge:skill classicenhance textures
// ge:test tests/shooters_edge_classicenhance_own_maps_test.cpp
#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "brush/pictures.hpp"
#include "shooters_edge/classicenhance/texture.hpp"

namespace ge::classicenhance {

// One step up for every change of what is made; the files of another are made again.
inline constexpr int kMakesOwnMaps = 1;
// The longest side the grower is given: a wall's texture at the size the packs have it.
inline constexpr int kReadSide = 128;

struct OwnMapsWanted {
  std::string key;
  assets::Image picture;
};

// The maps the player's own pictures lack, from the files under `root` (default_cache_root() when
// empty). Those not made yet are returned, each once: his picture and the key it is kept by. A
// liquid, a sky and a picture whose alpha is its shine are left as they are.
std::vector<OwnMapsWanted> fill_own_maps(std::span<brush::MapPicture> pictures,
                                         const std::filesystem::path& root);

// The relief of `picture`: normal, height and roughness (brush::SurfaceMaps::rgba), its longer side
// kReadSide times `how.scale` at most.
assets::Image make_own_maps(const assets::Image& picture, const EnhanceOptions& how);
// The same into its file; false when it could not be written.
bool make_own_maps_file(const OwnMapsWanted& wanted, const std::filesystem::path& root,
                        const EnhanceOptions& how);

}  // namespace ge::classicenhance
