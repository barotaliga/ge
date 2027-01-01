// A game folder that carries everything with it (classic/content/game_homes.hpp,
// client/content/game_home_setup.hpp), over fixtures in temporary folders: what is written for a
// game played from an install of the player's own goes in the install's `se/`; the folder copied
// elsewhere and started in plays that game alone with the same settings, and nothing outside it is
// read or written; one nothing can be written in is played with the data folder's, and says so.
//
// ge:summary Tests a game's se/ folder: written in, started in alone, or refused and said
// ge:keywords test game-homes se-folder kept_path use_folders carried_home moved_place portable
// ge:skill shooter testing
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "server/main.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/client/content/data_folders.hpp"
#include "shooters_edge/client/content/data_move.hpp"
#include "shooters_edge/client/content/game_home_setup.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/listen/host_dedicated.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;
namespace gcc = ge::classic::content;
namespace fs = std::filesystem;

namespace {

void put(const fs::path& at, const std::string& text) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary) << text;
}

std::string get(const fs::path& at) {
  std::ifstream in(at, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

// Every file under `top`, from it, in order.
std::vector<std::string> files(const fs::path& top) {
  std::vector<std::string> out;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::recursive_directory_iterator(top, ec))
    if (e.is_regular_file()) out.push_back(e.path().lexically_relative(top).generic_string());
  std::sort(out.begin(), out.end());
  return out;
}

// A player with a data folder holding settings, and Quake in a folder of their own.
struct Player {
  fs::path top, quake, data;
  std::string prefs;
  explicit Player(const char* name) : top(fs::temp_directory_path() / name) {
#ifdef _WIN32  // the cache the tests are run with
    _putenv_s("GE_CLASSIC_CACHE", "");
#else
    unsetenv("GE_CLASSIC_CACHE");  // NOLINT(concurrency-mt-unsafe)
#endif
    ge::test::clear_dir(top);
    fs::create_directories(top);
    top = fs::canonical(top);
    quake = top / "Quake";
    data = top / "prefs/data";
    prefs = (top / "prefs").string();
    std::vector<uint8_t> pak;
    std::string error;
    CHECK(ge::vfs::write_pak({{"gfx/palette.lmp", std::vector<uint8_t>(768, 3)}}, &pak, &error));
    put(quake / "id1/pak0.pak", std::string(pak.begin(), pak.end()));
    put(data / "settings/config.cfg", "sensitivity \"7\"\n");
    put(data / "servers/masters/mine.cfg", "address a.example:27000\n");
    put(top / "prefs/folders.cfg", "fs_data_q1 \"" + quake.string() + "\"\n");
  }
  ~Player() {
    gcc::set_game_homes({});
    gcc::set_played_install("");
  }
  cl::DataFolders open(const std::string& placed = "") const {
    return cl::open_folders(placed, prefs, {});
  }
};

}  // namespace

TEST(what_is_written_for_the_game_lands_in_its_se_folder) {
  const Player p("ge_game_homes_written");
  put(p.quake / "id1/settings/config.q1.cfg", "fov \"100\"\n");
  put(p.quake / "id1/saves/s0.save", "saved");
  const cl::DataFolders f = p.open();
  CHECK(cl::use_folders(f, "").empty());
  const fs::path se = p.quake / "se";
  // The first time: the settings as they were, the servers, what lay among the game's files.
  CHECK(get(se / "settings/config.cfg") == "sensitivity \"7\"\n");
  CHECK(fs::exists(se / "servers/masters/mine.cfg") && fs::exists(se / "id1/saves/s0.save"));
  CHECK(fs::exists(se / "id1/settings/config.q1.cfg"));
  const std::vector<std::string> before = files(p.quake / "id1"), shared = files(p.data);
  // Each writer's place.
  const std::string install = p.quake.string();
  CHECK(fs::path(cl::BaseGame().own_files("q1", install, "id1")) == se / "id1");
  CHECK(cl::settings_dir(install, "id1") == se / "id1/settings");
  CHECK(cl::settings_files(f, "", install) ==
        std::vector<fs::path>{se / "settings" / "config.cfg"});
  CHECK(fs::path(cl::shared_data_of(f, install)) == se);
  CHECK(ge::classic::cache_root_for(p.quake / "id1/pak0.pak") == se / "enhanced");
  gcc::set_played_install(install);
  CHECK(ge::classic::default_cache_root() == se / "enhanced");
  // A path elsewhere is its own, and one in `se/` already stays.
  CHECK(gcc::kept_path((p.data / "q2/baseq2").string()) == (p.data / "q2/baseq2").string());
  CHECK(fs::path(gcc::kept_path((se / "id1/demos").string())) == se / "id1/demos");
  CHECK(gcc::home_of((p.top / "Quake2").string()).empty());
  // A save and a download are written there, and found by the game's search path.
  gcc::SearchPath path;
  std::string error;
  CHECK(gcc::open_game_dir(install, "id1", path, error));
  path.own = cl::BaseGame().own_files("q1", install, "id1");
  const std::vector<uint8_t> bytes{1, 2, 3};
  CHECK(gcc::write_save(path, "s1", bytes, error) && fs::exists(se / "id1/saves/s1.save"));
  gcc::KeptDownload kept;
  CHECK(gcc::keep_download(path, install, "id1", "", true, "sound/a.wav", bytes, nullptr, &kept,
                           error));
  CHECK(fs::exists(se / "id1/sound/a.wav"));
  std::vector<uint8_t> store;
  CHECK(!gcc::find_file(path, "sound/a.wav", store).empty());
  CHECK(files(p.quake / "id1") == before && files(p.data) == shared);
}

