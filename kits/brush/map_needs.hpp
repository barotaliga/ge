// WHAT ONE MAP NEEDS BESIDE ITSELF: every file a map's own data names, as paths from the game
// folder, so the map and those files can be handed on together (a map pack,
// engine/vfs/map_pack.hpp). Read from the map alone, never from a game's logic:
// - **Entities**: a sound key (`noise`, `noise1` .. `noise4`) names a sound under `sound/` (with
//   or without the folder written; a name starting `*` is each player's own voice and is no file);
//   the world's `music` names one or two sounds by their whole paths; and ANY other key whose
//   value ends like a sound (`.wav`), a model (`.mdl`, `.md2`, `.md3`, `.spr`, `.sp2`, `.iqm`, a
//   `.bsp` other than an inline `*<n>`) or a picture (`.pcx`, `.tga`, `.png`, `.jpg`, `.lmp`)
//   names that file, since a mod's entities carry names under keys of their own (`mdl`, a goal's
//   sounds). A sound found that way may be written from the sound folder or from the game folder,
//   so both places are given.
// - **The sky box** the world names (`sky`, `skyname`): six pictures, each in any of the places
//   and formats a sky box is looked for.
// - **Wall textures** the map does not carry: a 38 map's `textures/<name>.wal`; a 29 or BSP2
//   map's texture stored without its pixels, as the picture that stands in for it.
// - **Files beside the map**, each only if it is there: its coloured light (`.lit`), its entity
//   file (`.ent`), its place names (`locs/<name>.loc`), its notes (`.txt`).
// A 46 map's materials are not followed: its pictures are named by scripts, not by the map.
//
// Each need lists the paths that would satisfy it, the first found wins; `optional` ones are no
// fault when missing. Pure and in a fixed order (entities in map order, then sky, textures,
// beside), each path once.
//
// ge:summary The files one map's entities, sky and textures name, as paths from the game folder
// ge:keywords map-needs map_needs dependencies map-pack map-pak entities noise model mdl sky
// ge:keywords skybox wal lit ent loc external-textures sounds models scan
// ge:skill brush vfs
// ge:test tests/brush_map_needs_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

enum class NeedKind : uint8_t { sound, model, picture, sky, texture, beside };

struct MapNeed {
  NeedKind kind = NeedKind::sound;
  std::vector<std::string> any_of;  // paths from the game folder, lower case, '/' separated
  std::string from;                 // who names it: "<classname>.<key>", "sky", "texture"
  bool optional = false;            // missing is no fault (a stand-in, a file beside the map)
};

// "sound", "model", "picture", "sky", "texture", "beside".
std::string_view need_name(NeedKind kind);

// What `map`, stored as `map_file` ("maps/2forts5.bsp"), needs (above).
std::vector<MapNeed> map_needs(const Map& map, std::string_view map_file);

}  // namespace ge::brush
