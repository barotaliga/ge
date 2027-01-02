// A PLAYER'S GAMES FOUND ON A DISK, by what the files hold and never by what a folder is called,
// each one's data checked. Nothing that is searched is written, moved or renamed; a game is copied
// only when `import_found` is asked to.
//
//     FindReport r = find_games({"/mnt/old-disk"});
//     for (const FoundGame& g : r.games) ... g.place, g.missing, g.files[i].problem
//
// **Where it looks**: every folder under the ones given, the nearest first, until `most_folders`;
// links to folders last, each folder once wherever a link leads, never up to where the search
// started; folders that cannot be opened are counted and named. Zips and disc images are listed by
// seeks; an installer's archive (`resource.1`) is opened. A 7z is named and not looked in.
//
// **What a pack is** (known_packs.hpp): a released one by its size, else the part of a game whose
// maps it holds. One that cannot be read at all is told by its name and its folder's, or by the
// packs beside it. Packs of two games in one folder are two games. Any other pack beside or under
// a game is a mod's.
//
// **What is checked**: a released pack by its SHA-256; a zip's every file by its own checksum; a
// pack file's directory and how each map, model and sound in it begins. So a pack cut short or
// with a bad stretch is named, and the files in it that are bad where the pack can tell. `quick`
// leaves that out and goes by sizes and directories.
//
// **What is missing**: a whole part by its pack's name and what it holds, or the maps a pack
// lacks. The same data found twice is one row with the other places in `copies`. When no single
// place holds a whole game but all of them together do, one more row says so (`combined`).
//
// ge:summary Finds classic games on a disk by what their files hold, and checks each one's data
// ge:keywords find-games game-finder search scan disk folder detect verify missing
// ge:keywords damaged cut-short
// ge:keywords duplicate-copies mods zip iso installer re-release edition import_found find_games
// ge:skill classic vfs
// ge:test tests/classic_content_find_games_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "shooters_edge/classic/content/import.hpp"
#include "shooters_edge/classic/content/known_packs.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace ge::classic::content {

enum class PackState : uint8_t {
  good,       // a released pack, byte for byte
  reads,      // no release known here, and everything in it reads
  unchecked,  // `quick`: its size or its directory alone was looked at
  altered,    // the size of a released pack and not its bytes, and nothing in it says where
  damaged,    // cut short, or files in it are bad
};

// A pack found, and the place in the game it belongs in.
struct DataFile {
  std::string source;  // the file on disk, or the archive, disc image or folder of an installer
  std::string inside;  // its path in that archive or image; "" when `source` is the pack itself
  uint64_t size = 0;
  const Profile* game = nullptr;
  std::string folder, name;              // "id1", "pak0.pak"
  const GameArchive* archive = nullptr;  // which of its game's named archives it is
  const KnownPack* known = nullptr;      // the released pack it has the size of
  std::vector<const DataPart*> parts;    // what of the game it is (none: an extra pack)
  std::vector<std::string> maps;  // the maps it lists, by name ("e1m1"); none when known good
  PackState state = PackState::unchecked;
  std::string problem;           // what is wrong, for people; "" nothing
  std::vector<std::string> bad;  // the files in it that are bad, where the pack can tell
};

enum class Edition : uint8_t {
  full,        // everything the game needs
  half,        // one of the two halves of a game that has two (single player, multiplayer)
  demo,        // the free demo or shareware, whole
  incomplete,  // does not play as it is
};

struct FoundGame {
  const Profile* game = nullptr;
  const MissionPack* pack = nullptr;  // null: the game itself
  std::string source, inside;         // the folder on disk ("" inside), or an archive's and the
                                      // folder in it
  std::string place;                  // the same for people
  std::vector<DataFile> files;        // by name
  Edition edition = Edition::incomplete;
  std::string release;               // which release, for people
  std::vector<std::string> missing;  // what it lacks, a line each
  std::vector<std::string> notes;
  std::vector<std::string> copies;  // other places with the same data
  bool combined = false;            // its packs lie in several places

  // Whether the game needs this pack of it: not an update's, nor an extra one beside the rest.
  static bool needs(const DataFile& f);
  // Every pack it needs is there and none is altered or damaged: it can be taken in and plays.
  bool sound() const;
  uint64_t bytes() const;  // the packs' sizes together
};

struct FindReport {
  std::vector<FoundGame> games;  // a game after the other, the best copy of each first
  struct Mod {
    std::string folder;
    const Profile* game;
  };
  std::vector<Mod> mods;
  std::vector<std::string> other_packs;  // packs of no game known here
  std::vector<std::string> unreadable;   // folders that could not be opened
  std::vector<std::string> not_looked;   // 7z archives
  size_t folders = 0;                    // looked through
  bool stopped = false;                  // at `most_folders`, with folders left
};

struct FindOptions {
  bool quick = false;
  std::vector<std::string> skip;  // folders not looked in (the games' own data folders)
  size_t most_folders = 500000;
  // What it is doing, for a progress line.
  std::function<void(const std::string&)> progress;
};

FindReport find_games(const std::vector<std::string>& roots, const FindOptions& opts = {});

// `found` copied into its game's folder as `import_game` does (the music, movies and words table
// beside it too), its packs under their own names whatever they were called where they lay, and
// nothing else that lay beside them; a damaged pack it plays without is left out. False with what
// failed; the packs are not checked again.
bool import_found(const FoundGame& found, const std::string& data_root, ImportReport* out,
                  std::string* error, const ImportOptions& opts = {});

}  // namespace ge::classic::content
