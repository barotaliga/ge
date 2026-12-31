// A GAME'S UPSCALED FILES TAKEN OUT to be used elsewhere: everything the pipeline makes for a pack,
// as one folder, one pack (.pak) or one zip pack (.pk3, .pk4, .pkz, .zip) that another client loads
// by itself// (`upscaled/`, layout.hpp). A player sends that one file to a friend who has the game.
//
// `share_upscaled` runs the pipeline first, so what was made before is taken as it is, a run that
// was stopped goes on where it was, and nothing is asked twice. Then it packs:
// - walls and floors as JPEG, everything with an outline, a see-through or a glow as packed PNG:
//   about a seventh of what the cache keeps;
// - under the cache's own names, which are the ones the clients look for. A sky is there as its two
//   layers alone. A game of two programs gives the first one's.
// - or one map's textures alone (`map`): only those are made, and Quake's lie in the map's own
//   folder (`textures/dm3/`), so no other map changes its look;
// - nothing else: none of the pack's own files, no notes, no index, nothing of this computer's.
//
// Nothing that is there already is written over unless `replace` says so: a file of that name stops
// it before any work, a folder that holds other files of these names before the first is written. A
// pack or a file is whole or not there.
//
// ge:summary A game's upscaled files or one map's as a folder, .pak or .pk3 for another client
// ge:keywords share export upscale package pak pk3 folder ezquake friend send drop-in jpeg
// ge:keywords one-map map-textures zip pk4 pkz
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_share_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include "shooters_edge/enhance/pipeline.hpp"
#include "shooters_edge/enhance/source.hpp"

namespace ge::enhance {

struct ShareOptions {
  // Where to: a name ending in .pak, .zip or .pk and more (.pk3, .pk4, .pkz) is one file, any other
  // a folder.
  std::filesystem::path out;
  std::string map;       // only this map's textures ("dm3"); "": everything
  bool replace = false;  // what is there may be written over
  bool sounds = true;    // the sounds too
  int jpeg_quality = 92;
  RunOptions run;  // how the pipeline is run and watched; its stages are set here
};

struct ShareReport {
  uint32_t files = 0;
  uint64_t bytes = 0;  // of the file, or of all in the folder
};

bool share_upscaled(const Source& source, const std::filesystem::path& cache,
                    const ShareOptions& opts, ShareReport* report, std::string* error);

// What to do with it, for the one who gets it: where the file named `out` goes and what to switch
// on. For a person to read.
std::string share_words(const classic::content::Profile& profile, const std::filesystem::path& out);

}  // namespace ge::enhance
