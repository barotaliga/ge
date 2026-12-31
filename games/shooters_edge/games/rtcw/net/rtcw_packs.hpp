// RETURN TO CASTLE WOLFENSTEIN'S PACKS, as the kit's lists of them need to know them
// (gen3/packs.hpp `PackGame`) and as a match's server tells them:
//
// - **The game's own** are never sent to a client and never asked of a server: `pak`, `mp_pak` and
//   `sp_pak` with one digit up to 8 in the game's own folder, and `mp_bin`. The digits no release
//   came with are kept back too, so an added pack goes by another name.
// - **What a server checks a client by** is the pack of the multiplayer program's two client
//   modules, `mp_bin.pk3`, which the 1.41 update brings. A server without it checks nobody, and
//   says so.
// - **What a level needs**: its map's pack, that of its script, `mp_bin` where it is held, and
//   every pack of a mod's folder.
// - **The campaign's maps**, in `pak0` beside what both programs draw and play, are none of a
//   match's: its server neither lists nor plays one. No player's program reads a map out of a pack
//   of that name either, a mod's included; a map of the same name in any other pack is played.
//
// ge:summary Return to Castle Wolfenstein's packs: its own, its client modules', a match's told
// ge:keywords rtcw packs stock-pack rtcw_stock_pack mp_bin mp_pak sp_pak sv_pure sv_allowdownload
// ge:keywords rtcw_tell_packs pack_bytes download unpure rtcw_campaign_map
// ge:skill net gen3
// ge:test tests/rtcw_packs_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "gen3/packs.hpp"
#include "gen3/server_settings.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/net/gen3_packs_told.hpp"

namespace shooters_edge::net {

// Whether a file read makes its pack one the level needs: not what is read out of every pack there
// is (materials, lists, settings, menus, a level's picture).
bool rtcw_pack_read_counts(std::string_view name);

// Whether `map` is one of the campaign's, which a match does not play.
bool rtcw_campaign_map(const ge::classic::content::SearchPath& files, std::string_view map);

extern const ge::gen3::PackGame kRtcwPackGame;

// The packs of a match's level, told as it starts; `files` and `told` stay where they are while
// `end` answers.
struct RtcwPacksNow {
  std::string_view mod;  // the mod's folder, "" for none
  std::string_view map;  // the level's map
  std::string script;    // the file of the script it is played by
  bool pure = false, sends = false;
};
void rtcw_tell_packs(ToldPacks& told, const RtcwPacksNow& now,
                     const ge::classic::content::SearchPath& files, RtcwMpServerEnd& end,
                     std::vector<std::string>& said);

}  // namespace shooters_edge::net
