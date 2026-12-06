// Tests: a file name that stays inside its folder (engine/core/safe_path.hpp), and the console's
// exec and cfg_save refusing one that does not. Plain names and folders inside pass; a root, a
// share, a drive and any `..` part are refused whichever separator they use.
//
// ge:summary Tests: safe file names: roots, drives and .. refused; exec and cfg_save refuse them
// ge:keywords test safe-path stays_inside path-traversal exec cfg_save
// ge:skill write-code testing
#include "core/safe_path.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "console/console.hpp"

using ge::core::stays_inside;

TEST(a_name_inside_its_folder_passes_and_one_that_climbs_does_not) {
  for (const char* ok : {"", "config.cfg", "cfg/duel.cfg", "a\\b.cfg", "./x.cfg", "x..y.cfg",
                         "..cfg", "maps/dm2/..x"})
    CHECK_MSG(stays_inside(ok), ok);
  for (const char* bad : {"/etc/passwd", "\\\\host\\share", "C:", "c:\\x.cfg", "C:x.cfg", "..",
                          "../x.cfg", "a/../../x", "a\\..\\x", "a/..", "demos/../../x"})
    CHECK_MSG(!stays_inside(bad), bad);
}

TEST(exec_and_cfg_save_refuse_a_name_that_leaves_the_folder) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_safe_path_test";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir / "inside");
  std::ofstream(dir / "outside.cfg") << "set climbed 1\n";
  ge::console::Console con;
  con.set_search_path({dir / "inside"});
  CHECK(!con.exec_file("../outside"));
  con.execute("cfg_save ../written");
  con.run();
  CHECK(!std::filesystem::exists(dir / "written.cfg"));
  CHECK(con.problems().size() == 2);
  for (const ge::console::Problem& p : con.problems())
    CHECK_MSG(p.what.find("leads out of the game's folders") != std::string::npos, p.what);
  con.execute("cfg_save fine");
  con.run();
  CHECK(std::filesystem::exists(dir / "inside" / "fine.cfg"));
  std::filesystem::remove_all(dir);
}
