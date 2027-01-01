// A GAME FOLDER THAT CARRIES EVERYTHING WITH IT. A game played from a folder of the player's own
// (an install outside the data folder, client/content/data_folders.hpp) keeps what is written for
// it in one folder inside that install, `se/`, laid out as a data folder is:
//
//     Quake/id1/pak0.pak              the player's own files, never written
//     Quake/se/settings/config.cfg    the settings this game is played with
//     Quake/se/id1/saves/...          what would have gone in `Quake/id1/saves/...`
//     Quake/se/servers/               the masters, the servers met
//     Quake/se/enhanced/              classic enhance's cache
//
// So the install with its `se/` may be copied to another machine and played there.
//
// THE ONE RULE for code that writes: pass the path in the install through `kept_path` first. It
// answers the place under `se/` for a path in such an install, and the path itself for every other,
// so a writer need not know which it has. Code that reads a game's files opens them by the search
// path (`open_game_dir` mounts `se/<folder>` over `<folder>`).
//
// Each program fills the list once its folders are known (client/content/game_home_setup.hpp).
//
// ge:summary Where what is written for a game goes: the se/ folder in a player's own install
// ge:keywords game-homes se-folder kept_root
// ge:keywords kept_path cache_root_for portable carried install-folder writes
// ge:skill classic
// ge:test tests/shooters_edge_game_homes_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace ge::classic::content {

// The name of the folder in an install.
inline constexpr const char* kHomeFolder = "se";

struct GameHome {
  std::string install;  // the folder holding `id1`
  // Where the paths in it are written: `<install>/se`, or the game's folder in the data folder when
  // nothing can be written in the install.
  std::string keeps;
  // `keeps` is the install's own `se/` and holds the settings, the servers and the cache too.
  bool whole = true;
};

struct GameHomes {
  std::vector<GameHome> homes;
  // The settings every game shares are saved here; "" when the program was started in a folder that
  // carries its own, and then nothing outside it is read or written.
  std::string shared_config;
  bool alone = false;  // started in such a folder
};

void set_game_homes(GameHomes homes);
GameHomes game_homes();

// Where `path`, a file or a folder in a game's install, is written.
std::string kept_path(const std::string& path);
// Where a dedicated server of the game in `install` keeps what it writes (its `--keep`,
// `SpawnAsk::keep`, the player CLI's `Places::keep`): "" when that is the install itself.
std::string kept_root(const std::string& install);
// The `se/` folder `path` is in, or that stands in the install `path` is in: "" when what is
// written for it is the data folder's.
std::string home_of(const std::string& path);

// The install being played, whose home a cache of no one pack goes in (`default_cache_root`).
void set_played_install(const std::string& basedir);
std::string played_home();

}  // namespace ge::classic::content
