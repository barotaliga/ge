// Where what is written for a game goes (game_homes.hpp).
//
// ge:summary The installs that carry their own se/ folder, and a path in one answered under it
// ge:keywords game-homes se-folder kept_path home_of played_home portable
// ge:skill classic
// ge:test tests/shooters_edge_game_homes_test.cpp
#include "shooters_edge/classic/content/game_homes.hpp"

#include <mutex>
#include <optional>
#include <system_error>
#include <utility>

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace {

struct Kept {
  std::mutex lock;  // a cache's root is asked for on worker threads
  GameHomes is;
  std::string played;
};

Kept& kept() {
  static Kept k;
  return k;
}

// Absolute, links followed, no slash at the end: a folder named two ways is one.
fs::path settled(const std::string& path) {
  std::error_code ec;
  fs::path p = fs::absolute(path.empty() ? "." : path, ec);
  if (const fs::path c = fs::weakly_canonical(p, ec); !ec) p = c;
  p = p.lexically_normal();
  return p.has_filename() || !p.has_relative_path() ? p : p.parent_path();
}

// `path` as seen from `dir`, when it is `dir` or in it.
std::optional<fs::path> within(const fs::path& path, const fs::path& dir) {
  if (path == dir) return fs::path();
  fs::path rel = path.lexically_relative(dir);
  if (rel.empty() || *rel.begin() == "..") return std::nullopt;
  return rel;
}

}  // namespace

void set_game_homes(GameHomes homes) {
  for (GameHome& h : homes.homes) {
    h.install = settled(h.install).string();
    h.keeps = settled(h.keeps).string();
  }
  Kept& k = kept();
  const std::lock_guard hold(k.lock);
  k.is = std::move(homes);
}

GameHomes game_homes() {
  Kept& k = kept();
  const std::lock_guard hold(k.lock);
  return k.is;
}

std::string kept_path(const std::string& path) {
  const GameHomes now = game_homes();
  if (now.homes.empty()) return path;
  const fs::path at = settled(path);
  for (const GameHome& h : now.homes) {
    if (within(at, h.keeps)) return path;
    if (const auto rel = within(at, h.install))
      return rel->empty() ? h.keeps : (fs::path(h.keeps) / *rel).string();
  }
  return path;
}

std::string kept_root(const std::string& install) {
  const std::string keeps = kept_path(install);
  return keeps == install ? "" : keeps;
}

std::string home_of(const std::string& path) {
  const GameHomes now = game_homes();
  if (now.homes.empty() || path.empty()) return "";
  const fs::path at = settled(path);
  for (const GameHome& h : now.homes)
    if (h.whole && (within(at, h.install) || within(at, h.keeps))) return h.keeps;
  return "";
}

void set_played_install(const std::string& basedir) {
  const std::string home = home_of(basedir);
  Kept& k = kept();
  const std::lock_guard hold(k.lock);
  k.played = home;
}

std::string played_home() {
  Kept& k = kept();
  const std::lock_guard hold(k.lock);
  return k.played;
}

}  // namespace ge::classic::content
