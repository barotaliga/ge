// WHERE EACH ENHANCED FILE LIES IN A PACK'S CACHE FOLDER (cache.hpp), said once for the stages that
// write them and the readers that draw them.
//
//   <pack>/upscaled/                    what other clients read too, under the names they look for:
//     textures/<texture>.png            a wall, a floor, a liquid ('*' written '#')
//     textures/<texture>_luma.png       and what of it shines by itself
//     textures/<sky>_solid.png, _alpha  a sky's two layers
//     textures/models/<model>_<k>.png   a model's skins, `_luma` beside those that glow
//     textures/wad/<picture>.png        the picture wad's (the status bar's, the numbers)
//     textures/charsets/conchars.png    its letters
//     gfx/<picture>.png                 the loose pictures (the menus')
//     sound/<path>.wav                  the sounds
//   <pack>/relief/textures/<texture>.png  a wall's bumps, which this engine alone reads
//   <pack>/models/<model>.skins         where a model's skins are, a line each, when they are kept
//                                       under names of the game's own
//
// `upscaled/` IS A DROP-IN FOLDER: copied, zipped or packed as it is, it is what ezQuake loads from
// a game folder or a pack. Nothing goes in it that another client would trip over: what is only
// ours lies beside it. A picture there holds its own see-through in its alpha.
//
// Quake II's and the later games' pictures have paths, and a client of theirs reads a picture under
// the path it replaces: their walls keep `textures/`, their skins and pictures lie under their own
// path (`models/monsters/tank/skin.png`, `pics/tag1.png`, `gfx/2d/bigchars.png`).
//
// A second program's own copies lie the same way below its folder (`program_dir`).
//
// A CACHE FROM BEFORE this layout (a folder a texture, `pictures/enhanced/`, `sounds/`) is moved
// over once, by renaming, when it is first found: `settle_layout`. Nothing is drawn again.
//
// ge:summary Where every enhanced file lies in a pack's cache: the drop-in folder and what is ours
// ge:keywords cache layout upscaled drop-in ezquake textures luma _luma charsets wad external
// ge:keywords texture_file skin_file picture_file sound_file relief_file settle_layout migrate move
// ge:keywords replacement-textures other-clients file-names
// ge:skill classic enhance
// ge:test tests/classic_enhance_layout_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ge::classic {

inline constexpr const char* kDropIn = "upscaled";

// Every path below is under a pack's folder or its second program's (`program_dirs`), with '/'
// between its parts, and never leaves it whatever the name holds.

// Texture `name`'s colours.
std::filesystem::path texture_file(std::string_view name);
// What of the picture `file` shines by itself: `<file>_luma.png`.
std::filesystem::path luma_file(const std::filesystem::path& file);
// The relief of the texture whose colours are `file`.
std::filesystem::path relief_file(const std::filesystem::path& file);
// Skin `k` of the model `model_name` names.
std::filesystem::path skin_file(std::string_view model, size_t k);
// The picture a pack keeps at `path` (its ending left off or not), under that path.
std::filesystem::path painted_file(std::string_view path);
// The 2D picture `name`: a wad's by its name alone (`sbar`), a loose one by its path (`gfx/pause`).
std::filesystem::path picture_file(std::string_view name);
// The sound `name` below the pack's folder of sounds; the letters' case kept.
std::filesystem::path sound_file(std::string_view name);

// A model's skins, first to last, that are kept under `dir`: by its list where it has one, else
// `skin_file`s until one is missing.
std::vector<std::filesystem::path> skin_files(const std::filesystem::path& dir,
                                              std::string_view model);
// The list of a model whose skins lie elsewhere, below the pack's folder.
std::filesystem::path skins_list(std::string_view model);

enum class Layout : uint8_t {
  none,    // no such folder, or one that could not all be moved over
  moved,   // moved over from an earlier layout, and not yet looked over by the pipeline
  settled  // as described above
};
// The pack's folder `dir` brought to this layout. Any thread, and any number of programs at once.
Layout settle_layout(const std::filesystem::path& dir);
// Says a moved one was looked over: its skies split and its skins named as the game's files are.
bool mark_settled(const std::filesystem::path& dir);

}  // namespace ge::classic
