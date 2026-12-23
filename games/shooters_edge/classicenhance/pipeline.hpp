// THE PIPELINE: a verified pack (source.hpp) enhanced into the local cache (cache.hpp), stage by
// stage, in a fixed order:
//
// 1. **pack**: the pack itself, unchanged, with `source.txt` (how it was found and verified) and
//    `NOTICE.txt`.
// Every stage finds its assets by the source's content profile (profile.hpp): the paths below
// are Quake's row.
//
// 2. **textures**: every texture of every map in the pack (`maps/*.bsp`), once each by name,
//    enhanced (texture.hpp) into `textures/<name>/`, with `textures/index.txt`: the pixels the map
//    carries, or, for a family that keeps them outside, the texture's own wall texture file
//    (`textures/<name>.wal`, a texture some face is drawn with). Its material is the map's sky and
//    liquid marks, else the words of the content row (`Profile::words`). Textures nobody sees
//    drawn (`never_drawn`, a sky kept outside, a file missing) are left out.
//    **redrawn**: when the run's upscaler keeps its walls apart (`RunOptions::upscaler`,
//    `r_upscaler` 2; redrawn.hpp), the same walls and floors drawn again by it into a folder of its
//    own beside `textures/`, several at once, recorded under that folder's name; skipped otherwise.
//    No other stage reads it, so a change of upscaler makes nothing else again.
// 3. **lightmaps**: each map's light (lightmaps.hpp) into `lightmaps/`.
// 4. **sounds**: every sound in the pack (`sound/**.wav`) enhanced (sound.hpp) to 48 kHz 16-bit
//    WAV under `sounds/` at the same relative path, with `sounds/index.txt`.
// 5. **models**: every model and sprite in the pack (`progs/*.mdl`, `progs/*.spr`; models.hpp)
//    as glTF with enhanced skins under `models/`, sprites' frames under `sprites/`, and
//    `replaced.txt`: what the engine draws in their place (replace.hpp).
// 6. **pictures**: the pack's 2D art (pictures.hpp: the wad's pictures and font sheet, the
//    `gfx/` pictures) in the palette's colours under `pictures/<name>.png`, unscaled, and
//    upscaled the textures' way (`enhance_picture`, at the textures' scale and by their upscaler)
//    under `pictures/enhanced/<name>.png`, with `pictures/index.txt`.
//
// **A full-colour game** (no palette in its row: Quake III Arena) is read in place through its
// search path (`Source::files`); no pack is copied. Its textures are its maps' face pictures
// (`files_textures`); its lightmaps rebake its 46 maps; its sounds are every WAV under the sounds'
// folder; its models stage enhances every picture under the models' folder (the skins its models
// name) into `skins/<safe name>/` the textures' way, with `skins/index.txt`; its pictures stage
// upscales every picture under the pictures' folder with its alpha as drawn into
// `pictures/enhanced/<path without the ending>.png` (`cached_picture`'s name), a glyph sheet a
// cell at a time.
//
// **A release with remade sounds** (a known set marked `remade_sounds`, known_sets.hpp: the
// remaster, whose sounds are 44.1 kHz 16-bit): its sounds stage writes nothing and records a key
// of its own, the packs' sounds left as they are. Its textures and models are the original's
// 8-bit pictures and skins, so every other stage runs as for any pack.
//
// A stage whose recorded key (its version and options) matches is skipped; `RunOptions::force`
// reruns it. `RunOptions::only` runs the named stages alone (the ones before them must have run).
// A report says per stage whether it ran, what it wrote and how long it took. While it runs it
// reports each stage's start, items and end to `RunOptions::progress` (progress.hpp draws them),
// and stops between items once `RunOptions::cancel` is set. A stage cut off between items (the
// cancel, a kill, a failure) resumes: its journal (`<stage>.partial`, its key and each finished
// item) lets a rerun with the same key skip every item already written, so a long bake goes on
// where it stopped; a changed key or `force` starts the stage over. The pack and models stages
// have no journal.
//
// ge:summary The enhancement pipeline's stages, pack to pictures, into the cache
// ge:keywords pipeline stage pack textures lightmaps sounds models run skip force cache enhance
// ge:keywords pictures resume journal partial cut-off remade-sounds remaster left-alone
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_pipeline_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/classic/enhance/upscalers.hpp"
#include "shooters_edge/classicenhance/lightmaps.hpp"
#include "shooters_edge/classicenhance/models.hpp"
#include "shooters_edge/classicenhance/sound.hpp"
#include "shooters_edge/classicenhance/source.hpp"
#include "shooters_edge/classicenhance/texture.hpp"

