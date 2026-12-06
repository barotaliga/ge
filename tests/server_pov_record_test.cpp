// engine/server/pov_record.hpp: `sv_demo_pov` exists only for a game with a writer; turned on, the
// game's writer is told its folder (the recordings folder's pov folder, made), and off again once;
// nothing is said while it does not change; a game's refusal and a folder that leaves the game's
// folder are said once; a server opened again starts with the writer off.
//
// ge:summary Tests for sv_demo_pov in the server core: the hook on cue, the folder, refusals
// ge:keywords test sv_demo_pov pov_sync pov-folder own-recording
// ge:skill testing net
#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/cvar.hpp"
#include "server/pov_record.hpp"
#include "server/sample.hpp"
#include "server/server.hpp"

namespace gs = ge::server;
namespace fs = std::filesystem;

namespace {

struct Call {
  bool on;
  std::string folder;
};
std::vector<Call> g_calls;
bool g_refuse = false;

gs::ServerGame pov_game() {
  gs::ServerGame game = gs::sample_game();
  game.demo_pov = [](void*, bool on, const std::string& folder, std::string& error) {
    if (g_refuse) {
      error = "no writer for this map";
      return false;
    }
    g_calls.push_back({on, folder});
    return true;
  };
  return game;
}

}  // namespace

TEST(sv_demo_pov_exists_only_for_a_game_with_a_writer) {
  gs::ServerConfig a, b;
  ge::console::Cvars with, without;
  gs::add_server_cvars(with, a, pov_game());
  gs::add_server_cvars(without, b, gs::sample_game());
  CHECK(with.find("sv_demo_pov") != nullptr);
  CHECK(without.find("sv_demo_pov") == nullptr);
  CHECK(with.set("sv_demo_pov", "1", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(a.demo_pov == 1);
}

TEST(the_writer_is_turned_on_into_the_pov_folder_and_off_once) {
  const fs::path root = fs::temp_directory_path() / "ge_pov_record_test";
  fs::remove_all(root);
  const gs::ServerGame game = pov_game();
  gs::ServerConfig c;
  c.map = game.default_map;
  c.offline = true;
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, game, c, nullptr, nullptr, error), error);
  g_calls.clear();
  g_refuse = false;
  CHECK(gs::pov_sync(s, 0, root).empty());  // off and asked off: nothing
  const std::string on = gs::pov_sync(s, 1, root);
  CHECK_MSG(on.find("goes to") != std::string::npos, on);
  CHECK(g_calls.size() == 1 && g_calls[0].on);
  CHECK(g_calls.size() == 1 && fs::path(g_calls[0].folder) == root / "demos" / "pov");
  CHECK(fs::is_directory(root / "demos" / "pov"));
  CHECK(gs::pov_sync(s, 1, root).empty());  // no change: nothing
  CHECK(!gs::pov_sync(s, 0, root).empty());
  CHECK(g_calls.size() == 2 && !g_calls[1].on);
  // Opened again: the new game's writer starts off and is turned on once more.
  gs::server_close(s);
  CHECK_MSG(gs::server_open(s, game, c, nullptr, nullptr, error), error);
  CHECK(!s.demo_pov_on);
  CHECK(!gs::pov_sync(s, 1, root).empty() && g_calls.size() == 3 && g_calls[2].on);
  fs::remove_all(root);
}

TEST(a_refusal_and_a_folder_that_climbs_are_said_once) {
  const fs::path root = fs::temp_directory_path() / "ge_pov_record_refused";
  fs::remove_all(root);
  const gs::ServerGame game = pov_game();
  gs::ServerConfig c;
  c.map = game.default_map;
  c.offline = true;
  gs::Server s;
  std::string error;
  CHECK_MSG(gs::server_open(s, game, c, nullptr, nullptr, error), error);
  g_calls.clear();
  g_refuse = true;
  const std::string said = gs::pov_sync(s, 1, root);
  CHECK_MSG(said.find("no writer for this map") != std::string::npos, said);
  CHECK(gs::pov_sync(s, 1, root).empty());  // said once
  CHECK(!s.demo_pov_on && g_calls.empty());
  g_refuse = false;
  CHECK(gs::pov_sync(s, 0, root).empty());  // off and already off: nothing to say
  s.config.demo_dir = "../outside";
  const std::string climbs = gs::pov_sync(s, 1, root);
  CHECK_MSG(!climbs.empty() && !s.demo_pov_on && g_calls.empty(), climbs);
  fs::remove_all(root);
}
