// QUAKE III ARENA'S PACKS: the shared packs told to clients (gen3/packs.hpp) with Quake III Arena's
// part: its own packs (pak0 to pak8 in its base folder, pak0 to pak3 in Team Arena's), its three
// programs' files, and the files whose reading does not make a pack needed.
//
// ge:summary Quake III Arena's packs: its own packs, its programs, and the shared packs over them
// ge:keywords q3 packs stock pak0 missionpack qvm q3_stock_pack q3_pack_read_counts q3packgame
// ge:keywords q3_packs_mounted q3_packs_missing q3_pack_of_zip q3_packs_want_read
// ge:keywords q3_team_arena_folder
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_packs_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/packs.hpp"

namespace shooters_edge::net {

// Whether `name` ("baseq3/pak3") is one of the game's own packs.
bool q3_stock_pack(std::string_view name);
// Whether reading `name` makes its pack used: not a shader script, a text, a config, a bot or
// arena file, a menu or a level picture, which every pack's are read from alike.
bool q3_pack_read_counts(std::string_view name);

inline constexpr ge::gen3::PackGame kQ3PackGame{
    "vm/qagame.qvm", "vm/cgame.qvm",       "vm/ui.qvm",
    &q3_stock_pack,  &q3_pack_read_counts, "Quake III Arena's last update (1.32)"};

// The shared calls that take the game's part, with Quake III Arena's.
inline std::vector<ge::gen3::Pack> q3_packs_mounted(const ge::vfs::SearchPath& files) {
  return ge::gen3::packs_mounted(kQ3PackGame, files);
}
inline void q3_packs_want_read(std::vector<ge::gen3::Pack>& packs, const ge::vfs::SearchPath& files,
                               std::string_view map, std::span<const std::string> read,
                               std::string_view base) {
  ge::gen3::packs_want_read(kQ3PackGame, packs, files, map, read, base);
}
inline bool q3_pack_of_zip(std::string name, std::span<const uint8_t> bytes, ge::gen3::Pack& out) {
  return ge::gen3::pack_of_zip(kQ3PackGame, std::move(name), bytes, out);
}
inline std::vector<std::string> q3_packs_missing(std::string_view system_info,
                                                 std::span<const ge::gen3::Pack> mine) {
  return ge::gen3::packs_missing(kQ3PackGame, system_info, mine);
}

// Whether `folder` (a name or a path) is Team Arena's own game folder: there our rules play its
// game (`Q3Settings::team_arena`) unless the server sets `sv_packrules 1`, which hosts the pack's
// own compiled rules instead.
bool q3_team_arena_folder(std::string_view folder);

}  // namespace shooters_edge::net
