// THE PLAYER'S PACKS AS A SQUAD READS THEM: the game folders a server names, opened out of the
// player's own install for the maps and place names in them.
//
// ge:summary The packs a squad reads its maps from, mounted once a game folder
// ge:keywords mount packs basedir gamedir read_from mount_of squad map-file search-path
// ge:skill bots vfs
// ge:test tests/shooters_edge_bot_team_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::net {

struct BotTeam;

// The game folders mounted for reading the map and its place names: mounted once per game folder
// (the packs are read whole), and kept.
struct Mount {
  const ge::classic::content::Profile* content =
      nullptr;  // the game's content row (null: the first's)
  std::string basedir, gamedir;
  bool open = false;
  ge::classic::content::SearchPath files;
};

// The packs of the server's game folder mounted (once a folder), or null when none opens.
const ge::classic::content::SearchPath* mounted(Mount& m, const std::string& gamedir);
// A file of them, empty when there is none.
std::vector<uint8_t> read_from(Mount& m, const std::string& gamedir, const std::string& path);
// The mount every team shares across its bots' clients (one per team).
std::shared_ptr<Mount>& mount_of(const BotTeam& t);

}  // namespace shooters_edge::net
