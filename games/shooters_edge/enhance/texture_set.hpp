// A SET OF TEXTURES MADE INTO THE CACHE (the walls' and the full-colour skins'): each picture of a
// list turned into its surface set by a maker the caller gives (`enhance_texture`), its maps
// written, journaled for a run cut off, reported, and named in the folder's index. Several are made
// side by side; the files, the index and the counts are the same as one at a time gives.
//
// ge:summary A list of textures made, written, journaled and indexed, several at a time
// ge:keywords texture-set enhance_set one_a_file write_skies sky-layers maker workers index
// ge:keywords journal resume alpha folder
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_texture_set_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/classic/enhance/layout.hpp"
#include "shooters_edge/enhance/pipeline.hpp"
#include "shooters_edge/enhance/stage_run.hpp"
#include "shooters_edge/enhance/texture.hpp"

namespace ge::enhance {

using FilePlace = std::filesystem::path (*)(std::string_view name);

struct TextureSet {
  std::filesystem::path dir;  // the pack's cache folder
  std::string folder;  // what the set is called ("textures", "skins"), and its index's folder
  FilePlace place = classic::texture_file;  // where a texture's colours go (layout.hpp)
  std::span<const PackTexture> textures;
  const classic::Palette* palette = nullptr;  // for the paletted ones' pictures in the reports
  // One texture's maps. Called from several threads at once.
  std::function<Enhanced(const PackTexture&)> make;
  // Whether something reads the set's relief (a figure's skin is lit without one).
  bool relief = true;
};

// Drops each texture whose name makes the file of one before it: two workers would write it at
// once.
void one_a_file(std::vector<PackTexture>* textures, FilePlace place = classic::texture_file);

// Every texture of `set` into its place (its colours, its glow and its relief: those it has; a
// second program's own below the folder it reads first) and <folder>/index.txt; `glowing` counts
// those with a glow. False with the reason in `*error`, what was made kept in the journal; false
// before the first when the disk has no room for the set.
bool enhance_set(const TextureSet& set, const RunOptions& o, Reports& rep, StageResult& r,
                 uint32_t* glowing, std::string* error);

// The relief of `e` as the game takes it, all of it in one picture (cached.hpp's `cached_surface`):
// the normal's x and y, the height and the roughness, a byte each. Empty when it has none.
assets::Image relief_of(const Enhanced& e);

// Each sky of `textures` (a palette's, twice as wide as it is high: the clouds that are seen
// through on the left, what is behind them on the right) as the two pictures other clients read it
// by,
// `<name>_alpha` and `<name>_solid`, below the pack's folder `dir`; how many files.
bool write_skies(std::span<const PackTexture> textures, const classic::Palette& palette,
                 const EnhanceOptions& how, const std::filesystem::path& dir, uint32_t* files,
                 std::string* error);

// A texture's picture in colours, its palette applied when it has one.
assets::Image picture_of(const PackTexture& t, const classic::Palette& palette);

}  // namespace ge::enhance
