// THE GAMES WHOSE FILES LIE IN ONE NAMED ARCHIVE, Doom's kind: an install is a folder holding one
// archive that carries the whole game, and the archive's name says which game it is
// (`doom2.wad`), where the brush games keep a base folder of numbered packs.
//
// - **Which archives** a game has is its content row's list (profile.hpp's `archives`), in the
//   order one wins over another when a folder holds several; names match in any letter case.
// - **Where one lies**: in the install's folder, or in one of the folders a store's copy keeps it
//   in below that (`kArchiveFolders`). The list's order comes first, then the folders'.
// - **The folder an environment variable names** (`archive_env`: `DOOMWADDIR`) is looked in too.
//
// An archive is told by its name, by its first four bytes, so another file of the name is not taken
// for a game, and by the maps its directory lists (engine/vfs/lumps.hpp): a copy called by another
// release's name is the one whose maps it holds. One whose directory does not read says why
// (`problem`). What is in it is read by the game's kit, not here.
//
// ge:summary The games whose files lie in one named archive: the archives of an install, in order
// ge:keywords named-archive game-archive iwad wad doom doom2 freedoom doomwaddir shareware
// ge:keywords archive_by_maps find_archives archive_of is_game_archive archive-folders environment_folder
// ge:skill classic
// ge:test tests/classic_named_archive_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/episode_maps.hpp"
#include "vfs/lumps.hpp"

namespace ge::classic::content {

struct Profile;  // profile.hpp

// One archive a game is played from.
struct GameArchive {
  std::string_view file;     // its name, lower case ("doom2.wad")
  std::string_view game;     // which game it holds, for the player ("Doom II")
  std::string_view release;  // which release of it ("shareware"); "" when the name says it all
  MapSet maps;               // the maps it has
  bool full = true;          // the whole game, not a sample of it
};

// An archive found on disk.
struct FoundArchive {
  const GameArchive* archive = nullptr;
  std::filesystem::path path;
  std::string problem;  // why its directory does not read, for people; "" it does
};

// Where an archive lies under an install's folder, in the order they are looked in: the folder
// itself, then the stores' own folders for the original files and for their newer copy.
inline constexpr std::string_view kArchiveFolders[] = {"", "base", "rerelease"};

// The game played from an archive named `name` (any letter case), or nullptr.
const Profile* archive_game(std::string_view name);
// The archive of `content` named `name` (any letter case), or nullptr.
const GameArchive* archive_of(const Profile& content, std::string_view name);

// Whether `head`, a file's first bytes, begins as a game's archive does: whole, no patch of one.
bool game_archive_head(std::span<const uint8_t> head);
// The archive of `content` whose maps are those `lumps` lists: `named`, the one its file name says,
// when it has them or when none has.
const GameArchive* archive_by_maps(const Profile& content, const GameArchive* named,
                                   const ge::vfs::LumpDirectory& lumps);
// Whether the file at `path` begins as a game's archive does.
bool is_game_archive(const std::filesystem::path& path);

// The archives of `content` under the install folder `root`, the one that wins first; empty for a
// game of numbered packs.
std::vector<FoundArchive> find_archives(const Profile& content, const std::filesystem::path& root);

// The folder the game's environment variable names; "" when it names none.
std::string environment_folder(const Profile& content);

// Which game and release `archive` is, beside the game's own name `content.what`: "shareware" for
// Doom's own, "The Ultimate Doom" or "Doom II, French" for another under the same row.
std::string archive_words(const GameArchive& archive, const Profile& content);

// Every archive's name, for a message: "doom2.wad, doom.wad or doom1.wad".
std::string archive_names(const Profile& content);

}  // namespace ge::classic::content
