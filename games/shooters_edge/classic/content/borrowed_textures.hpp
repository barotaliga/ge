// A FREE BUILD OF A GAME'S OWN MAP, DRAWN AS THE ORIGINAL. Quake's maps were released again as free
// sources, and builds of them stand in for the originals on map sites (dm4, e1m2 and the rest):
// the same rooms, doors and items under the same texture names, but with other pictures, as the
// game's own are not free. The player who joins with one has the game, so the pictures are his:
// `borrow_textures` puts them back, in memory only, from the maps inside his game's packs. The
// file on disk stays as it came (its checksum is what a server reads), and nothing is written.
//
// WHICH MAPS: only one of the game's own names (`stock_map`), and only when the file is such a
// build: nearly all its textures are known by name and size in the packs' maps, and nearly none
// has their picture. The original itself, or an edit of it with a few new textures, is left as
// made. The packs' copy of the same map is read first, then the others until every name is found.
//
// A build leaves out the frames of a moving texture its faces do not name (a button's pressed
// look, a light's flicker); they are added from the packs' maps too, so the texture moves again.
//
// ge:summary A free build of a stock map drawn with the player's own textures, borrowed by name
// ge:keywords borrow_textures borrowed-textures free-maps gpl-maps rebuilt-map stock_map miptex
// ge:keywords flat-textures texture-names animated-texture-frames map-sites
// ge:skill classic vfs
// ge:test tests/classic_content_borrowed_textures_test.cpp
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "vfs/search.hpp"

namespace ge::classic::content {

// Whether `name` ("dm4", any case) is one of the maps Quake itself came with.
bool stock_map(std::string_view name);

// Puts the textures of the packs mounted on `packs` into the map `name` (`bsp`: its whole file,
// version 29 or BSP2) when it is a free build of a stock map; how many it changed or added (0: the
// map is left as it is).
int borrow_textures(const ge::vfs::SearchPath& packs, std::string_view name,
                    std::vector<uint8_t>& bsp);

}  // namespace ge::classic::content
