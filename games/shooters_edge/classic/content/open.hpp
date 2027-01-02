// THE OPEN CALLS EVERY SHOOTER GAME SHARES: a classic game's files read by what they are, never by
// which game they came from, through the search path (content/files.hpp). A map of the 38 family
// copied into Quake's folder draws with its wall textures, a model is read by its kind,
// so the games' files mix where a remix asks, and a later classic game reads them with no code of
// its own. A game's adapter (Shooter's Edge's client/module/game_adapter.hpp) is a table of these
// and the few calls that are truly its own (its pictures, its menu, its demos, its held weapons).
//
// - **map_info**: one map's name, title (the world's message), family and texture count, the map
//   found by the content row's maps (`maps/<name>.bsp`).
// - **map_textures**: a map carrying its pictures (29, BSP2) gives them; a 38 map's come
//   from their wall texture files (`textures/<name>.wal`, bsp/wal.hpp); then the player's own
//   picture of a texture's name stands in (own_pictures.hpp: `textures/<map>/<name>`,
//   `textures/<name>`, a `*` written `#`), with the maps he gives beside it (own_maps.hpp).
//   A 46 map's textures are materials: each is the one picture its faces show, with how they
//   are drawn (cut, a window, hidden, what lights them, what glows: bsp/material_face.hpp).
// - **open_model** by the file's kind: `.mdl`, `.md2`, `.md3` and `.mdc` (morph targets; a `.mdl`
//   skin replaced by the player's `<model>_<n>`, or `textures/models/<its name>_<n>`; a `.md2`'s
//   skins read from their pictures, the player's of the same name over them; a `.md3`'s first
//   picture read in full colour), `.spr` and `.sp2`, `.bsp`, and a skeletal `.iqm` (or a file whose
//   first bytes say it is one) posed into frames. The player's maps beside a skin come with it.
// - **open_picture**: a full-colour picture by the kind its name ends in (`.tga`, `.jpg`, `.png`,
//   `.pcx`), a `.tga` the files do not hold read from the `.jpg` of the same name: how a game
//   whose pictures are true colour (Quake III Arena) names them.
// - **open_sound**: a sound under the content row's sound folder (`sound/`), read from its WAV.
// - **find_config**: a config file `exec` names, from the files (never a path climbing out).
// - **open_entity_file**: the first of a list of entity files (`.ent`, a map's entities as text)
//   the files hold, parsed: the text that replaces a map's own. A file too small or one that does
//   not parse stops the search, said in `said`; none found leaves the map's own.
// - **open_locations**: a map's place names, `locs/<map>.loc`, into `Locs` (locs.hpp).
// - **stand_in**: the first PNG or TGA of a list of stems the files hold, read; one that will not
//   read is named on the status line and the next is tried.
//
// These are load-time calls, never a frame's.
//
// ge:summary The open calls every shooter game shares: models by kind, sounds, map textures, maps
// ge:keywords content open_model open_sound map_textures map_info find_config open_locations
// ge:keywords stand_in replacement-texture replacement-skin model-form opened-model wal iqm
// ge:keywords mixed-files remix load-time open_entity_file entity-file ent-file
// ge:keywords open_picture tga jpg jpeg full-colour true-colour picture-by-kind md3
// ge:skill classic shooter
// ge:test tests/classic_content_open_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "audio/pcm.hpp"
#include "bsp/map.hpp"
#include "bsp/material.hpp"
#include "bsp/pictures.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/locs.hpp"

