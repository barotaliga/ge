// THE PLAYER'S OWN PICTURES: high-resolution textures, skins and their maps a player puts in the
// game's folder, found the same way in every classic game, over whatever the game's packs hold.
//
// WHERE. A texture `city4_2` of map `dm3` is looked for in `textures/dm3/city4_2`, then the map's
// group's folder (map_groups.hpp), then `textures/city4_2`: the most particular place wins. A name
// that has folders of its own keeps them (`textures/e1u1/floor1_1`,
// `textures/q3dm17/base_wall/concrete`). A '*' in a name is written '#'. In each place `.png`,
// `.tga`, then `.jpg`; or `<name>.link`, a text file whose first line names another file under
// `textures/`, for textures that share one picture.
//
// WHOSE FILE. In one place the game folder's loose file wins, then a texture pack's (below), then
// what the packs of the game itself hold. A game whose own pictures are full-colour files (its
// `over` below) is different in one thing: its own pictures are not a player's, so only a loose
// file or a texture pack stands in, and only over a picture of the same folder or one mounted
// before it: what a mission pack or a mod changed stays changed. The order the game loads its own
// packs in is untouched. On a server that checks packs (`SearchPath::pure`) no player's file is
// read.
//
// TEXTURE PACKS: any `.pk3`, `.pak`, `.zip` or `.pkz` lying in a game folder's `textures/` itself
// (`id1/textures/dm3.pk3`; one named with a first '_' is off). Its name says nothing about what is
// in it; where each file belongs is read off its path, whichever way it was packed:
//   textures/x.png, x.png, mypack/textures/x.png, id1/textures/x.png   ->  textures/x.png
//   dm3/x.png, textures/dm3/x.png                                       ->  textures/dm3/x.png
//   mypack/x.png (one folder round everything, no map of that name)     ->  textures/x.png
//   progs/player.mdl_0.png, gfx/conback.png                             ->  as they stand
// Of two packs with the same file the later by name wins.
//
// `refresh_own` lists the player's files as they are on disk now; a map's read calls it, so a
// texture dropped in is seen at the next map. Copies of a search path share the listing.
//
// ge:summary A player's own textures, skins and texture packs found over the game's, in every game
// ge:keywords own-pictures replacement-texture texture-pack textures-folder pk3 loose-files link
// ge:keywords high-resolution hires stand-in own_places find_own refresh_own own-shelf
// ge:keywords where_own which-file-wins per-map-texture 24bit external-texture wrapper-folder
// ge:skill classic vfs
// ge:test tests/classic_content_own_pictures_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "assets/image.hpp"
#include "vfs/search.hpp"

namespace ge::classic::content {

struct SearchPath;

// What the player's folders held when they were last listed.
struct OwnListing {
  std::unordered_map<std::string, std::string> loose;  // under the game folder's textures/: on disk
  ge::vfs::SearchPath packs;                           // the texture packs, the last winning
  std::unordered_map<std::string, ge::vfs::FileRef> packed;   // by where each file belongs
  std::unordered_map<std::string, ge::vfs::FileRef> loosely;  // the same without a wrapper folder
  std::vector<std::string> refused;                           // packs that did not read
};
// The listing, shared by a search path's copies; each set of folders has its own.
struct OwnShelf {
  std::mutex lock;
  std::map<std::string, std::shared_ptr<const OwnListing>> by_folders;
};

// `name` as the listings hold it: lower case, '/' between folders, '#' for '*'.
std::string own_key(std::string_view name);
// Where in the game's files the entry `path` of a texture pack belongs (above, without the wrapper
// folder's rule).
std::string own_place_of(std::string_view path);

// Lists the player's files again.
void refresh_own(const SearchPath& files);

// The places the texture `name` of map `map` is looked for, the most particular first, no ending.
std::vector<std::string> own_places(const SearchPath& files, std::string_view map,
                                    std::string_view name);

// The file `name` ("textures/city4_2.png") of the player's; empty when there is none. `over`: the
// path of the game's own full-colour picture it would stand in for ("" for a game whose own
// pictures are not such files: then the packs' files are a player's too).
std::span<const uint8_t> find_own(const SearchPath& files, std::string_view name,
                                  std::vector<uint8_t>& store, std::string_view over = {});

// Which file `find_own` takes for `name`, without reading it: a loose file of the player's, one of
// a texture pack's, or one mounted with the game's own files.
enum class OwnKind : uint8_t { none, loose, packed, mounted };
struct OwnWhere {
  OwnKind kind = OwnKind::none;
  std::string path;   // loose: the file on disk
  vfs::FileRef file;  // packed: of `own->packs`; mounted: of the search path's sources
  std::shared_ptr<const OwnListing> own;
};
OwnWhere where_own(const SearchPath& files, std::string_view name, std::string_view over = {});
// What the player's folders held when last listed; null where no player's file is read.
std::shared_ptr<const OwnListing> own_listing(const SearchPath& files);

struct OwnPicture {
  std::string stem;  // the place it was found, no ending
  assets::Image image;
};
// The first picture of `places` (each with every ending and link) that reads. One that does not is
// named on the status line, `own` saying what is drawn if no other is found.
std::optional<OwnPicture> own_picture(const SearchPath& files, std::span<const std::string> places,
                                      std::string_view own, std::string_view over = {});

// The full-colour picture `name` as the game's own packs keep it, for `over`: its `.tga`, else its
// `.jpg`, whatever ending `name` has.
std::string theirs_of(const SearchPath& files, std::string_view name);
// Whether a player's picture stands in for the game's own full-colour picture `name`.
bool own_stands_in(const SearchPath& files, std::string_view name);

}  // namespace ge::classic::content
