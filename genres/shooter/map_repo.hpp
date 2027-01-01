// A MAP REPOSITORY: a web address, or a GitHub repository, that holds maps for a game, so a server
// keeps a vast library without keeping the files, and hands its players the address in place of
// the bytes. A repository is laid out by game folder, and a map is asked for in these shapes, the
// first found taken:
// 1. `<game>/maps/<name>.pak` or `.pk3`: the map's pack (engine/vfs/map_pack.hpp), kept as it came;
// 2. `<game>/maps/<name>.bsp`: the map alone, or with its files appended as a zip, kept as it came;
// At a repository's top (the folder `.`), a flat mirror's files are tried next: `<name>.bsp`
// (kept as `maps/<name>.bsp`), `<name>.pk3` (the map's pack) and `<name>.bsp.zip` (a zip holding
// the map, which is taken out of it), so a site that lays every map side by side
// (`https://maps.quakeworld.nu/all/aerowalk.bsp`) serves as a repository too.
// 3. `<game>/package/<name>/...`: a folder holding the map and what it needs, each file pathed
//    from the game folder (`maps/<name>.bsp`, `sound/...`, `progs/...`). The folder is listed (a
//    GitHub repository's tree; any other address has no listing and no third shape), its files
//    fetched several at once and written as the map's pack.
// A site that answers a map by its name alone, whatever its files are called, is named with `%m`
// where the name goes (`https://ws.q3df.org/maps/download/%m`): one ask, its answer taken as the
// map's pack, a zip holding the map, or the map, by what it is.
// Several repositories are tried in the order named.
//
// THE ADDRESS (`read_map_repo`): `github:<owner>/<repo>[@<ref>][/<folder>]`, the repository's page
// `https://github.com/<owner>/<repo>[/tree/<ref>[/<folder>]]`, or any `http://` or `https://`
// address files lie under; `archive:<item>[/<folder>]` or an Internet Archive item's page
// (`https://archive.org/details/<item>`) is read as that item's download address. A GitHub
// repository is read through its raw files, its tree listing and, for a file kept in large file
// storage (a pointer where the file would be), its media address; the default branch when no ref is
// named.
//
// WHAT IS TAKEN: a map's name of letters, digits and `_-+.` only; from a package, files of the
// kinds a map carries (`kMapRepoKinds`) at plain paths, at most `most_files` and `most_bytes` in
// all; anything else is passed over and said. The map itself must come or the fetch fails.
//
// A VERSION OF A MAP: a map's name may stand for several files (a later release's, a rebuilt one),
// and `MapRepoOptions::accept` says which is wanted; the repositories are searched until one holds
// it. Where a version is known by the whole pack (a pack's id), `MapRepoOptions::accept_pack` is
// asked instead and only packs are taken.
//
// A fetch is stepped each frame and never blocks: `map_repo_start`, `map_repo_step` until it is
// over, then `map_repo_keep` writes what came into a game folder.
//
// ge:summary A map fetched from a map repository (a web address, a flat mirror or a GitHub
// ge:summary repository)
// ge:keywords map-repo map-repository github repository raw-files tree-listing package-folder
// ge:keywords map_repo_start map_repo_step map_repo_keep read_map_repo sv_map_repo lfs-pointer
// ge:keywords appended-zip map-pack download server-library flat-mirror bsp-zip
// ge:keywords map-version accept accept_pack wanted-version by-name %m
// ge:keywords sv_map_repo_keep map_repo_trim map_repo_played least-recently-played kept-book
// ge:skill shooter net
// ge:test tests/shooter_map_repo_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/http_fetch.hpp"
#include "vfs/map_pack.hpp"

