// THE NAMES A GAME'S OWN PICTURES HAVE, read off its packs: what a player's picture can stand in
// for, so a pack of them can be told good from one made for another game, and a picture that names
// no folder can be put where its game looks for it.
//
//   KnownPictures known = known_pictures(files, q1_profile());
//   known.at("textures/city4_2")                               // 64 x 64
//   place_of(known, q1_profile(), "My HUD/num_0.png")          // "textures/wad/num_0.png"
//
// A name is a place as own_pictures.hpp has them, no ending: a map's texture `textures/city4_2`
// ('#' for '*'), the picture wad's `textures/wad/sbar`, the letters `textures/charsets/conchars`, a
// loose picture's own path (`gfx/conback`, `pics/conchars`, `menu/art/fight_0`), a model's skin
// `progs/player.mdl_0` and `textures/models/player_0`. A player's packs are not counted.
//
// ge:summary The names and sizes of a game's own pictures, and where a loose picture belongs
// ge:keywords known-pictures texture-names miptex wad lumps skins place_of texture-pack hud charset
// ge:skill classic
// ge:test tests/classic_content_own_packs_test.cpp
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace ge::classic::content {

struct PictureSize {
  int width = 0, height = 0;  // 0: not looked at (a game whose pictures are full-colour files)
  std::vector<std::string> maps{};  // the maps that hold it, where a map holds its textures
};
using KnownPictures = std::map<std::string, PictureSize, std::less<>>;

KnownPictures known_pictures(const SearchPath& files, const Profile& content);

// The place without the ending a map of a surface adds (`textures/city4_2_norm` is a map of
// `textures/city4_2`; own_maps.hpp): `stem` itself when it has none.
std::string_view without_map_ending(std::string_view stem);

// Where the picture `path` of a pack or a folder belongs in the game, its ending kept: by the
// folders in its path where they say it, else by which of the game's own pictures has its name.
// A name the game does not have is a texture's, and one in a folder that says nothing is that
// folder's (`dm3/x.png`, `textures/dm3/x.png`): take a folder round a whole pack off first.
std::string place_of(const KnownPictures& known, const Profile& content, std::string_view path);

// The letters' place, no ending ("textures/charsets/conchars", "pics/conchars", "gfx/2d/bigchars").
std::string_view letters_place(const Profile& content);

}  // namespace ge::classic::content
