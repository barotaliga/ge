// THE PACKS OF A TV NODE'S OWN SEAT on a server of the game: most servers check that everybody on
// them plays out of the same packs, a spectator too, so a node that watches one (`setv --watch`)
// proves the packs of an install of the game on this machine (`setv --content=<folder>`).
//
// The mod is the server's to say, once its level is told: `gen3_seat_packs` opens the install as
// that mod plays it, or as the game itself when the install has no such folder (the server then
// says itself that a file is missing). Only the packs' directories are read.
//
// ge:summary The packs a TV node proves to a server that checks files, off an install of the game
// ge:keywords gen3 tv-node setv watch pure sv_pure sv_paks seat packs content install mod fs_game
// ge:skill gen3 net
// ge:test tests/shooters_edge_q3_packs_test.cpp
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

#include "gen3/oob.hpp"
#include "gen3/packs.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::net {

// The mod folder a level's system info names: one folder's plain name, "" for none or for a name
// that could lead anywhere else.
inline std::string gen3_told_mod(std::string_view system_info) {
  const std::string mod = ge::gen3::packet_info_value(system_info, "fs_game");
  const bool plain = std::all_of(mod.begin(), mod.end(), [](char c) {
    return std::isalnum(uint8_t(c)) != 0 || c == '_' || c == '-';
  });
  return plain ? mod : std::string();
}

// `list` made the packs of the install at `folder` for the level `system_info` tells; left as it
// is when the install does not open.
inline void gen3_seat_packs(const ge::gen3::PackGame& game,
                            const ge::classic::content::Profile& profile, const std::string& folder,
                            std::string_view system_info, ge::gen3::PackList& list) {
  namespace content = ge::classic::content;
  const std::string base = std::string(profile.base_dir), mod = gen3_told_mod(system_info);
  content::SearchPath files;
  std::string error;
  if (mod.empty() || !content::open_game_dir(folder, mod, files, error, profile, true)) {
    files = {};
    if (!content::open_game_dir(folder, base, files, error, profile, true)) return;
  }
  list.packs = ge::gen3::packs_mounted(game, files.vfs);
  ge::gen3::packs_want(list.packs, files.vfs, "");
}

}  // namespace shooters_edge::net
