// A RETURN TO CASTLE WOLFENSTEIN MATCH PASSED ON: `setv +set fs_basegame rtcw` watches one of our
// servers' broadcast, any multiplayer server of the game as a spectator, or plays a recording round
// and round, some seconds behind, for the game's own multiplayer program (which joins it like a
// server and rides along with a player, fire for the next) and for our windows (`se -tv`).
//
// The node, its relay and the face are the kit's (net/gen3_tv_node.hpp); this says of the game:
//
// - **A viewer** is marked as following, and never as one who waits for his side's next wave: the
//   program would show him the page where a side and a class are picked. While the player he rides
//   with waits, he sees what that player sees.
// - **The seat** the relay takes on another's server is a spectator's from the start: the game puts
//   whoever joins there, so its user info asks for no side.
//
// ge:summary Our TV node for Return to Castle Wolfenstein: its viewers, its seat, its ports
// ge:keywords rtcw tv node relay face setv viewers spectator follow stock-client own-windows
// ge:keywords rtcwtvnode rtcw_tv_open limbo followed-player
// ge:skill net gen3
// ge:test tests/rtcw_tv_node_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_packs.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv.hpp"
#include "shooters_edge/net/gen3_tv_relay.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::net {

// The game as the kit's face, relay and node ask for it.
struct RtcwTvNode {
  using End = RtcwMpEndGame;
  using Tv = RtcwMpEndGame;
  using Player = ge::classic::RtcwPlayerState;
  using Stream = ge::gen3::ServerStream<End::Records>;
  using Shown = ge::gen3::Snapshot<End::Records>;

  static constexpr const char *kId = "rtcw", *kTitle = "Return to Castle Wolfenstein";
  static constexpr std::string_view kEnding = ".dm_60", kHeartbeatWord = "Wolfenstein-1",
                                    kFollowNext = "follownext";
  // Among the ports the game's own list looks through on a local network.
  static constexpr int kTvPort = kRtcwPorts[0] + 1, kGamePort = kRtcwPorts[0],
                       kMasterPort = kRtcwMasterPort;
  static constexpr const ge::gen3::PackGame& kPacks = kRtcwPackGame;
  static constexpr int kAttackButton = ge::classic::kRtcwButtonAttack;
  static constexpr const char* kCarried[] = {"timescale", "sv_cheats", "g_synchronousClients",
                                             "pmove_fixed", "pmove_msec"};

  static bool left_out(std::string_view line);
  static void mark_followed(Player& ps);
  static void nobody_followed(Player& ps, int slot);
  static std::string chat_line(const std::string& name, const std::string& said);
  static std::string seat_info(const std::string& name, const std::string& password);
  static int rider(const Player& ps) { return ps.client; }
  static bool riding(const Player& ps) {
    return (ps.move_flags & ge::classic::kRtcwFlagFollow) != 0;
  }
  static void eye(const Stream& stream, const Shown& snap, int player, RtcwTvState& out);
  static bool from_demo(std::span<const uint8_t> recording, std::vector<uint8_t>& stream,
                        std::string& error);
};

using RtcwTvRelay = Gen3TvRelay<RtcwTvNode>;

// The module row's `tv_open`.
bool rtcw_tv_open(const TvOpen& asked, ModuleTv& out, std::string& said, std::string& error,
                  std::string& next);

}  // namespace shooters_edge::net
