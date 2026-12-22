// Tests: a file name that stays inside its folder (engine/core/safe_path.hpp), and the console's
// exec and cfg_save refusing one that does not when a cfg or a server names it (the operator's own
// typed lines and command line may name any file). Plain names and folders inside pass; a root, a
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

TEST(exec_and_cfg_save_refuse_a_cfgs_or_a_servers_name_that_leaves_the_folder) {
  namespace gc = ge::console;
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_safe_path_test";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir / "inside");
  std::ofstream(dir / "outside.cfg") << "set climbed 1\n";
  std::ofstream(dir / "inside" / "climb.cfg") << "exec ../outside\ncfg_save ../written\n";
  gc::Console con;
  con.set_search_path({dir / "inside"});
  // A cfg's lines, and a server's, stay inside (a server may not run cfg_save at all).
  CHECK(con.exec_file("climb"));
  con.run();
  CHECK(!con.exec_file("../outside", gc::Source::server));
  CHECK(!std::filesystem::exists(dir / "written.cfg"));
  CHECK(con.cvars().find("climbed") == nullptr);
  CHECK_MSG(con.problems().size() == 3, std::to_string(con.problems().size()));
  for (const gc::Problem& p : con.problems())
    CHECK_MSG(p.what.find("leads out of the game's folders") != std::string::npos, p.what);
  con.execute("cfg_save fine");
  con.run();
  CHECK(std::filesystem::exists(dir / "inside" / "fine.cfg"));
  // Nor may a remote console's line climb, through an alias either; a name inside is written.
  con.clear_problems();
  gc::Origin remote;
  remote.remote = true;
  con.execute("cfg_save ../written; exec ../outside; writemanual ../written.txt", gc::Source::local,
              remote);
  con.execute("alias climb_out \"cfg_save ../written\"; climb_out", gc::Source::local, remote);
  CHECK_MSG(con.problems().size() == 4, std::to_string(con.problems().size()));
  CHECK(!std::filesystem::exists(dir / "written.cfg"));
  CHECK(!std::filesystem::exists(dir / "written.txt"));
  CHECK(con.cvars().find("climbed") == nullptr);
  con.execute("cfg_save fine2", gc::Source::local, remote);
  CHECK(std::filesystem::exists(dir / "inside" / "fine2.cfg"));
  // The operator's own words (typed, or the program's command line) may name any file.
  CHECK(con.exec_file((dir / "outside.cfg").string(), gc::Source::local,
                      gc::Origin{std::string(gc::kCommandLine), 0}));
  CHECK(gc::operators_words(gc::Source::local, {}));
  CHECK(!gc::operators_words(gc::Source::local, {"autoexec.cfg", 1}));
  CHECK(!gc::operators_words(gc::Source::server, {}));
  std::filesystem::remove_all(dir);
}
