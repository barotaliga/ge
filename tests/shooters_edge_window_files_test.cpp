// games/shooters_edge/net/window_words: the files of a server joined. A server naming a game
// folder the install does not hold (our own server's `edge`) is the window's own game: what it
// sends is kept in the game folder the window plays, where the level reads it, and read from there,
// so a map the player has is never fetched again; a mod the player has keeps its own folder.
//
// ge:summary Test: a joined server's game folder: kept and read in the window's own unless a mod
// ge:keywords test wire_remote_files keep_file read_file gamedir own-game-dir downloads
// ge:skill net shooter testing
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/window_words.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace se = shooters_edge::net;
namespace cl = ge::classic::content;

TEST(a_server_folder_the_install_lacks_is_the_window_s_own_game) {
  const fs::path root = fs::temp_directory_path() / "se_window_files_test";
  ge::test::clear_dir(root);
  fs::create_directories(root / "id1");
  fs::create_directories(root / "qw");
  fs::create_directories(root / "fortress");
  std::string basedir = root.string(), game = "qw", profile = "q1", error;
  cl::SearchPath files;
  CHECK_MSG(cl::open_game_dir(basedir, game, files, error), error);
  se::Remote remote;
  bool locs = false;
  se::wire_remote_files(remote, files, basedir, game, profile, locs);
  const std::vector<uint8_t> map(64, 7);

  // Our own server's `edge`, which nobody has: kept in the game played, and found there.
  remote.keep_file("edge", "maps/well6.bsp", map, nullptr);
  CHECK(fs::exists(fs::path(files.folder) / "maps" / "well6.bsp"));
  CHECK(!fs::exists(root / "edge"));
  CHECK(remote.read_file("edge", "maps/well6.bsp") == map);

  // A mod the player has: its own folder.
  remote.keep_file("fortress", "maps/2fort5r.bsp", map, nullptr);
  CHECK(fs::exists(root / "fortress" / "maps" / "2fort5r.bsp"));
  CHECK(remote.read_file("fortress", "maps/2fort5r.bsp") == map);
  CHECK(remote.read_file("", "maps/2fort5r.bsp").empty());
  ge::test::clear_dir(root);
}
