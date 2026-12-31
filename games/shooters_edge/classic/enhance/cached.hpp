// THE CACHE READ BACK BY A GAME: where the enhanced copy of the packs a game is playing lies on
// this machine, and its pictures handed to the renderers in place of the pack's own: a wall's
// texture upscaled, a model's skin upscaled. Each is looked up by the pack's own name and checked
// against the size the game has for it, so a stale or foreign cache never draws a wrong picture:
// anything missing or mismatched leaves the pack's own.
//
// - `find_cache` (and `content_cache`, by a game's search path): the folder of the packs
// (cache.hpp's `pack_dir` of their `set_key` under the root),
//   when its textures' stage has finished there.
//   In a browser, what the hub sent of that game (sent.hpp), its pictures packed small.
// - `cached_texture`: textures/<name>/albedo.png at 1, 2, 4 or 8 times the pack's size, as sRGB
//   RGBA with alpha 255 where emissive.png glows (the classic's fullbright texels: lit by nothing
//   but themselves). The liquids' and the sky's textures are left to the pack: the renderers
//   draw those their own way. The BSP scene never asks for them (draw_data.cpp, by the kinds the
//   map marks: a 38 map's warp and sky flags); this reader also refuses Quake's by name ('*' or
//   "sky"), for a caller with no map.
// - `cached_surface`: the same texture's relief for a modern renderer to light it with, packed into
//   one RGBA picture the albedo's size: the normal's x and y (tangent space, +Y up the picture),
//   the height (255 the top) and the roughness, as relief.png holds them (an earlier cache's
//   normal.png, height.png and roughness.png are read too).
// - `cached_skins`: models/<name>/skin<k>.png, each skin of a model, the same size rule.
// - `cached_picture`: pictures/enhanced/<name>.png, a 2D picture of the pack's (the status bar's,
//   the menus', the font sheet; pictures.hpp's names) upscaled with its see-through texels at alpha
//   0, the same size rule; a HUD or a menu draws it at that many picture pixels a pixel.
// - `cached_skin`: skins/<the picture's path without its ending, as a folder name>/albedo.png, a
//   picture a model is painted with (Quake III's figures and things), its alpha the glow; alpha.png
//   beside it when the picture has see-through texels of its own. The same size rule.
// - `cached_rebake`: lightmaps/<map>.gerb, the map's light rebaked (lightmaps.hpp), when it is
//   whole and made for a map of the same vertices; lightmaps/<map>.src.gerb the same light made
//   from the sources the player sees (`sourced`: brush/light_sources.hpp, r_light_sources 2).
// - `cached_sound`: sounds/<name> (its letter case ignored), a sound cleaned and brought to 48 kHz
//   (sound.hpp), as the WAV the sounds' stage wrote; a game plays it in place of the pack's under
//   s_upscale.
//
// ge:summary The enhanced cache read back by a game: the pack's folder, textures and skins by name
// ge:keywords classicenhance cache read find_cache cached_texture cached_skins albedo emissive
// ge:keywords cached_surface normal-map height-map roughness relief parallax
// ge:keywords upscaled texture skin replace renderer atlas cached_rebake gerb rebake bounce
// ge:keywords cached_picture pictures 2d-art hud menu conchars density
// ge:keywords cached_sound enhanced-sounds s_upscale any-case cached_skin skin-albedo
// ge:keywords content_cache game-caches of_file remix other-game cache-by-file
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_cached_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "brush/rebake.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic {

// The cache folder of the pack with these bytes under `root` (default_cache_root() when empty);
// an empty path when neither its textures nor its pictures were enhanced there. The pack's digest
// is worked once for the bytes where they lie (any thread), so asking again is a few file lookups.
std::filesystem::path find_cache(std::span<const uint8_t> pack,
                                 const std::filesystem::path& root = {});
// The same for a set of packs, first to last (the full game's pak0, pak1 ...), keyed as the
// pipeline keys them (cache.hpp's `set_key`), so the full game finds its own cache.
std::filesystem::path find_cache(std::span<const std::span<const uint8_t>> packs,
                                 const std::filesystem::path& root = {});
// The same, each pack's file on disk beside it (`paths`, "" for one held only in memory): a
// digest worked out once is kept in the root's `pack-digests.tsv` by the file's path, size, write
// time and a probe of its ends, so a later run finds the cache without reading the packs through.
std::filesystem::path find_cache(std::span<const std::span<const uint8_t>> packs,
                                 std::span<const std::string> paths,
                                 const std::filesystem::path& root = {});
// The enhanced cache a game reads for the packs its search path mounts (`find_cache` under `root`,
// the default root when empty): the mission pack's cache laid over the base game's when it was
// made (shooters_edge/classic/content/files.hpp's `content_packs_with_mission`), else the base
// game's own
// (`content_packs`), else an empty path. For a search path of a game's second program
// (`SearchPath::multiplayer`) it is that program's folder in the cache (cache.hpp's `program_dir`)
// when there is one: every reader below, handed it, looks there first and then in the pack's.
std::filesystem::path content_cache(const classic::content::SearchPath& path,
                                    const std::filesystem::path& root = {});
