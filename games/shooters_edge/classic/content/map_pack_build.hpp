// A MAP PACK BUILT FROM A GAME'S FILES, for every classic game: the map and every file it names
// (kits/brush/map_needs.hpp: its entities' sounds, models and pictures, its sky box, its
// outside wall textures, the files beside it) gathered off the search path into the files of one
// map pack (engine/vfs/map_pack.hpp).
//
// WHAT GOES IN is what a player might lack: a LOOSE file in a game folder, or a file out of the
// map's own pack when it is packed again. A file an archive the game mounted holds (the game's
// own packs, a mod's) is INSTALLED content: every player of that game has it, and it is not ours
// to hand on, so it is named in the plan and left out. A need no place holds is MISSING: a fault
// unless the need is optional; the pack is still built from what is there.
//
// `loose_maps` lists the maps a folder holds as loose files, the ones `secli map pack --all`
// packs. Deleting the loose files a pack took is the caller's step, after every pack is written:
// two maps may share a sound, and each pack carries its own copy.
//
// A 46 MAP'S MATERIALS are followed too: each name its surfaces and fog volumes give, to the
// script that defines it (packed when loose, like any file) and the pictures that definition
// draws, or, with none, the plain picture of that name.
//
// ge:summary A map pack's files gathered off the search path: packed, installed or missing
// ge:keywords map-pack map-pak plan_map_pack loose_maps repack map_needs installed missing loose
// ge:keywords secli-map-pack dependencies
// ge:skill classic vfs brush
// ge:test tests/classic_content_map_pack_build_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/map_pack.hpp"

namespace ge::classic::content {

enum class NeedState : uint8_t { packed, installed, missing };

// One thing the map needs and what came of it.
struct MapPackLine {
  std::string path;  // the path found, or the first place looked when missing
  std::string kind;  // "map", "sound", "model", "picture", "sky", "texture", "beside"
  std::string from;  // who names it ("ambient_generic.noise")
  NeedState state = NeedState::missing;
  bool optional = false;
  uint64_t size = 0;  // a packed file's bytes
};

struct MapPackPlan {
  std::string map_file;            // "maps/2forts5.bsp"
  std::string folder;              // the game folder on disk the pack belongs in
  ge::vfs::NamedFiles files;       // what the pack holds, the map first
  std::vector<MapPackLine> lines;  // the map, then every need in the map's order
  std::vector<std::string> loose;  // the loose files taken, as paths on disk; the map's first
  size_t own_loose = 0;            // how many of `loose` are the map's alone (itself, beside)
  uint32_t packed = 0, installed = 0, missing = 0;  // `missing`: not optional
  uint64_t bytes = 0;                               // the packed files' bytes together
};

// The plan for the map `map` ("2forts5"). False with the reason and the next step when the files
// hold no such map, it does not read, or it is installed content (in an archive the game mounted).
bool plan_map_pack(const SearchPath& files, const Profile& content, std::string_view map,
                   MapPackPlan& out, std::string& error);

// Writes the plan's pack beside where its map belongs in `plan.folder`. A game whose every pack is
// a zip (Quake III Arena's `.pk3`) gets a zip of stored entries, the map first and the rest by
// name, so its players' games can mount it as a pack of their own; any other game's is written as
// the engine writes one (a pack archive while every path fits). A pack of the other kind beside
// it (`.pak`) is removed, so a map has one. False with the reason and the next step.
bool write_planned_map_pack(const MapPackPlan& plan, const Profile& content,
                            ge::vfs::MapPackWritten* out, std::string& error);

// The maps the game folders hold as loose files (no archive's, no map pack's), by name.
std::vector<std::string> loose_maps(const SearchPath& files, const Profile& content);

}  // namespace ge::classic::content