TEST(a_server_of_the_game_writes_in_se_and_reads_its_server_cfg_last) {
  const Player p("ge_game_homes_server");
  put(p.quake / "id1/server.cfg", "sv_hostname \"beside\"\nsv_maxclients \"5\"\n");
  put(p.quake / "id1/account.key", "key");
  put(p.quake / "id1/accounts.log", "ann");
  cl::use_folders(p.open(), "");
  const fs::path se = p.quake / "se";
  // The accounts it had come along; `server.cfg` is the player's own file and is read where it is.
  CHECK(get(se / "id1/account.key") == "key" && get(se / "id1/accounts.log") == "ann");
  CHECK(!fs::exists(se / "id1/server.cfg"));
  put(se / "id1/server.cfg", "sv_hostname \"ours\"\n");
  const std::string install = p.quake.string();
  CHECK(fs::path(gcc::kept_root(install)) == se);
  CHECK(gcc::kept_root((p.data / "q2").string()).empty());  // in the library: beside the game
  cl::DedicatedHost host;
  host.root = install;
  const ge::server::SpawnAsk ask = cl::dedicated_ask(host, "dm4", {});
  CHECK(ask.root == install && fs::path(ask.keep) == se);
  const shooters_edge::net::NetModule* quake = shooters_edge::net::net_module("q1");
  if (quake == nullptr) return;  // a build of another game alone
  ge::console::Console con;
  ge::server::ServerConfig config;
  ge::server::ServerCfg cfg;
  std::string error;
  CHECK_MSG(ge::server::server_configure(con, {"--root=" + ask.root, "--keep=" + ask.keep}, config,
                                         cfg, quake->server_game(), error),
            error);
  CHECK(con.cvars().value_of("sv_hostname").value_or("") == "ours");
  CHECK(con.cvars().value_of("sv_maxclients").value_or("") == "5");
  CHECK(ge::server::kept_dir(config, "id1") == se / "id1");
}

TEST(the_settings_are_the_folder_s_own_while_the_shared_ones_say_what_is_played) {
  const Player p("ge_game_homes_settings");
  const cl::DataFolders f = p.open();
  cl::use_folders(f, "");
  ge::console::Console con;
  con.cvars().add({.name = "sensitivity", .fallback = "3", .flags = ge::console::kArchive});
  cl::BaseGame base;
  cl::bind_base_game(con.cvars(), &base);
  con.set_search_path({cl::settings_dir(p.quake.string(), "id1")});
  con.cvars().set("sensitivity", "11", ge::console::Source::local);
  con.cvars().set(std::string(cl::kBaseGame), "q1", ge::console::Source::local);
  const fs::path series = cl::settings_files(f, "", p.quake.string()).back();
  CHECK(cl::save_settings(con, series));
  CHECK(get(series).find("sensitivity \"11\"") != std::string::npos);
  const std::string shared = get(p.data / "settings/config.cfg");
  CHECK_MSG(shared.find("sensitivity \"7\"") != std::string::npos, shared);  // the other games'
  CHECK_MSG(shared.find("fs_basegame \"q1\"") != std::string::npos, shared);
  // `cfg_reset` takes both, and the next start does not bring the old ones back.
  CHECK(cl::remove_player_configs({series}, p.quake.string(), "id1"));
  CHECK(!fs::exists(series) && !fs::exists(p.data / "settings/config.cfg"));
  cl::use_folders(f, "");
  CHECK(!fs::exists(series));
}

