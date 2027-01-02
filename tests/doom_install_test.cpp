// An install of Doom's as the window finds and names it (games/shooters_edge/client/content/), and
// the game's row in the shared tables (games/shooters_edge/games/doom/), over folders of small
// made-up archives.
//
// ge:summary Tests Doom's install found, named and refused, and its adapter's maps
// ge:keywords test doom install doom_adapter doomwaddir edition_line release_of install_around
// ge:skill shooter testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/body_boxes.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/install_search.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/doom/client/doom_adapter.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace cc = ge::classic::content;
namespace fs = std::filesystem;

namespace {

fs::path fresh(const std::string& name) {
  const fs::path root = fs::temp_directory_path() / ("ge_doom_install_" + name);
  ge::test::clear_dir(root);
  fs::create_directories(root);
  return root;
}

void archive(const fs::path& at) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary) << "IWAD" << std::string("\0\0\0\0\x0c\0\0\0", 8);
}

const cc::Profile& doom() { return *cc::find_profile("doom"); }

}  // namespace

TEST(the_game_is_played_and_has_its_rows) {
  CHECK(cl::plays(doom()));
  const auto* g = shooters_edge::profiles::find_game("doom");
  CHECK(g != nullptr && g->module_rules && g->menu_stays);
  CHECK(&cl::adapter_of("doom") == &cl::doom_adapter());
  const auto* body = ge::shooter::body_boxes("doom");
  CHECK(body != nullptr && body->stand_top - body->bottom == 56 && !body->crouches);
  CHECK(ge::shooter::body_by_number(ge::shooter::body_number(body)) == body);
  const auto* held = ge::classic::own_held_row("doom");
  CHECK(held != nullptr && held->places.size() == 9);
}

TEST(the_folder_holding_the_archive_is_the_install) {
  const fs::path root = fresh("folder");
  std::string basedir, why;
  CHECK(!cl::check_game_folder(root.string(), &basedir, &why, doom()));
  CHECK_MSG(why.find("doom.wad") != std::string::npos, why);
  CHECK(cl::edition_of(root.string(), doom()) == cl::Edition::unknown);
  archive(root / "DOOM1.WAD");
  CHECK_MSG(cl::check_game_folder(root.string() + "/", &basedir, &why, doom()), why);
  CHECK(fs::path(basedir) == root);
  CHECK(cl::install_of(root.string(), &basedir, &why) == &doom());
  CHECK(cl::edition_of(basedir, doom()) == cl::Edition::shareware);
  CHECK(cl::edition_line(basedir, doom()) == "Shareware");
  archive(root / "doomu.wad");
  CHECK(cl::edition_of(basedir, doom()) == cl::Edition::full);
  CHECK(cl::edition_line(basedir, doom()) == "The Ultimate Doom");
}

TEST(an_install_is_found_beside_the_game_and_listed_by_what_it_holds) {
  const fs::path parent = fresh("near");
  archive(parent / "Ultimate Doom" / "base" / "DOOM.WAD");
  archive(parent / "freedoom" / "freedoom1.wad");
  const std::vector<cl::FoundInstall> found = cl::installs_below(parent.string());
  CHECK(found.size() == 2);
  if (found.size() != 2) return;
  CHECK(found[0].content == &doom() && found[0].release == "registered" && found[0].full);
  CHECK(cl::install_line(found[1], 2).starts_with("2  Doom (Freedoom: Phase 1)  "));
  CHECK(cl::first_install_of(found, "doom") == found[0].basedir);
}

#ifndef _WIN32
TEST(the_folder_the_environment_names_is_looked_in) {
  const fs::path root = fresh("env");
  archive(root / "doom2.wad");
  setenv("DOOMWADDIR", root.string().c_str(), 1);
  const std::vector<std::string> named = cl::environment_folders();
  CHECK(named.size() == 1 && named[0] == root.string());
  const auto near = cl::installs_near(named);
  CHECK(cl::first_install_of(near, "doom") == root.string());
  unsetenv("DOOMWADDIR");
  CHECK(cl::environment_folders().empty());
}
#endif

TEST(the_adapter_lists_the_maps_of_the_archive_played) {
  const fs::path root = fresh("maps");
  archive(root / "doom1.wad");
  cc::SearchPath files;
  std::string why;
  CHECK_MSG(cc::open_game_dir(root.string(), "doom", files, why, doom()), why);
  const cl::GameAdapter& a = cl::doom_adapter();
  const std::vector<std::string> maps = a.list_maps(a, files);
  CHECK(maps.size() == 9 && maps.front() == "E1M1");
  cl::MapInfo info;
  CHECK(!a.map_info(a, files, "e1m1", info, why) && why.starts_with("E1M1 is there"));
  CHECK(!a.map_info(a, files, "e2m1", info, why) && why.ends_with("has no map E2M1."));
  CHECK(!a.map_info(a, files, "start", info, why) &&
        why.find("E1M1 or MAP01") != std::string::npos);
}
