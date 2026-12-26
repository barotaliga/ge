// The player's packs as a squad reads them (bot/squad/mount.hpp).
//
// ge:summary Opens a server's game folder, or the nearest the player has, and reads its files
// ge:keywords mount mounted read_from open_game_dir multiplayer-folder fallback
// ge:skill bots vfs
#include "bot/squad/mount.hpp"

#include <span>
#include <utility>

#include "shooters_edge/classic/content/open.hpp"

namespace shooters_edge::net {

namespace cl = ge::classic::content;

const cl::SearchPath* mounted(Mount& m, const std::string& gamedir) {
  if (m.basedir.empty()) return nullptr;
  if (!m.open || m.gamedir != gamedir) {
    std::string why;
    m.files = {};
    const cl::Profile& row = m.content != nullptr ? *m.content : cl::q1_profile();
    constexpr bool kMultiplayer = true;  // a bot joins a multiplayer server: that program's packs
    m.open = cl::open_game_dir(m.basedir, gamedir, m.files, why, row, kMultiplayer);
    // A server's game folder the player does not have (a match mod's): the multiplayer client's
    // folder every such server shares (where downloaded maps go) over the base game's, else the
    // base game's alone.
    if (!m.open && !row.multiplayer_dir.empty()) {
      m.files = {};
      m.open = cl::open_game_dir(m.basedir, std::string(row.multiplayer_dir), m.files, why, row,
                                 kMultiplayer);
    }
    if (!m.open) {
      m.files = {};
      m.open = cl::open_game_dir(m.basedir, "", m.files, why, row, kMultiplayer);
    }
    m.gamedir = gamedir;
  }
  return m.open ? &m.files : nullptr;
}

std::vector<uint8_t> read_from(Mount& m, const std::string& gamedir, const std::string& path) {
  std::vector<uint8_t> store;
  const cl::SearchPath* files = mounted(m, gamedir);
  if (files == nullptr) return store;
  const std::span<const uint8_t> got = cl::find_file(*files, path, store);
  return std::vector<uint8_t>(got.begin(), got.end());
}

std::shared_ptr<Mount>& mount_of(const BotTeam& t) {
  static std::vector<std::pair<const BotTeam*, std::shared_ptr<Mount>>> mounts;
  for (auto& [team, m] : mounts)
    if (team == &t) return m;
  mounts.emplace_back(&t, std::make_shared<Mount>());
  return mounts.back().second;
}

}  // namespace shooters_edge::net
