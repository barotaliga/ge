// The hub's games found on this machine (installs.hpp).
//
// ge:summary The hub's content word read: a game's install from the player's own, or a folder's
// ge:keywords hub_install local content-word kept-games
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_plays_test.cpp
#include "shooters_edge/hub/installs.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <mutex>
#include <system_error>
#include <utility>

#include "gamecli/gamecli.hpp"
#include "shooters_edge/client/install_search.hpp"
#include "shooters_edge/client/settings.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::hub {

namespace cl = client;
namespace fs = std::filesystem;

namespace {

std::string& placed() {
  static std::string folder;
  return folder;
}

struct Opened {
  std::mutex lock;
  std::map<std::string, std::string, std::less<>> folders;
};
Opened& opened() {
  static Opened o;
  return o;
}

bool holds(const fs::path& install, std::string_view game) {
  const profiles::GameProfile* g = profiles::find_game(game);
  std::error_code ec;
  return g != nullptr && !install.empty() &&
         fs::is_directory(install / std::string(profiles::content_of(*g).base_dir), ec);
}

bool is_local(std::string_view content) {
  return content == kLocalContent || content.starts_with(std::string(kLocalContent) + ":");
}

}  // namespace

void set_hub_folder(std::string folder) { placed() = std::move(folder); }

cl::DataFolders hub_data_folders() {
  return cl::open_folders(placed(), ge::gamecli::prefs_dir("gameengine2", "shooters_edge"));
}

cl::BaseGame hub_games_loaded() {
  const cl::DataFolders folders = hub_data_folders();
  cl::BaseGame base = cl::read_base_game(cl::series_settings_files(folders.root, placed()), {});
  base.from = placed();
  cl::settle_installs(base, folders, {});
  return base;
}

std::string hub_install(std::string_view content, std::string_view game,
                        const cl::BaseGame& loaded) {
  if (content.empty()) return "";
  std::string_view folder = content;
  if (is_local(content)) {
    if (const std::string dir = loaded.dir(game); holds(dir, game)) return dir;
    folder.remove_prefix(std::min(content.size(), kLocalContent.size() + 1));
    if (folder.empty()) return "";
  }
  const fs::path at = fs::path(folder) / std::string(game);
  return holds(at, game) ? at.string() : "";
}

std::string hub_install(std::string_view content, std::string_view game) {
  return hub_install(content, game, is_local(content) ? hub_games_loaded() : cl::BaseGame{});
}

void hub_opened(std::string_view game, std::string folder) {
  const std::lock_guard hold(opened().lock);
  opened().folders[std::string(game)] = std::move(folder);
}

std::string hub_opened(std::string_view game) {
  const std::lock_guard hold(opened().lock);
  const auto at = opened().folders.find(game);
  return at == opened().folders.end() ? "" : at->second;
}

}  // namespace shooters_edge::hub
