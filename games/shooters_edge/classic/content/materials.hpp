// A GAME'S MATERIALS FROM ITS FILES: every material script under `scripts/` read into one book
// (brush/material.hpp), the scripts taken in the order the game itself lists them
// (files.hpp's `files_as_listed`), since which of two definitions of one name is found depends
// on where their scripts stand in that listing (material.hpp says how). What a script may count
// on comes from the same files: a picture is there when the files hold it under the name the
// script gives (a `.tga` also as the `.jpg` of the same name), and a video plays when its file
// is there and starts as a video does (`video/<name>` for a bare name).
//
// A MAP'S PACK (engine/vfs/map_pack.hpp) brings its own materials: while one is open (its map
// read), the scripts it holds that the listing lacks are read after every listed one, so a name
// the game defines keeps the game's definition, and its pictures count as there. Named `map`, the
// pack's scripts join only when the open pack is that map's (a pack left open by the map before
// gives nothing to the next).
//
//   const content::MaterialSet set = content::open_materials(files);
//   const brush::Material* wall = set.book.find("textures/base_wall/concrete");
//
// A load-time call: every script is read and every material built once, a few milliseconds for a
// game's whole set.
//
// ge:summary A game's material scripts read from its files into one book, in the game's order
// ge:keywords open_materials material_files materials shader-scripts scripts material-book
// ge:keywords has_picture has_video listing-order content-layer q3 map-pack pack-scripts
// ge:keywords material_rules_of rtcw material-rules multiplayer_map material_rules_of_map
// ge:skill classic brush
// ge:test tests/classic_content_materials_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "brush/material.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace ge::classic::content {

// What a script may count on, answered from `files` (which the answers keep a reference to, so
// it outlives them).
brush::MaterialFiles material_files(const SearchPath& files);

struct MaterialSet {
  brush::MaterialBook book;
  std::vector<std::string> scripts;  // the scripts read, by path, in the order they were listed
};

// Every script the files hold, read, then the open map pack's (above; `map` "q3ctfx" or
// "maps/q3ctfx.bsp", "" any open pack's). A game with no script gives an empty book.
// Another game's files under the played game's (`SearchPath::guest_sources`): the played game's
// scripts are read by `options` and stay first; the other's, each its own copy even of a name both
// games have, by `guests` (null: `options` too), and only add what the played game lacks.
MaterialSet open_materials(const SearchPath& files, const brush::MaterialOptions& options = {},
                           std::string_view map = {},
                           const brush::MaterialOptions* guests = nullptr);

// The rules a content row's scripts are read by (brush::MaterialRules): Return to Castle
// Wolfenstein's by its program (`multiplayer`), every other row's by the first rules.
brush::MaterialRules material_rules_of(const Profile& content, bool multiplayer);
// Whether the map `map` ("mp_beach", "maps/MP_Beach.bsp") is a multiplayer one by its name: it
// starts `mp_` in any case, after any folder.
bool multiplayer_map(std::string_view map);
// The rules the map `map`'s materials are read by: `material_rules_of` with the multiplayer
// program's when `multiplayer_map` says so.
brush::MaterialRules material_rules_of_map(const Profile& content, std::string_view map);

}  // namespace ge::classic::content
