// A CLASSIC GAME'S FILES, for any shooter game that opens them: where a map, a palette or a picture
// is found by its path in the game ("maps/dm6.bsp", "gfx/palette.lmp"), whichever classic game's
// install it is (the content profile picks the base folder and the load order). The engine's search
// path (engine/vfs/search.hpp) over Quake's folders under the base folder (the install
// the game opens): the content profile's base folder first (`id1` for Quake,
// profile.hpp), then the game folder
// `-game` names over it when that is another (a mod), so a mod's file of the same path wins and
// everything else comes from the base. Each folder's files rank as the game's own client ranks
// them (content/load_order.hpp): Quake's numbered packs in number order, then its zips
// (`*.pk3`) and unpacked zips (`*.pk3dir`), then its loose files, a later one winning; the
// Quake II's loose files under its packs and zips (`*.pkz`), its rerelease archive under the base
// folder. Names are matched ignoring case. A loose file written into the game folder after it
// was opened (a demo just recorded) is found too: the game folder on disk is looked at first (the
// Quake II's: when its archives do not hold the name).
// Archives are read whole at mount and checked; a file is a view into its archive where it is
// stored unpacked.
//
// A MAP PACK (engine/vfs/map_pack.hpp: `maps/<name>.pak`, `.pk3` or `.pkz` beside where the map's
// file would be, or inside a mounted archive, holding the map and what it needs, pathed from the
// game folder) is opened when its map's file is asked for and nothing mounted holds it, in every
// game alike (the lookup and the open pack are the shooter kit's: shooter/map_pack_slot.hpp). One
// is open at a time; while it is, a name nothing mounted holds is read from it, so the map's own
// sounds, models and pictures are found by the calls that already look for them. `peek_file` reads
// a map out of its pack without opening the pack (a list of maps' titles must not swap the pack a
// running map reads from). `map_names` lists a pack's map too.
//
// ge:summary A classic game's search path: the base folder and a mod folder over it, packs, pk3s
// ge:keywords search-path basedir game-folder mod gamedir pak pk3 pack archive find_file files
// ge:keywords stands_for_game_file replaced-file player-file override
// ge:keywords on_disk_any_case any-case letter-case
// ge:keywords open_game_dir loose-files palette maps map_names content_packs archive_paths
// ge:keywords map_lit lit coloured-light lits sky_box_files sky-box skybox env content-layer
// ge:keywords client_folder search_path_text path-command files_in files_below folder-listing
// ge:keywords folders_in files_as_listed listing-order map-pack map-pak peek_file open_map_pack_of
// ge:skill classic vfs shooter
// ge:test tests/classic_content_files_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "quakec/localized.hpp"
#include "shooter/map_pack_slot.hpp"
#include "shooters_edge/classic/content/map_groups.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/search.hpp"

