// Each game's folder in a file of its own (client/content/kept_games.hpp): an older config's line
// found and moved there on the first save, the file read by the programs that look for the games
// and by the configs, a line in the series' config still the last word, a game taken away staying
// away.
//
// ge:summary Tests each game's folder kept in games/<id>.cfg, read before the series' config
// ge:keywords test kept-games games-folder fs_basedir game_files save_settings read_base_game
// ge:skill shooter console
// ge:test games/shooters_edge/client/content/kept_games.hpp
#include "shooters_edge/client/content/kept_games.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;

namespace {

std::string read(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void write(const fs::path& file, const std::string& text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

// A window's console over the games found from `series`, the player's settings saved there.
struct Window {
  ge::console::Console con;
  cl::BaseGame base;
  Window(const fs::path& series, const fs::path& own) {
    base = cl::read_base_game(std::vector<fs::path>{series}, {});
    con.set_search_path({own});
    (void)cl::bind_base_game(con.cvars(), &base);
  }
};

}  // namespace

TEST(an_older_config_s_folders_move_to_a_file_a_game_on_the_first_save) {
  const fs::path data = fs::temp_directory_path() / "ge_se_kept_games";
  ge::test::clear_dir(data);
  const fs::path series = cl::series_settings_file(data.string());
  const fs::path q1 = data / "games" / "q1.cfg", q2 = data / "games" / "q2.cfg";
  write(series,
        "fs_basegame \"q2\"\nseta fs_basedir_q1 \"/games/one\"\nfs_basedir_q2 \"/my games/two\"\n");
  {
    Window w(series, data / "q2" / "settings");
    CHECK(w.base.game == "q2" && w.base.dir("q1") == "/games/one");
    CHECK(cl::save_settings(w.con, series));
  }
  CHECK_MSG(read(q1).find("\nfs_basedir_q1 \"/games/one\"\n") != std::string::npos, read(q1));
  CHECK_MSG(read(q2).find("\nfs_basedir_q2 \"/my games/two\"\n") != std::string::npos, read(q2));
  CHECK(!fs::exists(data / "games" / "q3.cfg"));  // never set up: no file
  CHECK_MSG(read(series).find("\nfs_basedir_q") == std::string::npos, read(series));
  CHECK_MSG(read(series).find("fs_basegame") != std::string::npos, read(series));
  {
    Window w(series, data / "q2" / "settings");
    CHECK(w.base.game == "q2" && w.base.dir("q1") == "/games/one");
    CHECK(w.base.dir("q2") == "/my games/two");
    // Taken away: its file says so, so nothing older brings it back.
    w.con.cvars().set("fs_basedir_q1", "", ge::console::Source::code);
    CHECK(cl::save_settings(w.con, series));
  }
  CHECK(cl::read_base_game(std::vector<fs::path>{series}, {}).dir("q1").empty());
  // The command line over all of it.
  CHECK(cl::read_base_game(std::vector<fs::path>{series}, {"+set", "fs_basedir_q1", "/x"})
            .dir("q1") == "/x");
  ge::test::clear_dir(data);
}

TEST(a_line_in_the_series_config_is_the_last_word_until_the_next_save) {
  const fs::path data = fs::temp_directory_path() / "ge_se_kept_games_line";
  ge::test::clear_dir(data);
  const fs::path series = cl::series_settings_file(data.string());
  write(data / "games" / "q1.cfg", "fs_basedir_q1 \"/games/one\"\n");
  write(series, "volume 3\nfs_basedir_q1 \"/games/by hand\"\nset fs_basegame q1\n");
  Window w(series, data / "q1" / "settings");
  CHECK(w.base.dir("q1") == "/games/by hand");
  // A game with a config of its own leaves the series' as it is, but for the games' lines.
  fs::path failed;
  CHECK(cl::save_game_files(w.con.cvars(), series, true, &failed));
  CHECK_MSG(read(series) == "volume 3\nset fs_basegame q1\n", read(series));
  CHECK(cl::read_base_game(std::vector<fs::path>{series}, {}).dir("q1") == "/games/by hand");
  // The programs read the games' files before the config beside them, in this order.
  const std::vector<fs::path> order = cl::with_game_files(std::vector<fs::path>{series});
  CHECK(order.size() > 1 && order.front() == data / "games" / "q1.cfg" && order.back() == series);
  ge::test::clear_dir(data);
}

TEST(a_folder_set_from_outside_the_window_stands_over_an_older_line) {
  const fs::path data = fs::temp_directory_path() / "ge_se_kept_games_set";
  ge::test::clear_dir(data);
  const fs::path series = cl::series_settings_file(data.string());
  write(series, "volume 3\nfs_basedir_q1 \"/gone\"\nfs_basedir_q2 \"/two\"\n");
  fs::path failed;
  CHECK(cl::set_game_folder(series, "q1", "/games/one", &failed));
  CHECK_MSG(read(series) == "volume 3\nfs_basedir_q2 \"/two\"\n", read(series));
  const cl::BaseGame b = cl::read_base_game(std::vector<fs::path>{series}, {});
  CHECK(b.dir("q1") == "/games/one" && b.dir("q2") == "/two");
  ge::test::clear_dir(data);
}
