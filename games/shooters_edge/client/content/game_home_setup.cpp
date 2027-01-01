// The se/ folder of a game played from the player's own install, made ready (game_home_setup.hpp).
//
// ge:summary Each install's se/ made and filled the first time, or the data folder in its place
// ge:keywords game-home-setup use_folders settings_files shared_data_of moved_place seed
// ge:skill shooter
// ge:test tests/shooters_edge_game_homes_test.cpp
#include "shooters_edge/client/content/game_home_setup.hpp"

#include <algorithm>
#include <array>
#include <system_error>
#include <utility>

#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/window/settings.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace content = ge::classic::content;

namespace {

// The folders in a game's folder that are written by us, never by the game's own installer.
constexpr std::array<std::string_view, 8> kWritten = {
    "settings", "saves", "screenshots", "demos", "net-demos", "hotspots", "nets", "sb"};
// What lies in an `se/` beside the game's folders: no game folder's.
constexpr std::array<std::string_view, 4> kBeside = {"settings", "servers", "enhanced", "games"};

bool named(const auto& list, const fs::path& name) {
  return std::find(list.begin(), list.end(), name.generic_string()) != list.end();
}

// `from` and what is in it, where it is there, into `to`: nothing there is written over.
void copy_missing(const fs::path& from, const fs::path& to) {
  std::error_code ec;
  if (!fs::exists(from, ec)) return;
  fs::create_directories(to.parent_path(), ec);
  fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
}

// What a server kept beside the game before it had an `se/` to keep it in: its key, and the
// accounts with theirs (engine/server/accounts.hpp). Each set goes whole, and only where there is
// none.
void take_server_files(const fs::path& install, const fs::path& home) {
  constexpr std::array<std::string_view, 4> kAccounts = {"accounts.log", "reports.log",
                                                         "friends.log", "account.key"};
  std::error_code ec;
  for (const fs::directory_entry& game : fs::directory_iterator(install, ec)) {
    const fs::path& from = game.path();
    const fs::path to = home / from.filename();
    if (from.filename() == content::kHomeFolder) continue;
    std::error_code no;
    if (!fs::exists(to / "server.key", no)) copy_missing(from / "server.key", to / "server.key");
    if (fs::exists(to / "account.key", no) || !fs::exists(from / "account.key", no)) continue;
    for (const std::string_view f : kAccounts) copy_missing(from / f, to / f);
  }
}

// A home's first contents (game_home_setup.hpp § The first time). Its settings last: their folder
// is the sign that the rest was copied.
void fill(const fs::path& install, const fs::path& home, const std::string& data,
          const fs::path& config) {
  std::error_code ec;
  if (fs::exists(home / "settings", ec)) return;  // filled, or `cfg_reset` since
  for (const fs::directory_entry& game : fs::directory_iterator(install, ec)) {
    std::error_code not_one;
    const fs::path name = game.path().filename();
    if (!game.is_directory(not_one) || name == content::kHomeFolder) continue;
    for (const char* ours : {"settings", "saves"})
      copy_missing(game.path() / ours, home / name / ours);
  }
  if (!data.empty()) copy_missing(fs::path(data) / "servers", home / "servers");
  fs::create_directories(home / "settings", ec);
  if (config.empty()) return;
  for (const fs::directory_entry& f : fs::directory_iterator(config.parent_path(), ec))
    if (f.path() != config) copy_missing(f.path(), home / "settings" / f.path().filename());
  copy_missing(config, home / "settings" / "config.cfg");
}

// Whether `own`, a game's own folder, lies outside the data folder.
bool apart(const DataFolders& folders, const std::string& own) {
  return folders.root.empty() || !inside(own, folders.root);
}

}  // namespace

std::string use_folders(const DataFolders& folders, const std::string& placed) {
  content::GameHomes homes;
  const std::vector<fs::path> shared = series_settings_files(folders.root, placed);
  if (!shared.empty()) homes.shared_config = shared.back().string();
  std::string note;
  for (const auto& [id, own] : folders.games) {
    const content::Profile* p = content::find_profile(id);
    std::error_code ec;
    if (p == nullptr || own.empty() || !fs::is_directory(own, ec) || !apart(folders, own)) continue;
    std::string install = own, why;  // the folder holding `id1`, when it was named itself
    if (!check_game_folder(own, &install, &why, *p)) install = own;
    const fs::path home = fs::path(install) / content::kHomeFolder;
    fs::create_directories(home, ec);
    if (fs::is_directory(home, ec) && can_write(home.string())) {
      const bool data = inside(folders.root, home.string());  // started here: it is the data folder
      if (data) homes.alone = true, homes.shared_config.clear();
      fill(install, home, data ? "" : folders.root, homes.shared_config);
      take_server_files(install, home);
      homes.homes.push_back({install, home.string(), true});
    } else if (!folders.root.empty()) {
      const std::string kept = (fs::path(folders.root) / id).string();
      homes.homes.push_back({install, kept, false});
      note += (note.empty() ? "" : " ") + std::string("Nothing can be written in ") +
              short_path(install) + ", so what you save in " + std::string(p->what) +
              " is kept in " + short_path(kept) + ".";
    }
  }
  content::set_game_homes(std::move(homes));
  return note;
}

std::vector<fs::path> settings_files(const DataFolders& folders, const std::string& placed,
                                     const std::string& install) {
  const std::string home = content::home_of(install);
  return home.empty() ? series_settings_files(folders.root, placed)
                      : std::vector<fs::path>{series_settings_file(home)};
}

std::string shared_data_of(const DataFolders& folders, const std::string& install) {
  const std::string home = content::home_of(install);
  return home.empty() ? folders.root : home;
}

std::function<fs::path(const fs::path&)> moved_place(const DataFolders& folders,
                                                     const FolderChange& change) {
  if (change.game.empty()) return {};
  const bool was = apart(folders, change.from), is = apart(folders, change.to);
  if (was == is) return {};
  return [is](const fs::path& rel) {
    auto at = rel.begin();
    if (at == rel.end()) return rel;
    const fs::path first = *at++;
    if (at == rel.end()) return rel;
    const fs::path second = *at++;
    if (is) return named(kWritten, second) ? fs::path(content::kHomeFolder) / rel : rel;
    if (first != content::kHomeFolder || named(kBeside, second) || at == rel.end()) return rel;
    return rel.lexically_relative(content::kHomeFolder);
  };
}

}  // namespace shooters_edge::client