namespace ge::classic::content {

// THE LINKS (`link`, `softlink`; content/fs_words.hpp): read-only path rewrites, a name's
// prefix replaced by a target. Hard links rewrite every path read before it is looked up; soft
// links are tried only when the path itself is not found. The first link made that matches wins.
struct FileLinks {
  std::vector<std::pair<std::string, std::string>> hard, soft;  // name, target
  // A map read as another version of it while a server is joined (map_versions.hpp): the whole
  // path rewritten, before the links.
  std::vector<std::pair<std::string, std::string>> versions;
};

// The map pack open now (genres/shooter/map_pack_slot.hpp, where every game's lookup lives):
// shared by a search path's copies, guarded by its own lock.
using OpenMapPack = ge::shooter::MapPackSlot;

struct SearchPath {
  std::string folder;  // the game folder on disk, the mod's when one is named ("" none)
  // The folder the player's own files are written to and read from first (saves, recordings,
  // screenshots): "" the game folder (`own_folder`).
  std::string own;
  ge::vfs::SearchPath vfs;  // every source mounted, the last winning
  // How many of them, from the first, are another game's, under the played game's (classic remix):
  // its scripts are read apart from the played game's and only add to them (materials.hpp).
  size_t guest_sources = 0;
  // How a folder's archives rank, as the path was opened (load_order.hpp).
  ge::vfs::GameLayout layout;
  bool loose_first =
      true;  // the game folder's loose files on disk win (client/content/load_order.hpp)
  // Joined to a server that checks packs: a file outside the packs is read only when it is of the
  // kinds such a server lets through (`pure_loose_kind`); every other name comes from a pack.
  bool pure = false;
  // Of a game with two programs (load_order.hpp's `two_programs`): opened with the multiplayer
  // one's packs, else the single player one's.
  bool multiplayer = false;
  // How many of the first sources are the other program's own packs (`open_whole_game`).
  size_t other_program = 0;
  // The content row's `tga_from_bottom`: the game's `.tga` pictures read as stored from the bottom
  // row up, whatever their headers say (open.hpp's `open_picture`).
  bool tga_from_bottom = false;
  // The map and sky groups the lookups fall back through (map_groups.hpp), kept when the path is
  // opened again; copies share them.
  std::shared_ptr<MapGroups> groups = std::make_shared<MapGroups>();
  // The links (above), kept when the path is opened again (`fs_restart`); copies share them.
  std::shared_ptr<FileLinks> links = std::make_shared<FileLinks>();
  // Archives added over the game's by the player (`-file`, paths on disk), the last winning; kept
  // when the path is opened again, and each refused by name when it does not read.
  std::vector<std::string> added;
  // The map pack open now; dropped when the path is opened again.
  std::shared_ptr<OpenMapPack> map_pack = std::make_shared<OpenMapPack>();
  // The player's own pictures and texture packs in those folders (own_pictures.hpp), listed when
  // first asked for; dropped when the path is opened again. Null: they are not looked for, only
  // what is mounted is (the enhancer reads the game as its packs have it).
  std::shared_ptr<OwnShelf> own_shelf = std::make_shared<OwnShelf>();
  // The enhanced cache made for this path as it was opened, where none is kept on disk (a hub's
  // page: enhance/letters_cache.hpp); "" none, and the kept one is found by the packs'
  // bytes (classic/enhance/cached.hpp's `content_cache`). Copies share it.
  std::shared_ptr<std::string> made_cache = std::make_shared<std::string>();
};

// The base folder `<basedir>/<the content profile's base folder>`, the bundled client's folder over
// it when the install has one (`client_folder` below: its place names,
// fonts and pictures), and, when `game` names another, the mod folder `<basedir>/<game>` over
// them. False with the reason and the next step when the game
// folder is missing or an archive does not read. `multiplayer` picks the packs of a game whose
// two programs load differently (load_order.hpp).
bool open_game_dir(
    const std::string& basedir, const std::string& game, SearchPath& out, std::string& error,
    const ge::classic::content::Profile& content = ge::classic::content::q1_profile(),
    bool multiplayer = false);

// EVERY FOLDER'S ARCHIVES IN THEIR ORDER, where a game ranks them by name alone over the loose
// files (Quake III Arena's folders, Return to Castle Wolfenstein's): one mounted late (a pack a
// server sent) or kept apart from the install (game_homes.hpp) takes the place its name has among
// its folder's, so what is read is what the next start reads, whatever order they came in. Any
// other game's path is left as it is. True when one moved: file references taken before are stale.
bool rank_archives(SearchPath& path);

// The single player program's packs with the multiplayer one's own under them all: what a tool
// looks through to say what the game has. Never what a window plays from. Any other game: as above.
bool open_whole_game(const std::string& basedir, const std::string& game, SearchPath& out,
                     std::string& error, const ge::classic::content::Profile& content);

// Adds an archive held in memory (a pack or a zip: a test's, a lab's or a stand-in), searched
// before the ones added earlier.
bool add_archive(SearchPath& path, const std::string& name, std::vector<uint8_t> bytes,
                 std::string& error);

// Whether `name` may be read from outside the packs while joined to a server that checks packs:
// configs (.cfg), menu scripts (.menu, .game), recordings (.dm_<n>) and journals (.dat), any case.
bool pure_loose_kind(std::string_view name);

// The bundled client's own folder in the install at `root` (any case; the load order's
// `client_folder`), "" when the game has none or the install lacks it: Quake's bundle
// keeps its archives (place names, fonts) and its configs folder there, and the search path plays
// it between the base folder and the game folder.
std::filesystem::path client_folder(const std::filesystem::path& root,
                                    const ge::classic::content::Profile& content);

// The file `name` ('/' separated) under the folder `dir` on disk, each part of it matched in any
// letter case (`locs/DM2.LOC` for `locs/dm2.loc`): its path, or "" when there is none. The exact
// spelling is tried first.
std::filesystem::path on_disk_any_case(const std::filesystem::path& dir, std::string_view name);

// While one lives, this thread's `on_disk_any_case` lists each folder it walks once and answers
// from that listing after: a world's read looks up a thousand pictures the folder does not hold,
// and listing a network-mounted folder for each costs most of a second. What is written to the
// folder meanwhile is not seen until it ends, so hold one only over a read that writes nothing.
// Nested holds share the outer one's listings.
class HoldFolderListings {
 public:
  HoldFolderListings();
  ~HoldFolderListings();
  HoldFolderListings(const HoldFolderListings&) = delete;
  HoldFolderListings& operator=(const HoldFolderListings&) = delete;

