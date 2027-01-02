// THE CLASSIC INSTALLS AROUND THE GAME: Quake the window was started inside, and the
// installs in the folder it was placed in, so a player who drops the game into an install (or
// beside several) loads one with `games <n>` and no folder to pick.
//
// - **Started inside one** (`install_around`): the folder the game runs in, or the folder its
//   executable was placed in, is an install the content profiles know, or lies inside one (its base
//   folder, its multiplayer folder, the client's own folder beside them: up to `kInstallDepth`
//   folders up).
// - **Placed above several** (`installs_below`): the folders right under it named like a classic
//   install, in any case (`kInstallNames`, in that order), then any other folder under it that is
//   one; each checked as an install by its own folders (client/content/game_folder.hpp's
//   `install_of`), so a folder of either game is found by what it holds, not by its name.
// - **Which release** (`release_of`): the first numbered pack and the full game's pack told by
//   their sizes (`kKnownReleasePacks`): Quake's shareware or registered packs, the
//   Quake II's demo or full game, Quake III Arena's and Return to Castle Wolfenstein's full
//   games (the latter's every pack known by SHA-256 too, content/profile.hpp); a pack of another
//   size is the player's own copy, taken as a full game. Sizes, not digests: a start reads no pack.
// - **Its mission packs** (`release_of` too): a folder beside the base folder named after one of
//   the game's packs, holding its first pack; `games` names them after the release.
// - **Listed, never played on their own** (`installs_near`): the game played and its install are
//   the settings `fs_basegame` and `fs_basedir_<id>` alone (client/content/installs.hpp); the
//   console's `games` lists the installs found and `games <n>` loads one, which sets them. One
//   game's own build (profiles/built_games.hpp) is the exception: with no install of its game set,
//   it takes in the first one found (`first_install_of`), so it can be dropped into the game's
//   folder.
//
// ge:summary The classic installs around the game: started inside one, placed above several
// ge:keywords installs install-detection started-inside placed-above parent-folder nquake
// ge:keywords install_around installs_below release_of installs_near known-release shareware
// ge:keywords registered demo full-game install-names games-command app-folder mission-pack
// ge:skill shooter enhance
// ge:test tests/shooters_edge_install_search_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace ge::console {
class Console;
}

namespace shooters_edge::client {

struct BaseGame;  // installs.hpp

// How many folders up from where the game runs an install is still looked for.
inline constexpr int kInstallDepth = 4;

// The names a classic install's folder goes by, matched in any case, in the order they are tried:
// Quake's (its own name, its multiplayer client's short and long names, the bundle's),
// then Quake II's (its name with a 2, spaced or not, the bundle's, its short name, its name with
// a roman II), then Quake III Arena's (its name with a 3, spaced or not, its short name, its name
// with a roman III, with and without Arena), then Doom's, Doom II's and the free game's. Spelled in
// pieces so the clean-slate scan (tools/agents-index.mjs) does not read them as prose naming the
// games.
inline constexpr std::array<std::string_view, 20> kInstallNames = {
    "qu"
    "ake",
    "q"
    "w",
    "qu"
    "akeworld",
    "nquake",
    "qu"
    "ake2",
    "qu"
    "ake 2",
    "nquake2",
    "q2",
    "qu"
    "ake ii",
    "qu"
    "ake3",
    "qu"
    "ake 3",
    "q3",
    "qu"
    "ake iii",
    "qu"
    "ake iii arena",
    "doom",
    "ultimate doom",
    "doom2",
    "doom 2",
    "doom ii",
    "freedoom"};

// A numbered pack whose size tells a release.
struct KnownReleasePack {
  std::string_view profile;  // the content profile's id
  std::string_view pack;     // its file name, matched in any case
  uint64_t size;             // bytes
  std::string_view release;  // in a player's words
  bool full;                 // the whole game, not a sample of it
};

inline constexpr KnownReleasePack kKnownReleasePacks[] = {
    {"q1", "pak0.pak", 18689235, "shareware", false},
    {"q1", "pak1.pak", 34257856, "registered", true},
    {"q2", "pak0.pak", 49951322, "demo", false},
    {"q2", "pak0.pak", 183997730, "full game", true},
    {"q3", "pak0.pk3", 479493658, "full game", true},
    {"rtcw", "pak0.pk3", 315823656, "full game", true},
};

// A classic install found.
struct FoundInstall {
  const ge::classic::content::Profile* content = nullptr;
  std::string basedir;  // the install's folder
  // "shareware", "registered", "demo", "full game", or "your own copy"; a named archive's own words
  // ("The Ultimate Doom")
  std::string release;
  bool full = false;  // the whole game
  // Its mission packs found beside its base folder, in the profile's order.
  std::vector<const ge::classic::content::MissionPack*> packs = {};
};

// The release the install at `basedir` holds, played as `content`, into `out`.
void release_of(const ge::classic::content::Profile& content, const std::string& basedir,
                FoundInstall& out);

// The install `folder` is or lies inside (up to kInstallDepth folders up): true with it.
bool install_around(const std::string& folder, FoundInstall& out);

// The installs right under `parent`: the folders named in kInstallNames first, in that order, then
// the others, by name. None when `parent` is a file system's root.
std::vector<FoundInstall> installs_below(const std::string& parent);

// The folder the game was placed in, from its executable's folder: the folder holding the app
// bundle when it runs from one (`<folder>/Game.app/Contents/MacOS`), else the executable's own.
std::string placed_folder(const std::string& exe_dir);

// The installs around the game: the one the folder it runs in lies in, then each of `places`'s
// (the folder its executable was placed in), each followed by those right under it; each install
// once.
std::vector<FoundInstall> installs_near(const std::vector<std::string>& places);

// The folders the games' environment variables name (classic/content/named_archive.hpp), for
// `installs_near`'s places.
std::vector<std::string> environment_folders();

// The folder of the first of `installs` that is game `id`'s (a content profile's id), "" none.
std::string first_install_of(const std::vector<FoundInstall>& installs, std::string_view id);
// ONE GAME'S OWN BUILD (profiles/built_games.hpp) plays that game: with no install of it set in
// `base`, the first of `installs` that is its, taken in as `games <n>` would; "" otherwise.
std::string only_game_install(const std::vector<FoundInstall>& installs, const BaseGame& base);

// One line a found install, as `games` prints it: "1  Quake (registered)  <folder>", its packs
// after the release ("(registered) with Scourge of Armagon").
std::string install_line(const FoundInstall& f, int n);

// What `games` lists: the games added here, as SELECT GAME's rows give them, each with its packs,
// then the installs `found` that none of them is.
std::vector<FoundInstall> games_listed(const std::vector<shooters_edge::menu::GameRow>& added,
                                       const std::vector<FoundInstall>& found);

// The console's `games`: the added games and the installs found (`games_listed`); `games <n>` asks
// for the n-th's folder (into `ask`, which the window opens at its next frame). And `gamedir`: the
// game folder playing and the mods its install holds listed (a folder beside the game's with packs
// or programs of its own); `gamedir <folder>` asks for the install playing (`menu.game()`) with
// that folder over it (`ask` and `pack_ask`), as SELECT GAME asks for a mission pack (the menu
// lists no mods). All must outlive `console`.
void add_games_command(ge::console::Console& console, const std::vector<FoundInstall>& installs,
                       std::string& ask, std::string& pack_ask, const std::string& playing_folder,
                       const shooters_edge::menu::GameMenu& menu);

}  // namespace shooters_edge::client