// The same for the packs of `game` alone where the search path mounts several games' (classic
// remix), its mission pack in the folder `pack` laid over them ("": those mounted).
std::filesystem::path content_cache(const classic::content::SearchPath& path,
                                    const classic::content::Profile& game,
                                    std::string_view pack = {},
                                    const std::filesystem::path& root = {});

// EVERY GAME'S CACHE BEHIND ONE SEARCH PATH: a remix draws one game's things in another, and each
// file's enhanced copy is in the cache of the game the file came from. Each game's cache is looked
// for when its first file is asked about; any thread may ask. `files` is kept by address.
class GameCaches {
 public:
  GameCaches(const classic::content::SearchPath& files, const classic::content::Profile& played,
             std::filesystem::path root = {});
  // The cache of the game the file `name` came from: the played game's for a file no other game's
  // folder holds (a mod's); an empty path when that game was not enhanced. A picture's name finds
  // its `.jpg` too, as the games' own lookup does.
  std::filesystem::path of_file(std::string_view name);
  // The cache of `game`, with its mission pack in the folder `pack` over it ("": those mounted).
  std::filesystem::path of_game(const classic::content::Profile& game, std::string_view pack = {});
  std::filesystem::path of_played() { return of_game(played_); }

 private:
  const classic::content::SearchPath& files_;
  const classic::content::Profile& played_;
  std::filesystem::path root_;
  std::mutex lock_;
  std::map<std::string, std::filesystem::path> found_;  // by "<game id>/<pack>"
};

// The folder texture `name`'s maps are read from: the second program's own when `dir` is its folder
// and it holds the texture, else the pack's.
std::filesystem::path texture_folder(const std::filesystem::path& dir, std::string_view name);

// The enhanced copy of texture `name` (the pack's w x h) into `rgba`: (w k) x (h k) x 4, k the
// cache's scale. False (and `rgba` untouched) when there is none of a size that fits.
bool cached_texture(const std::filesystem::path& dir, std::string_view name, uint32_t w, uint32_t h,
                    std::vector<uint8_t>* rgba);

// The relief of texture `name` whose enhanced albedo is `w` x `h` (cached_texture's size) into
// `rgba`: w x h x 4, each texel the normal's x and y (0.5 flat), the height (1 the top) and the
// roughness, as bytes. False (and `rgba` untouched) when it is missing, of
// another size, or the texture is one cached_texture leaves to the pack.
bool cached_surface(const std::filesystem::path& dir, std::string_view name, uint32_t w, uint32_t h,
                    std::vector<uint8_t>* rgba);

// The enhanced skins of model `name` (the file's stem, "soldier" for progs/soldier.mdl), each
// at a multiple of the pack's `w` x `h`; false when the cache has none.
bool cached_skins(const std::filesystem::path& dir, std::string_view name, uint32_t w, uint32_t h,
                  std::vector<assets::Image>* skins);

// The enhanced copy of picture `name` (pictures.hpp's: `sbar`, `conchars`, `gfx/qplaque`; the
// pack's `w` x `h`) into `*out`; the multiple of `w` x `h` it is at (1, 2, 4 or 8), 0 (and `*out`
// untouched) when the cache has none of a size that fits.
uint32_t cached_picture(const std::filesystem::path& dir, std::string_view name, uint32_t w,
                        uint32_t h, assets::Image* out);

// The enhanced copy of the model picture at `path` ("models/players/sarge/band.tga"; the pack's
// `w` x `h`) into `*out`: the albedo, its alpha the picture's own see-through (alpha.png; 255 with
// none); the glow (the albedo's alpha) into `*glow` when it is given. The multiple of `w` x `h` it
// is at (1, 2, 4 or 8), 0 (and both untouched) when the cache has none of a size that fits.
uint32_t cached_skin(const std::filesystem::path& dir, std::string_view path, uint32_t w,
                     uint32_t h, assets::Image* out, assets::Image* glow = nullptr);

// The ending before ".gerb" of a map's light made from the sources the player sees.
inline constexpr const char* kSourcedRebake = ".src";

// The rebaked light of map `name` (the file's stem, "e1m1" for maps/e1m1.bsp) made for a map of
// `vertices` vertices; false (and `out` untouched) when the cache has none, it does not read, or it
// was made for another map (`vertices` 0: whatever map's, the caller holds its `lm` to two numbers
// a vertex; a load reads it beside its map). `sourced`: the light made from the sources the player
// sees.
bool cached_rebake(const std::filesystem::path& dir, std::string_view name, size_t vertices,
                   brush::Rebaked* out, bool sourced = false);

// The enhanced copy of sound `name` (its path under the game's sounds folder,
// "weapons/rocket1i.wav" under Quake's `sound/`) as WAV bytes into `*wav`; false (and
// `*wav` untouched) when the cache has none or the name climbs out of the folder.
bool cached_sound(const std::filesystem::path& dir, std::string_view name,
                  std::vector<uint8_t>* wav);

}  // namespace ge::classic