namespace ge::shooter {

struct MapRepo {
  std::string named;  // as it was spelled
  std::string files;  // the address files are asked under, a `/` at its end
  // A folder's listing is asked at `list_head + <folder> + list_tail`, a JSON object whose `tree`
  // lists `{path, type}` under that folder; "" both: the address has no listing.
  std::string list_head, list_tail;
  std::string media;     // where a file kept as a large-file pointer is asked instead ("" none)
  std::string page;      // an address a person can open in a browser
  bool by_name = false;  // `files` holds `%m`, where the map's name goes: the one thing asked
};

// `text` as a repository; false when it is none of the forms above.
bool read_map_repo(std::string_view text, MapRepo* out);
// A setting's list of repositories (spaces, commas or semicolons between them), those that read.
std::vector<MapRepo> read_map_repos(std::string_view list);
// Whether `name` may be asked of a repository (above).
bool map_repo_name_ok(std::string_view name);
// Whether `folder` may be the folder maps are asked under: such names with `/` between
// (`quake/fortress`), or `.` for the repository's top.
bool map_repo_folder_ok(std::string_view folder);

// The kinds of file taken from a package folder, lower case, no dot.
inline constexpr std::array<std::string_view, 22> kMapRepoKinds = {
    "bsp", "ent", "lit", "loc",  "wav", "ogg", "mdl", "md2",  "md3",    "spr",   "sp2",
    "txt", "png", "jpg", "jpeg", "tga", "pcx", "wal", "skin", "shader", "arena", "rtlights"};

struct MapRepoOptions {
  ge::net::HttpOptions http;  // the agent, the proxy, the roots, the stall
  std::string map_ending = ".bsp";
  int connections = 4;                      // a package's files fetched at once
  size_t most_files = 2000;                 // a package's files at most
  uint64_t most_bytes = uint64_t{1} << 29;  // everything fetched for one map at most
  // WHICH VERSION is wanted, where a map has several: asked of each map found (its own bytes, out
  // of a pack or a zip too); one it turns down is said and passed over, and the next shape and
  // the next repository are asked. Null: the first map found is taken.
  std::function<bool(std::span<const uint8_t> map)> accept;
  // The same asked of a whole pack, as it came. Set, a map on its own is never taken. Null: not
  // asked.
  std::function<bool(std::span<const uint8_t> pack)> accept_pack;
};

enum class MapRepoShape : uint8_t { none, pack, map, package };
enum class MapRepoState : uint8_t { idle, running, done, failed };

struct MapRepoFetch {
  MapRepoState state = MapRepoState::idle;
  std::vector<MapRepo> repos;
  std::string game, map;
  MapRepoOptions options;
  // What came (`done`): the shape, the repository it came from, the files pathed from the game
  // folder (a pack or a map: the one file), a line for each thing worth telling, and on `failed`
  // why.
  MapRepoShape shape = MapRepoShape::none;
  size_t repo = 0;
  ge::vfs::NamedFiles files;
  std::vector<std::string> said;
  std::string error;
  // The work: the candidate asked now, a package's listed files and the fetches running.
  int stage = 0;
  ge::net::HttpFetch one;
  struct Slot {
    ge::net::HttpFetch fetch;
    size_t file = 0;
    bool media = false;
  };
  std::vector<std::string> listed;  // a package's paths, from the game folder
  size_t next = 0, left = 0;
  std::vector<Slot> slots;
  uint64_t bytes = 0;
};

// Starts fetching the map `map` (no folder, no ending) of the game folder `game` from `repos` at
// `now_s`; a name that may not be asked, or no repository, fails at once.
void map_repo_start(MapRepoFetch& f, std::vector<MapRepo> repos, std::string game,
                    const std::string& map, const MapRepoOptions& options, double now_s);
// Moves it on; true once it is over (`done` or `failed`).
bool map_repo_step(MapRepoFetch& f, double now_s);
void map_repo_cancel(MapRepoFetch& f);
// The bytes come so far, for a progress line.
uint64_t map_repo_received(const MapRepoFetch& f);
// How many bytes that will be: the length the answer gave of the one file being fetched. 0 while it
// is not known (no answer yet, an answer without a length, a package of many files).
uint64_t map_repo_total(const MapRepoFetch& f);
// The address of the repository a finished fetch came from, for a person ("" when none did).
std::string map_repo_page(const MapRepoFetch& f);

// A finished fetch as the one file to keep, named from the game folder: a pack or a map as it
// came (`maps/<name>.pak`, `maps/<name>.bsp`), a package built as the map's pack.
bool map_repo_file(const MapRepoFetch& f, std::string* name, std::vector<uint8_t>* bytes,
                   std::string* error);
// The map alone out of a finished fetch, read out of its pack when it came in one.
bool map_repo_map(const MapRepoFetch& f, std::vector<uint8_t>* bsp, std::string* error);
// Keeps that file in the game folder `dir` on disk; `*kept` is its name. False with the reason
// and the next step.
bool map_repo_keep(const MapRepoFetch& f, const std::string& dir, std::string* kept,
                   std::string* error);

// A SERVER'S USE OF ONE: a map it is asked to change to and lacks is fetched before the change,
// which waits meanwhile (the match goes on), and kept in the game folder, so the server holds
// only the maps it has played. The players are told as it starts, every few seconds as it comes,
// and when it is ready, with the repository's address for a person to get the map himself.
struct MapRepoHost {
  std::vector<MapRepo> repos;  // the setting, read
  // The folder a repository files this game's maps under: the game folder's own name, or the
  // operator's (`quake/fortress`; `.`: the repository's top).
  std::string folder;
  MapRepoOptions options;
  MapRepoFetch fetch;
  std::string map;  // the map being fetched ("": none)
  double said_s = 0;
  // sv_map_repo_keep: the bytes the maps fetched from repositories may take in the game folder
  // together (0: no cap). Past it, the least recently played of them are removed, never the map
  // just fetched (map_repo_trim).
  uint64_t keep_bytes = 0;
};

// THE KEPT MAPS' BOOK: `kMapRepoBook` in the game folder lists each file a repository gave, one
// line each, `<unix seconds last played> <file from the game folder>`. A fetch adds its file; a
// change to a map whose file is listed (`map_repo_played`) renews its time; `map_repo_trim`
// removes the least recently played past a cap. A file listed but gone from the disk drops out.
inline constexpr std::string_view kMapRepoBook = "maps/map-repo-kept.txt";
struct MapRepoKept {
  int64_t played = 0;
  std::string file;
};
std::vector<MapRepoKept> read_map_repo_book(const std::string& dir);
bool write_map_repo_book(const std::string& dir, const std::vector<MapRepoKept>& book,
                         std::string* error);
// The map `map` (no folder, no ending) played at `unix_s`: its file's time renewed when the book
// lists it; nothing when it does not (a map the server always had).
void map_repo_played(const std::string& dir, const std::string& map, int64_t unix_s);
// The book's files past `keep_bytes` together removed from `dir`, least recently played first,
// `spare` (a file from the game folder) never; their names in `*removed`. False when the book could
// not be written back (`*error`).
bool map_repo_trim(const std::string& dir, uint64_t keep_bytes, const std::string& spare,
                   std::vector<std::string>* removed, std::string* error);
enum class MapRepoHold : uint8_t { waiting, kept, failed };
// One step of fetching `map` for the game folder `game`, kept in `dir` on disk (listed in the book
// and the others trimmed to `keep_bytes`); called each frame until it is not `waiting`. `say` takes
// each line for the players. `kept`: `*file` is what was written, from the game folder; `failed`:
// `*file` is why (no repository holds it, or the disk).
MapRepoHold map_repo_hold(MapRepoHost& h, const std::string& game, const std::string& map,
                          const std::string& dir, double now_s,
                          const std::function<void(const std::string&)>& say, std::string* file);
// What a server tells its clients (`*maprepo`): the game folder, then each repository as it was
// spelled, spaces between; "" with no repository. `read_map_repo_told` reads it back.
std::string map_repo_told(const MapRepoHost& h, const std::string& game);
bool read_map_repo_told(std::string_view told, std::string* game, std::vector<MapRepo>* repos);

}  // namespace ge::shooter
