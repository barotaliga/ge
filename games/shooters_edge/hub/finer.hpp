// WHAT A PAGE'S PICTURE HAS OF THE UPSCALED GRAPHICS (`HubSpec::finer_files`): for a content pack's
// names, the pictures classic enhance has made of the files they name, packed small. A page starts
// on the packs' own files and takes these over while the match plays.
//
// Which: of a map's (and a pickup's) textures and a model's skins the enhanced copies, of a
// picture's the picture, and of Quake's `gfx.wad` every picture in it. Of each: the colours, the
// relief its walls are lit with, its glow and its see-through. Nothing else of the cache leaves the
// machine, and nothing of a game the hub does not already serve.
//
// How: a texture is sent at most `kLongestSide` along a side (a cache at four times has larger
// ones; past that a page gains nothing it can show and waits twice as long), a picture of the bar
// or the menus as large as it is (they are laid out by one whole scale), as a JPEG, its edges that
// must stay sharp by zstd (shooters_edge/classic/enhance/sent.hpp). A wall's bumps, a full-colour
// game's pictures and a whole screen's carry half the pixels, drawn back out as they are read: the
// bumps alone were four fifths of a map. Packed once and kept in the cache's own `packed-2/`, by
// the write time of what it was packed from.
//
// ge:summary The enhanced pictures of a content pack's files, packed small for a page to take over
// ge:keywords hub finer_files finer upscaled pack-names candidates relief skins pictures jpeg
// ge:keywords packed-cache hub_finer_files finer_of finer_paths texture-folders
// ge:skill net enhance
// ge:test tests/shooters_edge_hub_finer_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/client/content/files.hpp"

namespace shooters_edge::hub {

inline constexpr int kLongestSide = 1024;

using FinerFiles = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

// What a pack's names lead to in a cache.
struct FinerNames {
  std::set<std::string> textures;  // folders under textures/, as `safe_name` writes them
  std::set<std::string> folders;   // under skins/ and models/ ("skins/<name>")
  std::set<std::string> pictures;  // under pictures/enhanced/, without the ending
  bool every_picture = false;      // and the pack's whole wad of them
};
FinerNames finer_names(const client::SearchPath& files, std::span<const std::string> names);

// A file of a cache: the folder it is kept in and its path below that.
struct FinerPath {
  std::filesystem::path under;
  std::string path;
};

// The files of the cache `dir` those lead to and that are there, in their paths' order. A game's
// second program keeps in its folder only what differs from the first's: each picture, texture and
// skin is taken whole from the first of `program_dirs(dir)` that has it, as the game's readers do.
std::vector<FinerPath> finer_paths(const std::filesystem::path& dir, const FinerNames& of);

// Those files packed, each under a short name of its own; `id`: the content row's
// (`content_cache`'s folder in the browser). One that does not read is left out.
FinerFiles finer_of(std::string_view id, std::span<const FinerPath> paths);

// The hook: what there is by now for `names` of `game` in the hub's content folder; the rest of it
// is asked of the enhancer, first. False for a game with nothing to come.
bool hub_finer_files(std::string_view content, std::string_view game,
                     std::span<const std::string> names, FinerFiles& out, bool& more);

}  // namespace shooters_edge::hub
