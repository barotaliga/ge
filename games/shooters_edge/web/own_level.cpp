// A film's level made in the page out of the visitor's own map (own_level.hpp).
//
// ge:summary The map written into the page's memory and the game's server run on it for a moment
// ge:keywords own-level web film record_set maps page-memory
// ge:skill movie net
// ge:test tests/shooters_edge_film_content_test.cpp
#include "shooters_edge/web/own_level.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <system_error>
#include <vector>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/movie/record_set.hpp"

namespace shooters_edge::web {
namespace {

namespace fs = std::filesystem;

const client::SearchPath* from = nullptr;

bool write(const fs::path& to, std::span<const uint8_t> bytes) {
  std::error_code ec;
  fs::create_directories(to.parent_path(), ec);
  std::ofstream f(to, std::ios::binary);
  f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  return !bytes.empty() && static_cast<bool>(f);
}

}  // namespace

void own_level_files(const client::SearchPath& files) { from = &files; }

bool own_level(const std::string& game, const std::string& basedir, const std::string& folder,
               const std::string& map, const std::string& file, std::string& error) {
  std::vector<uint8_t> store;
  if (write(file, client::find_file(*from, client::set_file(map), store))) return true;
  const std::string name = "maps/" + map + ".bsp";
  const auto* const profile = ge::classic::content::find_profile(game);
  const fs::path base = profile == nullptr ? fs::path() : fs::path(profile->base_dir);
  // The server reads an install on disk: the map alone is enough of one to set it up empty.
  if (!write(fs::path(basedir) / base / name, client::find_file(*from, name, store))) {
    error = "the map " + map + " is not in the game's files you gave this page";
    return false;
  }
  return client::record_set(game, basedir, folder, map, file, error);
}

}  // namespace shooters_edge::web
