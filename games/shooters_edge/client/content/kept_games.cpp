// Each game's folder in a file of its own in the data folder (kept_games.hpp).
//
// ge:summary The games' files read in order, written when a folder changed, taken from the config
// ge:keywords kept-games game_files with_game_files save_game_files fs_basedir
// ge:skill shooter console
// ge:test tests/shooters_edge_kept_games_test.cpp
#include "shooters_edge/client/content/kept_games.hpp"

#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>

#include "console/lex.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/installs.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;

namespace {

// The whole of `file`; "" when it is not there.
std::string read_whole(const fs::path& file) {
  std::ifstream f(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// `text` in `file`, its folder made; nothing written when it says so already.
bool put_text(const fs::path& file, const std::string& text) {
  std::error_code ec;
  if (fs::is_regular_file(file, ec) && read_whole(file) == text) return true;
  fs::create_directories(file.parent_path(), ec);
  std::ofstream out(file, std::ios::binary);
  return out && (out << text) && out.flush();
}

// Whether a config's line sets one of the games' folders (`id` "": any game's).
bool sets_a_folder(std::string_view line, std::string_view id) {
  std::vector<std::string> w = ge::console::tokenize(line);
  if (w.size() >= 2 && (w[0] == "set" || w[0] == "seta")) w.erase(w.begin());
  return w.size() >= 2 &&
         (id.empty() ? w[0].starts_with(basedir_setting("")) : w[0] == basedir_setting(id));
}

std::string without_folders(const std::string& text, std::string_view id = "") {
  std::string out;
  out.reserve(text.size());
  for (size_t at = 0; at < text.size();) {
    const size_t nl = text.find('\n', at);
    const size_t end = nl == std::string::npos ? text.size() : nl + 1;
    const std::string_view line(text.data() + at, end - at);
    at = end;
    if (!sets_a_folder(line, id)) out += line;
  }
  return out;
}

// What a game's file says.
std::string folder_text(const ge::classic::content::Profile& p, const std::string& folder) {
  return "// The folder " + std::string(p.what) +
         " is installed in. SELECT GAME and ADD GAME set it.\n" + basedir_setting(p.id) + " \"" +
         folder + "\"\n";
}

}  // namespace

fs::path shared_config_of(const fs::path& series) {
  if (series.empty() || ge::classic::content::home_of(series.string()).empty()) return series;
  return ge::classic::content::game_homes().shared_config;
}

std::vector<fs::path> game_files(const fs::path& series) {
  std::vector<fs::path> out;
  const fs::path shared = shared_config_of(series);
  if (shared.empty()) return out;
  const fs::path dir = shared.parent_path().parent_path() / "games";
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    out.push_back(dir / (std::string(p.id) + ".cfg"));
  return out;
}

std::vector<fs::path> with_game_files(std::span<const fs::path> series) {
  std::vector<fs::path> out;
  for (const fs::path& s : series) {
    for (fs::path& g : game_files(s)) out.push_back(std::move(g));
    out.push_back(s);
  }
  return out;
}

bool save_game_files(const ge::console::Cvars& cvars, const fs::path& series, bool out_of_series,
                     fs::path* failed) {
  std::error_code ec;
  const std::vector<fs::path> files = game_files(series);
  for (size_t i = 0; i < files.size(); i++) {
    const ge::classic::content::Profile& p = ge::classic::content::kProfiles[i];
    const ge::console::Cvar* v = cvars.find(basedir_setting(p.id));
    // A game taken away keeps its file, saying so: an older config's line would bring it back.
    if (v == nullptr || (v->value.empty() && !fs::is_regular_file(files[i], ec))) continue;
    if (!put_text(files[i], folder_text(p, v->value))) {
      *failed = files[i];
      return false;
    }
  }
  if (!out_of_series || !fs::is_regular_file(series, ec)) return true;
  if (put_text(series, without_folders(read_whole(series)))) return true;
  *failed = series;
  return false;
}

bool set_game_folder(const fs::path& series, std::string_view id, const std::string& folder,
                     fs::path* failed) {
  const std::vector<fs::path> files = game_files(series);
  for (size_t i = 0; i < files.size(); i++) {
    const ge::classic::content::Profile& p = ge::classic::content::kProfiles[i];
    if (p.id != id) continue;
    *failed = files[i];
    if (!put_text(files[i], folder_text(p, folder))) return false;
  }
  std::error_code ec;
  *failed = series;
  return !fs::is_regular_file(series, ec) ||
         put_text(series, without_folders(read_whole(series), id));
}

}  // namespace shooters_edge::client
