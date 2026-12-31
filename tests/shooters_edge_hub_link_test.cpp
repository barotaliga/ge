// The game a hub's link names (`?game=q2`), in Shooter's Edge's CLI
// (games/shooters_edge/cli/spec.cpp): the window starts in it when the player has it, whatever game
// was played last. One not added is left to the window for a join, which asks the server, and named
// to it for a broadcast.
//
// ge:summary Tests a hub link's game starting the window in it: added, not added, unknown, none
// ge:keywords test hub-link link_game join spectate tv observe fs_basegame not-added
// ge:skill agent-interface shooter testing
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;

namespace {

struct Folders {
  fs::path root = fs::temp_directory_path() / "ge_se_hub_link";
  Folders() {
    ge::test::clear_dir(root);
    for (const char* game : {"quake/id1", "quake2/baseq2"}) fs::create_directories(root / game);
#ifdef _WIN32
    _putenv_s("APPDATA", root.string().c_str());
#else
    setenv("HOME", root.c_str(), 1);           // NOLINT(concurrency-mt-unsafe)
    setenv("XDG_DATA_HOME", root.c_str(), 1);  // NOLINT(concurrency-mt-unsafe)
#endif
  }
  ~Folders() { ge::test::clear_dir(root); }

  // The command `link open <link>` would run, Quake the game played last and Quake II added.
  std::string open(const std::string& link) const {
    std::string out;
    const int code =
        gc::run(shooters_edge::cli::spec(),
                {"link", "open", "shooters_edge://" + link, "--dry-run", "--fs_basegame=q1",
                 "--fs_basedir_q1=" + (root / "quake").string(),
                 "--fs_basedir_q2=" + (root / "quake2").string(),
                 "--state=" + (root / "state").string(), "--logs=" + (root / "logs").string()},
                out, (root / "bin").string());
    return code == 0 ? out : "refused: " + out;
  }
};

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

}  // namespace

TEST(a_link_s_game_is_the_one_the_window_starts_in) {
  const Folders at;
  for (const char* kind :
       {"join/10.0.0.5:27910", "spectate/10.0.0.5:27910", "tv/10.0.0.5:28000/1"}) {
    const std::string said = at.open(std::string(kind) + "?game=q2");
    CHECK_MSG(has(said, "-game baseq2 +set fs_basegame q2") && !has(said, "fs_basegame q1"), said);
  }
  CHECK(has(at.open("join/10.0.0.5:27910?game=q2"), "+connect 10.0.0.5:27910"));
  CHECK(has(at.open("spectate/10.0.0.5:27910?game=q2"), "+observe 10.0.0.5:27910"));
  // QuakeWorld is played as Quake; a link of no game, or of one this build has never heard of,
  // starts in the game played last.
  for (const char* game : {"?game=qw", "?game=q1", "", "?game=chess"}) {
    const std::string said = at.open("join/10.0.0.5:27500" + std::string(game));
    CHECK_MSG(has(said, "-game id1 +set fs_basegame q1"), said);
  }
}

TEST(a_link_of_a_game_not_added_leaves_a_join_to_the_window_and_names_a_broadcast_s) {
  const Folders at;
  const std::string join = at.open("join/10.0.0.5:27960?game=q3");
  CHECK_MSG(has(join, "+set fs_basegame q1") && has(join, "+connect 10.0.0.5:27960"), join);
  const std::string watch = at.open("tv/10.0.0.5:28000/1?game=q3");
  CHECK_MSG(has(watch, "+set fs_basegame q3 -tv 10.0.0.5:28000"), watch);
  CHECK_MSG(!has(watch, "fs_basedir_") && !has(watch, "-game"), watch);
}
