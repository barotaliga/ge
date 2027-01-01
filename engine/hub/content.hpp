// A DEMO'S CONTENT PACK (docs/hub.md § Watching in a browser): the files one demo draws from,
// taken out of the packs beside the viewer and sent as one small compressed pack, so a visitor
// downloads that map, its models and sounds rather than every pack the hub holds.
//
// The game names the files (`HubSpec::demo_files`, and `file_needs_in` the ones each file found
// names in turn, as a map keeps its textures in files of their own); the hub mounts the viewer
// folder's packs in name order (a later one wins, as a game folder's numbered packs), takes each
// named file (a name ending in '/' takes the folder), writes them as a pack and packs that with
// zstd. The result is kept in the archive's `content/` named by its own SHA-256, and the demo's
// hash points at it
// (`content/<demo sha>.txt`), so the work is done once a demo and two demos that need the same
// files share one pack. A name no pack holds is left out and counted.
//
// THE FOLDERS BESIDE THE PACKS: every subfolder of the viewer's (links followed, names not starting
// with '.') is mounted over the packs in name order as a loose game folder (`<sub>/maps/x.bsp` is
// `maps/x.bsp`), each map's own pack in its `maps/` (`maps/x.pak`, `.pk3`) over it; a game's
// fetched maps land in one (map_backends.hpp). Nothing in them is served by itself.
//
// The Demo page hands the viewer `--pack=/content/<sha>.pak.zst` when the pack can be made, else
// every pack beside the viewer as before.
//
// EACH FILE ON ITS OWN: beside every pack the hub keeps each file in it zstd-packed and named by
// the SHA-256 of its plain bytes, and the pack's list of them (web/file_list.hpp), so a page
// fetches only the files its browser does not hold yet.
//
// A MAP'S PACK (`map_content`, docs/hub.md § Playing in a browser): the files a match on that map
// draws from (`HubSpec::map_files`), made the same way the first time the map's Play page is
// asked for, its index `content/map-<map>.txt`. `viewer_maps` lists the maps the packs beside the
// viewer hold, the Play page's list.
//
// SEVERAL GAMES (`HubSpec::plays`): a pack is made from the files of the demo's or the map's own
// game (games.hpp), a map's index named by both (`content/map-<game>-<map>.txt`), since two games
// may have maps of one name.
//
// ONLY FREE CONTENT (`Site::free_dir`, hub_download 0 and 2): the packs are made out of the free
// folder, and a name it lacks goes into the file list (`own`, or `need` for the map) for the page
// to take from the visitor's own copy (web/own_files.hpp). A map it lacks is then a pack too, of
// what it lacks.
//
// ge:summary A demo's content pack: only the files it needs out of the hub's packs, zstd, by hash
// ge:keywords hub content pack demo files minimal download zstd pak viewer cache content-address
// ge:keywords demo_content content_answer demo_files file_needs_in map_content map_files
// ge:keywords viewer_maps content_pak_answer content-pak film_content film-pack guest-game
// ge:keywords play-page map-pack content-file file-list by-hash content_list_path
// ge:keywords viewer_folders_hold_map fetched-map content_dir free-content hub_download
// ge:skill net
// ge:test tests/hub_content_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

struct ContentPack {
  std::string sha;     // the pack's SHA-256 (of its packed bytes)
  uint64_t bytes = 0;  // packed
  uint64_t raw = 0;    // the pack before zstd
  size_t files = 0;    // files in it
  size_t missing = 0;  // names no pack held
  // The maps among them (map_backends.hpp: `maps/<map><ending>`), by name: a map the hub lacks.
  std::vector<std::string> missing_maps;
};

// A hub of several games (`HubSpec::plays`): each pack is made from its own game's files
// (games.hpp), none from packs beside the viewer.
bool several_games(const Site& site);
// Where the packs and their files are kept: the archive's folder, or its `free/` on a hub that
// sends only free content, so nothing made while it sent everything is ever served. "" without one.
std::string content_dir(const Site& site);
// The web path a pack is served at.
std::string content_path(std::string_view sha);
// The pack for the archived demo `demo_sha`: made the first time, read back after. False with the
// reason when the game names no files, the demo is not in the archive, or no pack is beside the
// viewer.
bool demo_content(const Site& site, const HubSpec& spec, std::string_view demo_sha,
                  ContentPack& out, std::string& error);
// The demo's pack made again on its next ask (a map it lacked has come).
void content_forget_demo(const Site& site, std::string_view demo_sha);
// The pack for playing on `map` (a map the packs beside the viewer hold): made the first time,
// read back after. False with the reason when the game names no map's files, the name is not a
// map's, no archive keeps packs or no pack holds the map (then `out.missing_maps` names it).
// `game`: whose map it is, on a hub of several games. `use`: a pack of its own for the settings'
// preview, when the game names its files (`preview_files`); else the match's.
enum class PackUse : uint8_t { match, preview };
bool map_content(const Site& site, const HubSpec& spec, std::string_view map, ContentPack& out,
                 std::string& error, std::string_view game = "", PackUse use = PackUse::match);
// What a film draws from (film_page.hpp): the files of every game in it (`HubSpec::film_files`) as
// one pack, its first game's under their own names and each other's under web::guest_prefix.
struct FilmContent {
  ContentPack pack;
  std::string game;      // the one it is played in
  bool opening = false;  // not made yet: a game's files are still being opened
};
// ... read back, of the film whose pack's SHA-256 is `sha`; false when none was made.
bool film_content_kept(const Site& site, std::string_view sha, FilmContent& out);
// ... of the `.gesz` at `file`, made when none was: seconds of work, so film_packs.hpp does it on a
// thread of its own.
bool film_content(const Site& site, const HubSpec& spec, std::string_view sha,
                  const std::string& file, FilmContent& out, std::string& error);
// ... made again on its next ask (a map it lacked has come).
void content_forget_film(const Site& site, std::string_view sha);
// A map's name as a Play page's path takes it: lower-case letters, digits, '_' and '-'.
inline constexpr size_t kMostMapName = 32;
bool map_name_ok(std::string_view map);
// The maps (`maps/<name>.bsp`) the packs and folders beside the viewer hold, by name; read again
// only when a pack or a folder's `maps/` changes.
std::vector<std::string> viewer_maps(const Site& site);
// Whether a folder beside the viewer's packs (a game's fetched maps among them) holds `map`, as
// `maps/<map>.bsp` or its own pack `maps/<map>.pak` / `.pk3`: the viewer, handed only the packs,
// would not find it there (a Watch page hands it the map's pack as well).
bool viewer_folders_hold_map(const Site& site, std::string_view map);
// The archive's paths of a pack's file list and of one file by its hash (web/file_list.hpp).
std::string content_list_path(std::string_view sha);
std::string content_file_path(std::string_view sha);
// `/content/...` answered into `out`: a pack, its file list or one of its files by hash (each
// cached a year), or with `spec` a map's file list by the map's name (`/content/map/<map>.files`,
// `/content/map/<game>/<map>.files` on a hub of several games,
// made the first time, never cached); false for any other path.
bool content_answer(std::string_view path, const Site& site, Answer& out,
                    const HubSpec* spec = nullptr);
// `/content/pak?f=...`: the files a page lacks in one pak (web/file_pak.hpp), cached a year; false
// for any other path (content_pak.cpp).
bool content_pak_answer(std::string_view target, const Site& site, Answer& out);

}  // namespace ge::hub