 private:
  bool outer_ = false;
};

// The file at `path` ('/' separated, as the game names it): a loose file's bytes copied into
// `store` and viewed, or a view into its pack, a loose file's name matched in any letter case.
// Empty when no place has it. The links apply (FileLinks above).
// `find_file` as a reader of whole files (false: no such file), over `path` while it lives.
std::function<bool(std::string_view name, std::string& bytes)> file_reader(const SearchPath& path);

// The file `name` when a mod folder holds it, not the base folder `base` (a mod's own compiled
// rules, which the base game's stand-ins must not be taken for), into `out`; false when only the
// base folder has it, or nothing does.
bool mod_file(const SearchPath& path, std::string_view name, std::string_view base,
              std::vector<uint8_t>& out);

std::span<const uint8_t> find_file(const SearchPath& path, std::string_view name,
                                   std::vector<uint8_t>& store);

// The same, but a map read out of its map pack leaves the pack that is open as it is: for a look
// at a map that is not being played (its title in a list).
std::span<const uint8_t> peek_file(const SearchPath& path, std::string_view name,
                                   std::vector<uint8_t>& store);
// The map pack open now: its map's file ("maps/2forts5.bsp"), its own path in the game
// ("maps/2forts5.pak") and how many files it holds; all empty when none is.
using MapPackOpen = ge::shooter::MapPackOpen;
MapPackOpen open_map_pack_of(const SearchPath& path);
// Opens the map pack of `map_file` afresh from disk in place of the one open (a pack just
// written or added to); false, with none open, when the files hold no pack of that map.
bool refresh_map_pack(const SearchPath& path, std::string_view map_file);
// Every file of the map pack open now (path, bytes), in name order; empty when none is.
ge::vfs::NamedFiles open_map_pack_files(const SearchPath& path);

// The game's palette (768 bytes) from its files, by the content row's palette file
// (`gfx/palette.lmp`, or a PCX picture's palette: profile.hpp's `palette_of`),
// viewing `store` or a pack. Empty when the files hold none.
std::span<const uint8_t> game_palette(
    const SearchPath& path, std::vector<uint8_t>& store,
    const ge::classic::content::Profile& content = ge::classic::content::q1_profile());

// The game's colourmap (64 rows of 256 palette indices, row 0 the brightest) from its files, by
// the content row's colourmap file: raw rows (`gfx/colormap.lmp`) or the first 64 rows of a PCX
// picture 256 wide (`pics/colormap.pcx`). A picture 320 rows tall or more gives its next 256 rows
// too: the game's blend table (row a, column b: the palette index two thirds of a's colour over a
// third of b's shows as), which a see-through face is drawn through. Empty when the files hold
// none or it is damaged.
std::vector<uint8_t> game_colormap(
    const SearchPath& path,
    const ge::classic::content::Profile& content = ge::classic::content::q1_profile());

// The map `map`'s coloured light: `maps/lits/<map>.lit`, else `<maps folder>/<map>.lit` beside
// the map (`maps/dm6.lit`), else `lits/<map>.lit`, the folder players keep downloaded light files
// in; viewing `store` or a pack, with its path in `found`. Empty when neither is there.
std::span<const uint8_t> map_lit(
    const SearchPath& path, std::string_view map, std::vector<uint8_t>& store, std::string* found,
    const ge::classic::content::Profile& content = ge::classic::content::q1_profile());

// THE SKY BOX `name`'s six pictures, in the order rt, bk, lf, ft, up, dn (bsp/app/sky_box.hpp):
// each the first of `env/<name><suffix>`, `gfx/env/<name><suffix>`, `env/<name>_<suffix>` and
// `gfx/env/<name>_<suffix>` the files hold as a .png, .tga, .jpg or .pcx: the one that lies highest
// in the search path, then in that order, its bytes and path kept. True when all six are there;
// false with `missing` the first one's suffix not found. A name that is empty or holds a dot, slash
// or backslash finds none. `flat` holds each one's fellow in the game's 256 colours, the .pcx of
// the same name beside it (Quake II ships both, and its software renderer drew that one); empty
// where there is none or where a player's picture stands over it.
struct SkyBoxFiles {
  std::array<std::string, 6> paths;
  std::array<std::vector<uint8_t>, 6> bytes;
  std::array<std::vector<uint8_t>, 6> flat;
};
bool sky_box_files(const SearchPath& path, std::string_view name, SkyBoxFiles* out,
                   std::string* missing = nullptr);

// The maps the search path holds (the content row's maps: `maps/<name>.bsp` for Quake),
// loose or in an archive, by name, the row's start map first and the rest in order.
std::vector<std::string> map_names(
    const SearchPath& path,
    const ge::classic::content::Profile& content = ge::classic::content::q1_profile());

// The files right in the folder `dir` ("scripts/", its '/' given) whose names end `ext`
// (".shader"), any letter case, loose or in an archive, each once however many sources hold it,
// by path in lower case and in name order: a game's scripts, read one by one with `find_file`.
std::vector<std::string> files_in(const SearchPath& path, std::string_view dir,
                                  std::string_view ext);
// The same in every folder below `dir` too ("" for `dir`: anywhere).
std::vector<std::string> files_below(const SearchPath& path, std::string_view dir,
                                     std::string_view ext);
// The folders right in `dir` ("models/players/", its '/' given) that hold any file, loose or in
// an archive, each once by its name alone in lower case, in name order.
std::vector<std::string> folders_in(const SearchPath& path, std::string_view dir);

// THE SAME FOLDER AS THE GAME ITSELF LISTS IT, where the order decides something (which of two
// scripts' definitions of one material is found): the source searched first first, an
// archive's files in the order its directory holds them, a folder's by name; each name once, the
// first source's spelling kept, by path as that source spells it. An archive also gives the files
// one folder further down (`scripts/sky/day.shader`), which a folder on disk does not. The sources
// from `first` up to `last` alone, in mount order (all of them).
std::vector<std::string> files_as_listed(const SearchPath& path, std::string_view dir,
                                         std::string_view ext, size_t first = 0,
                                         size_t last = std::string::npos);

// Every archive mounted (packs and zips), by its path, in mount order.
std::vector<std::string> archive_paths(const SearchPath& path);
// The console's `path`: "Current search path:", then a line a source, the one searched first at
// the top: an archive's path and "(<n> files)", a folder's path alone. With `totals` (Quake II's
// form) the footers "<n> files in PAK files" and "<n> files in PKZ files" follow, each only when
// it is not zero.
std::string search_path_text(const SearchPath& path, bool totals = false);
// The numbered packs of the base game's folder (pak0, pak1, ...; the profile's base folder, never
// the bundled client's folder mounted before it), in order,
// with its content zip `pak0.pk3` first when it has no `pak0.pak` (the zip standing in for it):
// what classic-enhance keys its cache by (shooters_edge/classic/enhance/cached.hpp's `find_cache`).
std::vector<std::span<const uint8_t>> content_packs(const SearchPath& path);
// The same of the folder named `base_dir` (any case; with none so named the first mounted): one
// game's packs where the search path mounts several games' (classic remix).
std::vector<std::span<const uint8_t>> content_packs(const SearchPath& path,
                                                    std::string_view base_dir);
// The same, then each mission pack's folder mounted over the base (profile.hpp's
// `find_pack`: Quake's, Quake II's and Quake III Arena's Team Arena) with its numbered packs in
// order (`pak<n>.pak`, or `pak<n>.pk3` for a full-colour game's): the key of the cache made
// from the mission pack laid over the base game (`enhance run <the pack's folder>`).
// Equal to `content_packs` with no mission pack mounted.
std::vector<std::span<const uint8_t>> content_packs_with_mission(const SearchPath& path);
// The same of `game` alone, whatever other games are mounted: its base folder's packs and those of
// its mission packs mounted, or of the one whose folder is `folder`.
std::vector<std::span<const uint8_t>> content_packs_with_mission(const SearchPath& path,
                                                                 const Profile& game,
                                                                 std::string_view folder = {});

// Whether the file `name` opens is another than the one the games' own packs hold under that name:
// a player's or a mod's in its place. What is made from the packs (the enhanced copies) is then not
// of it. A loose copy with the same bytes is the packs' own file.
bool stands_for_game_file(const SearchPath& path, std::string_view name);

// One of `game`'s mission packs is mounted: its folder, or a mod's over it.
bool plays_mission_pack(const SearchPath& path, const Profile& game);

// The folder the player's own files go in: `path.own`, else the game folder.
std::string own_folder(const SearchPath& path);

// THE SAVES: ours `<own folder>/saves/<name>.save`; with `classic`, the classic text save
// `<own folder>/<name>.sav` (`own_folder`), where Quake keeps its own (the name letters, digits,
// `_` and `-` only). Written whole to a temporary file and renamed over the old one, so a save is
// never half written. False with the reason and the next step.
bool write_save(const SearchPath& path, const std::string& name, std::span<const uint8_t> bytes,
                std::string& error, bool classic = false);
bool read_save(const SearchPath& path, const std::string& name, std::vector<uint8_t>& out,
               std::string& error, bool classic = false);
// Whether `name` asks for the classic text save (it ends in `.sav`, then taken off).
bool classic_save_name(std::string& name);
// The line a menu shows for the save `name`: our save's title when `saves/<name>.save` reads,
// else the classic text save's comment (`<name>.sav`'s second line, `_` read as a space); ""
// when there is neither (an empty slot).
std::string save_label(const SearchPath& path, const std::string& name);

// THE RELEASE'S WORDS BY KEY (quakec/localized.hpp): `localization/loc_english.txt` found loose or
// in an archive on the search path, else inside the release's own archive (a `*.kpf`, a zip) in
// the folder that holds the game folder, where the re-release keeps it. Null when neither has it
// (a release that prints words, not keys). Read once a folder and shared: each archive whole.
std::shared_ptr<const ge::quakec::LocalizedText> localized_text(const SearchPath& path);

}  // namespace ge::classic::content