namespace ge::classic::content {

// `s` in lower case (ASCII), for matching a file's name or extension.
std::string folded(std::string_view s);

// What a map is, read off its file.
struct MapInfo {
  std::string name;   // as the game names it ("dm6")
  std::string title;  // the world's message, "" when it has none
  bsp::Family family = bsp::Family::v29;
  uint32_t textures = 0;
};

// The shared form a model file is read into.
enum class ModelForm : uint8_t { none, morph, sprite, brush };

// A model the files hold, read.
struct OpenedModel {
  ModelForm form = ModelForm::none;
  morph::Model morph;    // form morph
  morph::Sprite sprite;  // form sprite
  bsp::Map brush;        // form brush
  // A full-colour picture with alpha standing in for each of `morph`'s skins (width 0: none).
  std::vector<assets::Image> skins;
  // The maps a player gives with each of them (own_maps.hpp); empty, or one a skin.
  std::vector<bsp::SurfaceMaps> maps;
  // Those pictures are the model's own as its game shipped them (a full-colour game's, another
  // game's palette's), not one a player put beside it: its enhanced copies may stand in for them.
  bool own_colours = false;
};

// The map `name`: false with the reason and the next step (a player's words) when the files do
// not hold it or it does not read.
bool map_info(const SearchPath& files, const classic::content::Profile& content,
              std::string_view name, MapInfo& out, std::string& error);
// The map's textures' pixels, one entry a texture in the map's order (see above); `store` holds
// the bytes of wall texture files read loose.
// `light_played`: for a renderer that plays a 46 map's light-adding stages over its frame
// (bsp/material_face.hpp's `material_pictures`). `reads`: how a 46 map's scripts are read, its
// own game's rules (materials.hpp's `material_rules_of_map`): read by another game's, a name that
// only the map's game finds comes back with no picture. `guests`: another game's scripts under the
// played game's read by these (materials.hpp's `open_materials`); null: by `reads` too.
std::vector<bsp::MapPicture> map_textures(const SearchPath& files, std::string_view map,
                                          std::span<const uint8_t> map_file,
                                          std::vector<uint8_t>& store, bool light_played = false,
                                          const bsp::MaterialOptions& reads = {},
                                          const bsp::MaterialOptions* guests = nullptr);
// The model `name` ("progs/armor.mdl"): false with `error` empty when the files do not hold it,
// else with why it did not read.
bool open_model(const SearchPath& files, const std::string& name, OpenedModel& out,
                std::string& error);
// The sound `name` ("weapons/r_exp3.wav") under the content row's sound folder, or the file that
// stands for it under another ending (sound_files.hpp): false with `error`
// empty when the files do not hold it.
bool open_sound(const SearchPath& files, const classic::content::Profile& content,
                const std::string& name, audio::Pcm& out, std::string& error);
bool find_config(const SearchPath& files, std::string_view name, std::string& text);
bool open_locations(const SearchPath& files, std::string_view map, ge::classic::Locs& out);
// The first of `candidates` (paths in the files) the files hold, its text in `text` and its
// entities in `parsed`: true with `said` "Loaded entity string from <file>". False with nothing in
// `said` when none is there; false with what failed in `said` when the first found is too small
// or will not parse (the search stops there: the map keeps its own).
bool open_entity_file(const SearchPath& files, std::span<const std::string> candidates,
                      std::string& text, std::vector<bsp::Entity>& parsed, std::string& said);
// THE PICTURE `name` ("textures/base_wall/concrete.tga", "gfx/2d/bigchars"), read by the kind its
// name ends in, any letter case: `.tga` (a name with no ending is read as one), `.jpg`, `.png` or
// `.pcx` (through the file's own palette). A `.tga` the files do not hold, or one that does not
// read, is read from the `.jpg` of the same name: a map's surfaces name every picture `.tga`
// whichever of the two its pack keeps. Opaque where the file holds no alpha, rows from the top;
// a `.tga` of a game that paid its header's row order no heed (profile.hpp's `tga_from_bottom`) is
// laid out as that game did.
// Nothing when no file is there (`why` left empty) or it does not read (`why` says which file and
// what failed); `found` is the path of the file read.
// A player's own picture of the name stands in for the game's (own_pictures.hpp), a texture's for
// the map `map` first: `own` says so, and `found` is then its place, with no ending.
std::optional<assets::Image> open_picture(const SearchPath& files, std::string_view name,
                                          std::string* found = nullptr, std::string* why = nullptr,
                                          bool* own = nullptr, std::string_view map = {});
// A FILE FOR ART THAT CUTS ITS PICTURES BY THE PACK'S PIXELS (a menu's letters, its buttons):
// `find_file`, but a `.tga` the player has a picture of his own for is his, as a `.tga` of the size
// the pack's has. A map's or a figure's picture (`levelshots/`, `models/`), laid whole in a box,
// keeps his size. `own_larger` gives the sharp one for such art to wear.
std::span<const uint8_t> find_art(const SearchPath& files, std::string_view name,
                                  std::vector<uint8_t>& store);
// The player's own picture `name` (no ending) for art cut at `w` x `h`: the whole multiple of that
// size nearest his (kLargestOwnArt at most) into `out`, and the multiple; 0 when he has none.
inline constexpr int kLargestOwnArt = 8;
uint32_t own_larger(const SearchPath& files, std::string_view name, int w, int h,
                    assets::Image* out);
// What a player gives for the game's full-colour picture `p.base` (a thing's skin: no map holds
// it), into `p`: his own picture of it with `own`, and the maps beside his or beside the game's own
// name (own_maps.hpp). Nothing on a server that checks packs.
void dress_picture(const SearchPath& files, std::string_view map, bsp::MapPicture& p);
// The first picture of `stems` the files or the player's texture packs hold (own_pictures.hpp),
// read; one that will not read is named (`own` says what is drawn instead) and the next is tried.
std::optional<assets::Image> stand_in(const SearchPath& files, std::span<const std::string> stems,
                                      const std::string& own);

}  // namespace ge::classic::content
