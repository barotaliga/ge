// sv_demo_pov in the server core: the folder, and the game's writer turned on and off.
//
// ge:summary sv_demo_pov's folder and the game's writer brought in line with the setting
// ge:keywords sv_demo_pov pov_sync pov_dir pov-folder
// ge:skill replay net
// ge:test tests/server_pov_record_test.cpp
#include "server/pov_record.hpp"

#include <system_error>

#include "server/demo_folder.hpp"

namespace ge::server {

bool pov_dir(const Server& s, const std::filesystem::path& game_dir, std::filesystem::path& out,
             std::string& said) {
  std::filesystem::path dir;
  if (!demo_dir(game_dir, demo_folder(s.config), dir, said)) return false;
  out = dir / "pov";
  return true;
}

std::string pov_sync(Server& s, int want_value, const std::filesystem::path& game_dir) {
  if (s.state == nullptr || s.game == nullptr || s.game->demo_pov == nullptr) return {};
  const int tried = want_value != 0 ? 1 : 0;
  if (tried == s.demo_pov_tried) return {};
  s.demo_pov_tried = tried;
  const bool want = tried != 0;
  if (want == s.demo_pov_on) return {};
  std::string error;
  std::string folder;
  if (want) {
    std::filesystem::path dir;
    if (!pov_dir(s, game_dir, dir, error)) return "sv_demo_pov: " + error;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    folder = dir.string();
  }
  if (!s.game->demo_pov(s.state, want, folder, error))
    return "sv_demo_pov: " + (error.empty() ? std::string("the game refused") : error);
  s.demo_pov_on = want;
  return want ? "sv_demo_pov: every player's own recording goes to " + folder
              : "sv_demo_pov: the players' own recordings end here";
}

}  // namespace ge::server
