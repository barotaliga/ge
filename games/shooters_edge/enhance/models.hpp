// THE MODELS STAGE: every vertex-animated model and sprite in the pack, enhanced into the cache
// so a game can load them like any other asset.
//
// - A model (`progs/<name>.mdl`) becomes `models/<name>.glb`: its skins enhanced by the texture
//   enhancer (glowing texels as an emissive picture), its mesh smooth-shaded with every frame's
//   own normals, every frame a morph target and its frames played as clips (`morph::write_glb`),
//   in metres; the facets stay as built, so the silhouettes are the ones the artists drew.
//   Each skin is a picture of its own too (layout.hpp), the ones the game draws; `<name>.skins`
//   lists them where they are a group's or the game's own files.
// - A sprite (`progs/<name>.spr`) becomes `sprites/<name>/<frame>.png`, each frame with its
//   transparent texels (index 255) clear, at the source size.
// - The second family's models and sprites keep their pictures outside, in the game's picture
//   files (`skin_paths`, a frame's `picture`): each is read out of the pack as the game reads it.
// - A model's or sprite's name in the cache is `model_name` of its path: the path under its
//   kind's folder (`progs/armor.mdl` is `armor`, `models/items/armor/tris.md2` is
//   `items/armor/tris`), so Quake II's many `tris` models never land on one another;
//   `safe_name` (cache.hpp) makes it a folder name.
// - `models/index.txt` lists every model and sprite, and `replaced.txt` what the engine draws in
//   their place (`replace.hpp`); a replaced model with glowing parts loses those pieces, and
//   one that is all glow (a bonfire's flame) writes no file, only its index line.
//
// ge:summary The models stage: the pack's models as glTF with enhanced skins, sprites as PNGs
// ge:keywords models stage mdl spr gltf glb skin enhance sprite replaced index morph cache
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_pipeline_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>

#include "core/side_work.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/enhance/texture.hpp"

namespace ge::enhance {

// The stage's version: a rerun redoes the stage when it moves.
// 2: each skin also a picture of its own; 3: named by `model_name`, outside skins read;
// 4: an earlier run's glow pictures the run no longer makes removed; 5: drawn by the grower;
// 6: its lamps and square frames kept; 7: its reader trained on electronics.
inline constexpr int kModelStageVersion = 7;

struct ModelOptions {
  // Called with done 0 and the file count before the first file, then after each file with its
  // name, one call at a time (the files are made several at once, so in no fixed order); false
  // stops the stage (its error already set by the caller). None: not called.
  std::function<bool(const std::string& name, uint32_t done, uint32_t total)> each;
  core::Leg leg;  // how far the files are, and giving them up (core/side_work.hpp)
  // `RunOptions::sooner` and `only_sooner`, by "models/<name>" and "sprites/<name>".
  std::function<bool(const std::string& folder)> sooner;
  bool only_sooner = false;
  // The line kept of a file (by its path in the pack) an earlier run cut off made, null when it did
  // not; and the keeping of one just made. One call at a time; none: every file is made.
  std::function<const std::string*(const std::string& path)> kept;
  std::function<void(const std::string& path, const std::string& line)> keep;
  int skin_scale = 4;  // the skins' scale (1, 2, 4 or 8); the rest of the texture options apply
};

struct ModelStats {
  uint32_t models = 0, sprites = 0, files = 0, replaced = 0;
};

// Every model and sprite in the pack (the profile's kinds) into `dir` (the pack's cache folder);
// false with the reason.
bool enhance_models(std::span<const uint8_t> pack, const classic::Palette& palette,
                    const std::filesystem::path& dir, const ModelOptions& opts,
                    const EnhanceOptions& textures, ModelStats* stats, std::string* error,
                    const classic::content::Profile& profile = classic::content::q1_profile());

// The skins a cache of the earlier layout left numbered, renamed to where `enhance_models` writes
// them, and listed; false with the reason.
bool name_skins(std::span<const uint8_t> pack, const std::filesystem::path& dir,
                const classic::content::Profile& profile, std::string* error);

}  // namespace ge::enhance
