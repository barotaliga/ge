// QUAKE III ARENA'S RECORDINGS CONVERTED: the game's own client recording (`.dm_68`, one player's
// view; games/q3/client/q3_demo_dm68.hpp) into the replay file a server of ours writes (`.ged`: the
// match in q3_tv.hpp's frames on the server core's two tracks), and one player's eye of a replay
// file back into a client recording that the game's own program plays.
//
// The conversion is every game's on this technology (gen3/tv_demo.hpp says what is kept); here is
// what this game hands it: its records and names, and its scores line for an eye.
//
// ge:summary Quake III Arena's client recording to and from the server's replay file
// ge:keywords q3 demo-convert dm_68 ged replay-file single-view multi-view pov q3_demo_to_replay
// ge:keywords q3_replay_to_demo conversion round-trip q3_replay_export every-player level-cut
// ge:keywords q3_live_eye live-eye growing-stream tv-live
// ge:skill net replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "gen3/tv_demo.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"
#include "shooters_edge/games/q3/net/q3_tv.hpp"

namespace shooters_edge::client {
struct LiveEye;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

using Q3ConvertNotes = ge::gen3::TvDemoNotes;
using Q3Exported = ge::gen3::TvDemoPiece;
inline constexpr int kQ3EveryPlayer = ge::gen3::kEveryPlayer;

// `player`'s snapshot as a match of him alone (`tv_from_eye`).
void q3_tv_from_eye(const Q3ServerStream& stream, const Q3Snapshot& snap, int player,
                    Q3TvState& out);
// A client recording as a replay file (`tv_from_demo`).
bool q3_demo_to_replay(std::span<const uint8_t> recording, std::vector<uint8_t>& out,
                       Q3ConvertNotes& notes, std::string& error);
// One player's eye (-1: the lowest slot in) as a client recording (`tv_to_demo`).
bool q3_replay_to_demo(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                       Q3ConvertNotes& notes, std::string& error);
// One recording a player (or `kQ3EveryPlayer`) a level (`tv_demo_export`).
bool q3_replay_export(std::span<const uint8_t> replay, int player, std::vector<Q3Exported>& out,
                      std::string& error);
// The slots a replay file holds at any time, rising (`tv_demo_players`).
bool q3_replay_players(std::span<const uint8_t> replay, std::vector<int>& out, std::string& error);

// The same eye as the demo reader asks for it (client/demos/gen3_demo_eyes.hpp's `Gen3ReplayEye`):
// 1 made, 0 not a match of this game, -1 refused with the players it holds in `error`.
int q3_replay_eye(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                  std::vector<ge::gen3::TvClockStep>& clock, std::string& error);
// One eye of a broadcast as it comes, for the window watching a match live (client/tv/tv_live.hpp).
// Null for a stream that is not a Quake III Arena match of one of our servers.
std::unique_ptr<client::LiveEye> q3_live_eye(std::span<const uint8_t> stream);

}  // namespace shooters_edge::net
