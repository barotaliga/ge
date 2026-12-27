// A SET OF TEXTURES MADE INTO THE CACHE (the walls' and the full-colour skins'): each picture of a
// list turned into its surface set by a maker the caller gives (`enhance_texture`), its maps
// written, journaled for a run cut off, reported, and named in the folder's index. Several are made
// side by side; the files, the index and the counts are the same as one at a time gives.
//
// ge:summary A list of textures made, written, journaled and indexed, several at a time
// ge:keywords texture-set enhance_set one_a_folder maker workers index journal resume alpha folder
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_texture_set_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/classicenhance/pipeline.hpp"
#include "shooters_edge/classicenhance/stage_run.hpp"
#include "shooters_edge/classicenhance/texture.hpp"

namespace ge::classicenhance {

struct TextureSet {
  std::filesystem::path dir;  // the pack's cache folder
  std::string folder;         // the set's own below it ("textures", "skins")
  std::span<const PackTexture> textures;
  const classic::Palette* palette = nullptr;  // for the paletted ones' pictures in the reports
  // One texture's maps. Called from several threads at once.
  std::function<Enhanced(const PackTexture&)> make;
  // Whether something reads the set's relief (a figure's skin is lit without one).
  bool relief = true;
};

// Drops each texture whose name makes the folder of one before it: two workers would write it at
// once.
void one_a_folder(std::vector<PackTexture>* textures);

// Every texture of `set` into <dir>/<folder>/<its safe name>/ (albedo, relief, emissive,
// alpha: those it has; a second program's own below the folder it reads first) and
// <folder>/index.txt; `glowing` counts those with a glow. False
// with the reason in `*error`, what was made kept in the journal; false before the first when the
// disk has no room for the set.
bool enhance_set(const TextureSet& set, const RunOptions& o, Reports& rep, StageResult& r,
                 uint32_t* glowing, std::string* error);

// A texture's picture in colours, its palette applied when it has one.
assets::Image picture_of(const PackTexture& t, const classic::Palette& palette);

}  // namespace ge::classicenhance
