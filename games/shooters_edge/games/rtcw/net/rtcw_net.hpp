// RETURN TO CASTLE WOLFENSTEIN'S TWO ENDS: the kit's server end (gen3/server_end.hpp) and client
// end (gen3/client_end.hpp) over each release's records (rtcw_server_message.hpp), its move, its
// protocol (49 single player, 60 multiplayer), its 64 seats, its campaign game type and its own
// packs.
//
// THE PATTERN FOR A GAME ON THE KIT'S ENDS. A game writes one contract struct (`RtcwEndGame`, the
// list above `ServerEnd`), names the kit's types for it, and instantiates the kit's templates once
// (rtcw_net_server.cpp, rtcw_net_client.cpp). It wraps none of the kit's functions: a caller calls
// `ge::gen3::server_receive(end, ...)` on a `RtcwMpServerEnd` as it would on any game's.
//
// The seats are the ends' (people on the network): the single player program's other clients are
// the cast of enemies, which the game runs and never seats.
//
// The single player program refuses everyone but the player who started it (the kit's single
// player rule, read off the server info's `g_gametype`); the multiplayer program's four team games
// are never that type, so its servers take anyone.
//
// ge:summary Return to Castle Wolfenstein's server and client ends: the kit's ends over each
// ge:summary release's records, move, protocol and packs
// ge:keywords rtcw server-end client-end rtcwendgame handshake protocol-49 protocol-60 seats
// ge:keywords stock-pack rtcw_stock_pack rtcwmpserverend rtcwspserverend rtcwmpclientend
// ge:keywords rtcwspclientend
// ge:skill net shooter
// ge:test tests/rtcw_net_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "gen3/client_end.hpp"
#include "gen3/server_end.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_server_message.hpp"

namespace shooters_edge::net {

// The most seats either release has.
inline constexpr int kRtcwMaxClients = 64;

// A pack of the game itself, by its name under the install ("main/pak0", case set aside): the
// base pack, the campaign's and the multiplayer program's packs and their updates. Never sent to a
// client, which has them (rtcw_packs.hpp).
bool rtcw_stock_pack(std::string_view bare);

// What the kit's ends need of one release.
template <RtcwRelease kRelease>
struct RtcwEndGame {
  using Records = RtcwRecords<kRelease>;
  using Command = RtcwCommand;
  static constexpr int kProtocol = ge::classic::rtcw_protocol(kRelease);
  static constexpr int kMaxClients = kRtcwMaxClients;
  static constexpr int kSinglePlayerGame = ge::classic::kRtcwGameSingle;
  // The single player program sends its connect packet as plain text; the multiplayer one packs it.
  static constexpr bool kConnectPacked = kRelease == RtcwRelease::kMulti;
  static bool stock_pack(std::string_view bare) { return rtcw_stock_pack(bare); }
  static void read_command_keyed(ge::gen3::BitReader& r, uint32_t key, const Command& from,
                                 Command& to) {
    rtcw_read_command(kRelease, r, key, from, to);
  }
  static void write_command_keyed(ge::gen3::BitWriter& w, uint32_t key, const Command& from,
                                  const Command& to) {
    rtcw_write_command(kRelease, w, key, from, to);
  }
};
using RtcwSpEndGame = RtcwEndGame<RtcwRelease::kSingle>;
using RtcwMpEndGame = RtcwEndGame<RtcwRelease::kMulti>;

using RtcwSpServerEnd = ge::gen3::ServerEnd<RtcwSpEndGame>;
using RtcwMpServerEnd = ge::gen3::ServerEnd<RtcwMpEndGame>;
using RtcwSpClientEnd = ge::gen3::ClientEnd<RtcwSpEndGame>;
using RtcwMpClientEnd = ge::gen3::ClientEnd<RtcwMpEndGame>;
template <class G>
using RtcwServerEvent = ge::gen3::ServerEvent<G>;

}  // namespace shooters_edge::net
