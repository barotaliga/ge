// ONE PLAYER'S EYE OF A RECORDED MATCH: a server's replay file as the recording that player's own
// program would have made (`.dm_60`, a campaign level's `.dm_49`), such a recording as a replay
// file, and a broadcast read as one eye while it comes. The conversion is the kit's
// (gen3/tv_demo.hpp says what is kept); this is what the game hands it. The window's two makers
// (client/rtcw_match_eyes.hpp) are handed over when this file is linked.
//
// THE BOARD. A server tells a player the scores when he asks or the match ends, so a player's lines
// seldom hold them. The file holds every player, so the eye is told the board anew when anything of
// it changes: a score, a class, a side, a life, what somebody carries. A ping and the minutes
// played are in no player's record: they are told as 0.
//
// ge:summary A recorded Return to Castle Wolfenstein match as one player's dm_60, and back
// ge:keywords rtcw tv eye demo-convert dm_60 ged replay-file scores-line scoreboard live-eye
// ge:keywords rtcwtveye rtcw_demo_convert rtcw_demo_export export
// ge:skill net replay gen3
// ge:test tests/rtcw_tv_node_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/tv_clock.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::client {
struct LiveEye;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

// One row of the board, as a player on the row's own side reads it.
struct RtcwBoardRow {
  int32_t slot = 0, score = 0, powers = 0, play_as = 0, lives = 0, side = 0;
  bool operator==(const RtcwBoardRow&) const = default;
};

// The game as gen3/tv_demo.hpp asks for it.
struct RtcwTvEye {
  using Tv = RtcwMpEndGame;
  static constexpr std::string_view kTitle = "Return to Castle Wolfenstein", kEnding = ".dm_60",
                                    kNameKey = "n";
  static constexpr int kPlayerStrings = 576;
  static const ge::server::ServerGame& program();
  struct Told {
    std::vector<RtcwBoardRow> rows;     // best first
    std::array<int32_t, 2> sides = {};  // what each side has: told a frame after its players' own
    bool operator==(const Told&) const = default;
  };
  static std::string scores_line(Told& told, const RtcwTvState& match);
};

// A campaign's level the same way: its one player has no board to be told.
struct RtcwSpTvEye {
  using Tv = RtcwSpEndGame;
  static constexpr std::string_view kTitle = "Return to Castle Wolfenstein", kEnding = ".dm_49",
                                    kNameKey = "n";
  static constexpr int kPlayerStrings = 544;
  struct Told {};
  static std::string scores_line(Told& /*told*/, const RtcwSpTvState& /*level*/) { return {}; }
};

// The two makers of an eye, as the demo reader asks for them (client/demos/gen3_demo_eyes.hpp).
int rtcw_replay_eye(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                    std::vector<ge::gen3::TvClockStep>& clock, std::string& error);
std::unique_ptr<client::LiveEye> rtcw_live_eye(std::span<const uint8_t> stream);

// The module row's calls (net_module.hpp's `demo_convert` and `demo_export`).
int rtcw_demo_convert(std::span<const uint8_t> in, std::string_view to_ext, int pov,
                      std::vector<uint8_t>& out, std::string& said, std::string& error);
int rtcw_demo_export(std::span<const uint8_t> in, int pov, std::vector<DemoPiece>& out,
                     std::string& error);

}  // namespace shooters_edge::net