namespace ge::classicenhance {

enum class Stage : uint8_t { pack, textures, redrawn, lightmaps, sounds, models, pictures };
inline constexpr Stage kStages[] = {Stage::pack,      Stage::textures, Stage::redrawn,
                                    Stage::lightmaps, Stage::sounds,   Stage::models,
                                    Stage::pictures};
const char* stage_name(Stage s);
// The stage named `name`; false when none is.
bool stage_named(const std::string& name, Stage* out);

// 2: a rerun removes the maps it does not make (a stale glow drawn on Quake II's walls).
inline constexpr int kTextureStageVersion = 3;
inline constexpr int kSoundStageVersion = 1;
inline constexpr int kPictureStageVersion = 2;  // 2: each picture also enhanced (enhance_picture)

// What the pipeline reports while it works (progress.hpp's board reads it): a stage started
// (with its item count), an item done, a stage finished, skipped or failed.
struct Progress {
  enum class Kind : uint8_t { started, item, finished, skipped, failed };
  Kind kind = Kind::started;
  Stage stage = Stage::pack;
  uint32_t done = 0, total = 0;  // items: done so far (item, finished), in the stage (started)
  std::string item;              // the item's name (item), the reason (skipped, failed)
  const assets::Image* before = nullptr;  // a texture's item: the pack's picture
  const assets::Image* after = nullptr;   // and its enhanced albedo
};

struct RunOptions {
  EnhanceOptions textures;
  SoundOptions sounds;
  ModelOptions models;
  LightmapOptions lightmaps;
  bool force = false;
  std::vector<Stage> only;  // empty: every stage
  // At most this many textures (0: all), for a quick look; recorded in the stage's key.
  uint32_t texture_limit = 0;
  // Only these maps (by name, e.g. "q3dm17"; empty: every map) for the textures and the light of
  // a full-colour game, for a quick look at one map; recorded in the stages' keys.
  std::vector<std::string> maps;
  // The game's pictures read from the bottom row up (its profile's `tga_from_bottom`, set by the
  // pipeline), recorded in the textures' key: a set made before the game stated it is made again.
  bool tga_from_bottom = false;
  // The game's surfaces are materials whose own light the modern look plays over their pictures
  // (set by the pipeline for a full-colour game), so that light is not painted into them; recorded
  // in the textures' keys: a set made with it painted in is made again.
  bool light_played = false;
  // The SHA-256 of the trained upscaler's weights to read from the cache's weights folder
  // (`open_cached_upscaler`) when `textures.network` is unset and the scale is 4: an EnhanceJob
  // (progress.hpp) opens them on its own thread and upscales by them, else by the kernel. Nothing
  // is fetched. `apply_bakes` sets the published weights' unless `r_upscaler` is 0; empty: the
  // kernel.
  std::string cached_network;
  // The upscaler asked for (classic/enhance/upscalers.hpp's rows, r_upscaler): one that draws the
  // walls apart runs the redrawn stage; the kernel and the network are `textures.network`'s.
  int32_t upscaler = classic::kDefaultUpscaler;
  // Called with each report, one at a time (the redrawn stage's from its workers); none: no
  // reports.
  std::function<void(const Progress&)> progress;
  // Checked between items: once true, the stage running fails with "cancelled".
  const std::atomic<bool>* cancel = nullptr;
};

struct StageResult {
  Stage stage = Stage::pack;
  bool ran = false;    // false: skipped, up to date (or not asked for)
  uint32_t files = 0;  // files written
  double seconds = 0;
  std::string note;  // what it did, in a line
};

struct RunReport {
  std::filesystem::path dir;  // the pack's cache folder
  std::vector<StageResult> stages;
};

// The pipeline over `source` into `root` (default_cache_root() when empty); false with the
// reason in `*error`, the stages done so far kept.
bool run_pipeline(const Source& source, const std::filesystem::path& root, const RunOptions& opts,
                  RunReport* report, std::string* error);

// One map's textures, as the textures stage reads them out of the pack: the pixels the map
// carries, or its own wall texture file's (`textures/<name>.wal`) for a family that keeps them
// outside.
struct PackTexture {
  std::string name, map;  // the texture's name and the first map that carries it
  int width = 0, height = 0;
  std::vector<uint8_t> indexed;
  TextureMarks marks;  // the map's sky and liquid marks
  // A full-colour game's texture (no palette): its picture, and its glow one byte a texel (over
  // 127 lights itself); `indexed` is then empty.
  assets::Image rgba;
  std::vector<uint8_t> glow;
  // A game of two programs: the second's own picture under a name the first draws another by, kept
  // in the second's folder of the cache (classic/enhance/cache.hpp's `program_dir`).
  bool second = false;
};
// The palette and every drawn texture of every map in `pack` (the profile's maps), once each by
// name, in the order the maps (sorted by path) and their texture lumps give; false with the reason.
bool pack_textures(std::span<const uint8_t> pack, classic::Palette* palette,
                   std::vector<PackTexture>* out, std::string* error,
                   const classic::content::Profile& profile = classic::content::q1_profile());
// A full-colour game's textures (Quake III Arena's): every map the search path holds, each
// texture the one picture its faces show (content/open.hpp's `map_textures`, without the light a
// material's later stages play over it: a sign that blinks), hidden and never-drawn ones left out,
// once each by name, maps in `map_names` order; false with the reason. `maps` (not empty) keeps
// only those maps.
bool files_textures(const classic::content::SearchPath& files,
                    const classic::content::Profile& profile, std::vector<PackTexture>* out,
                    std::string* error, std::span<const std::string> maps = {});

}  // namespace ge::classicenhance
