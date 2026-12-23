// A SET OF TEXTURES MADE INTO THE CACHE: each picture of a list turned into its surface set by a
// maker the caller gives (the textures stage's `enhance_texture`, the redrawn stage's
// `redraw_texture`), its maps written, journaled for a run cut off, reported, and named in the
// folder's index. One at a time, or several side by side; the files, the index and the counts are
// the same either way.
//
// ge:summary A list of textures made, written, journaled and indexed, one or several at a time
// ge:keywords texture-set enhance_set maker workers index journal resume alpha albedo folder
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_pipeline_test.cpp
#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string>

#include "shooters_edge/classicenhance/pipeline.hpp"
#include "shooters_edge/classicenhance/stage_run.hpp"
#include "shooters_edge/classicenhance/texture.hpp"

namespace ge::classicenhance {

struct TextureSet {
  std::filesystem::path dir;  // the pack's cache folder
  std::string folder;         // the set's own below it ("textures", "skins")
  std::span<const PackTexture> textures;
  const classic::Palette* palette = nullptr;  // for the paletted ones' pictures in the reports
  // One texture's maps. Called from several threads at once when `workers` is over 1.
  std::function<Enhanced(const PackTexture&)> make;
  size_t workers = 1;
};

// Every texture of `set` into <dir>/<folder>/<its safe name>/ (albedo, height, normal, roughness,
// emissive, alpha: those it has; a second program's own below the folder it reads first) and
// <folder>/index.txt; `glowing` counts those with a glow. False
// with the reason in `*error`, what was made kept in the journal.
bool enhance_set(const TextureSet& set, const RunOptions& o, Reports& rep, StageResult& r,
                 uint32_t* glowing, std::string* error);

// A texture's picture in colours, its palette applied when it has one.
assets::Image picture_of(const PackTexture& t, const classic::Palette& palette);

}  // namespace ge::classicenhance