TEST(the_folder_copied_elsewhere_plays_that_game_alone) {
  Player p("ge_game_homes_carried");
  cl::use_folders(p.open(), "");
  put(p.quake / "se/settings/config.cfg", "sensitivity \"9\"\n");
  const fs::path there = p.top / "other/Quake";
  fs::create_directories(there.parent_path());
  fs::copy(p.quake, there, fs::copy_options::recursive);
  const std::vector<std::string> library = files(p.top / "prefs");
  for (const bool placed : {true, false}) {  // the program in the folder, or started in it
    const fs::path was = fs::current_path();
    if (!placed) fs::current_path(there);
    const std::string at = placed ? there.string() : "";
    const cl::DataFolders f = p.open(at);
    CHECK(fs::path(cl::carried_home(at, p.prefs, {})) == there / "se");
    fs::current_path(was);
    CHECK(f.only == "q1" && fs::path(f.root) == there / "se" && f.file.empty());
    CHECK(fs::path(f.of("q1")) == there);
    CHECK(cl::use_folders(f, at).empty());
    cl::BaseGame base;
    base.game = "q2";
    base.dirs["q2"] = "/games/Quake2";
    cl::settle_installs(base, f, {});
    CHECK(base.game == "q1" && fs::path(base.dir("q1")) == there && base.dir("q2").empty());
    CHECK(!f.out_of_reach("q2").empty() && f.out_of_reach("q1").empty());
    const std::vector<fs::path> series = cl::settings_files(f, at, base.dir("q1"));
    CHECK(series.size() == 1 && get(series[0]).find("sensitivity \"9\"") != std::string::npos);
    // Saving writes in the folder, never in the player's data folder.
    ge::console::Console con;
    con.cvars().add({.name = "sensitivity", .fallback = "3", .flags = ge::console::kArchive});
    cl::bind_base_game(con.cvars(), &base);
    con.set_search_path({cl::settings_dir(base.dir("q1"), "id1")});
    con.cvars().set("sensitivity", "9", ge::console::Source::local);
    CHECK(cl::save_settings(con, series[0]));
    CHECK(get(series[0]).find("sensitivity \"9\"") != std::string::npos);
    CHECK(files(p.top / "prefs") == library && !fs::exists(there / "se/games"));
  }
  // The command line's own words win.
  cl::FolderWords said;
  said.plays = "q2";
  CHECK(cl::open_folders(there.string(), p.prefs, said).only.empty());
  said.plays.clear();
  said.data = (p.top / "trial").string();
  CHECK(cl::open_folders(there.string(), p.prefs, said).only.empty());
}

TEST(a_folder_nothing_can_be_written_in_uses_the_data_folder_and_says_so) {
  const Player p("ge_game_homes_refused");
  put(p.quake / "se", "a file where the folder would be");
  const cl::DataFolders f = p.open();
  const std::string note = cl::use_folders(f, "");
  CHECK_MSG(note.starts_with("Nothing can be written in ") &&
                note.find("is kept in ") != std::string::npos &&
                note.find('`') == std::string::npos,
            note);
  const std::string install = p.quake.string();
  CHECK(fs::path(cl::BaseGame().own_files("q1", install, "id1")) == p.data / "q1/id1");
  CHECK(cl::settings_files(f, "", install).front() == p.data / "settings/config.cfg");
  CHECK(fs::path(cl::shared_data_of(f, install)) == p.data);
  CHECK(files(p.quake) == (std::vector<std::string>{"id1/pak0.pak", "se"}));
}

TEST(a_move_into_the_folder_puts_what_we_wrote_in_se_and_back) {
  const Player p("ge_game_homes_moved");
  fs::remove(p.top / "prefs/folders.cfg");
  put(p.data / "q1/id1/pak0.pak", get(p.quake / "id1/pak0.pak"));
  put(p.data / "q1/id1/saves/s0.save", "saved");
  put(p.data / "q1/id1/maps/mine.bsp", "map");
  cl::DataFolders f = p.open();
  const cl::FolderChange in{.asked = true,
                            .game = "q1",
                            .from = (p.data / "q1").string(),
                            .to = p.quake.string(),
                            .own = true};
  cl::MoveState m;
  m.from = in.from, m.to = in.to, m.place = cl::moved_place(f, in);
  std::string error;
  CHECK_MSG(cl::move_copy(m, &error), error);
  CHECK(get(p.quake / "se/id1/saves/s0.save") == "saved" && !fs::exists(p.quake / "id1/saves"));
  CHECK(get(p.quake / "id1/maps/mine.bsp") == "map");  // the game's files stay the game's
  const cl::FolderChange out{
      .asked = true, .game = "q1", .from = in.to, .to = (p.data / "back").string()};
  cl::MoveState b;
  b.from = out.from, b.to = out.to, b.place = cl::moved_place(f, out);
  CHECK_MSG(cl::move_copy(b, &error), error);
  CHECK(get(p.data / "back/id1/saves/s0.save") == "saved" && !fs::exists(p.data / "back/se"));
}
