// Return to Castle Wolfenstein's server end built: the kit's templates (gen3/server_end_impl.hpp)
// instantiated for both releases, here once for every file that uses them; and the game's own
// packs.
//
// ge:summary Return to Castle Wolfenstein's server end: the kit's server end instantiated for both
// ge:summary releases, the game's own packs
// ge:keywords rtcw server-end instantiate rtcwendgame stock-pack sp_pak mp_pak mp_bin
// ge:skill net shooter
// ge:test tests/rtcw_net_test.cpp
#include "shooters_edge/rtcw/net/rtcw_net.hpp"

#include <cctype>
#include <string>

#include "gen3/server_end_impl.hpp"

namespace shooters_edge::net {

bool rtcw_stock_pack(std::string_view bare) {
  std::string low(bare);
  for (char& c : low) c = char(std::tolower(uint8_t(c)));
  const std::string folder = std::string(ge::classic::kRtcwBaseFolder) + "/";
  if (!low.starts_with(folder)) return false;
  const std::string_view file = std::string_view(low).substr(folder.size());
  // The base pack, the campaign's four and the multiplayer program's six with its modules' pack.
  struct Run {
    std::string_view stem;
    char last;
  };
  for (const Run run : {Run{"pak", '0'}, Run{"sp_pak", '4'}, Run{"mp_pak", '5'}}) {
    if (file.size() != run.stem.size() + 1 || !file.starts_with(run.stem)) continue;
    const char digit = file.back();
    if (digit >= (run.stem == "sp_pak" ? '1' : '0') && digit <= run.last) return true;
  }
  return file == "mp_bin";
}

}  // namespace shooters_edge::net

#define RTCW_INSTANTIATE(G)                                                                       \
  template void ge::gen3::server_rcon_answer<G>(ge::gen3::ServerEnd<G>&, const ge::net::Address&, \
                                                std::string_view);                                \
  template void ge::gen3::server_start<G>(ge::gen3::ServerEnd<G>&, const ge::gen3::ServerConfig&, \
                                          ge::gen3::Send);                                        \
  template bool ge::gen3::server_set_seats<G>(ge::gen3::ServerEnd<G>&, int, std::string&);        \
  template void ge::gen3::server_level<G>(ge::gen3::ServerEnd<G>&, int32_t);                      \
  template void ge::gen3::server_restart<G>(ge::gen3::ServerEnd<G>&, int32_t);                    \
  template ge::gen3::BrowseFacts ge::gen3::server_browse_facts<G>(const ge::gen3::ServerEnd<G>&); \
  template void ge::gen3::server_receive<G>(ge::gen3::ServerEnd<G>&, const ge::net::Address&,     \
                                            std::span<const uint8_t>, int32_t);                   \
  template void ge::gen3::server_frame<G>(ge::gen3::ServerEnd<G>&, int32_t);                      \
  template bool ge::gen3::server_snapshot_due<G>(const ge::gen3::ServerEnd<G>&, int, int32_t);    \
  template void ge::gen3::server_snapshot<G>(                                                     \
      ge::gen3::ServerEnd<G>&, int, const ge::gen3::SnapshotOut<typename G::Records>&, int32_t);  \
  template void ge::gen3::server_command<G>(ge::gen3::ServerEnd<G>&, int, std::string_view);      \
  template void ge::gen3::server_set_string<G>(ge::gen3::ServerEnd<G>&, int, std::string_view,    \
                                               uint64_t);                                         \
  template void ge::gen3::server_drop<G>(ge::gen3::ServerEnd<G>&, int, std::string_view);
RTCW_INSTANTIATE(shooters_edge::net::RtcwSpEndGame)
RTCW_INSTANTIATE(shooters_edge::net::RtcwMpEndGame)
#undef RTCW_INSTANTIATE
