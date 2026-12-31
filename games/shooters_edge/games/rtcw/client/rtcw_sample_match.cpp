// The sample match told (rtcw_sample_match.hpp): the level's texts first, then a snapshot every
// server tick, each one whole.
//
// ge:summary Return to Castle Wolfenstein's sample match written as a recording's blocks
// ge:keywords rtcw sample_recording rtcw_sample_match snapshots multiplayer
// ge:skill replay testing
// ge:test tests/shooters_edge_live_map_games_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_sample_match.hpp"

#include <span>

#include "gen3/server_message.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;
using Records = net::RtcwMpRecords;

constexpr int32_t kTicks = 20, kTickMs = 50, kFirstMs = 10000;
constexpr size_t kPlayerTexts = 576;  // the first player's line
constexpr float kPace = 12;           // units a tick
constexpr float kApart = 96;          // between their two lanes
constexpr float kLaneEnd = -120;

// Where a soldier `ticks` along a lane stands.
float along(int32_t ticks) { return kLaneEnd + kPace * float(ticks); }

net::RtcwPlayerState watched(int32_t tick) {
  net::RtcwPlayerState p;
  p.command_time = kFirstMs + tick * kTickMs;
  p.origin[0] = along(tick);
  p.velocity[0] = kPace * 1000 / kTickMs;
  p.view_height = 40;
  p.stats[ge::classic::kRtcwStatHealth] = 100;
  return p;
}

net::RtcwEntityState passer(int32_t tick) {
  net::RtcwEntityState e;
  e.number = e.client = 1;
  e.type = ge::classic::kRtcwTypePlayer;
  e.pos.kind = e.apos.kind = ge::classic::kRtcwTrInterpolate;
  e.pos.base[0] = along(kTicks - tick);
  e.pos.base[1] = kApart;
  e.apos.base[1] = 180;
  return e;
}

// One message as the server sent it, `told` between its two ends.
template <class Told>
void send(std::vector<uint8_t>& file, int32_t sequence, Told&& told) {
  std::vector<uint8_t> room(size_t(net::kRtcwWireLimits.message_bytes));
  g3::BitWriter w{room};
  w.write_long(0);
  told(w);
  w.write_byte(g3::kSvcEnd);
  rtcw_demo_append(file, sequence, std::span<const uint8_t>(room).first(w.size()));
}

}  // namespace

std::vector<uint8_t> rtcw_sample_match() {
  net::RtcwGameState<Records> level;
  level.client = 0;
  level.strings[0] = "\\mapname\\sample\\protocol\\60\\g_gametype\\5";
  level.strings[kPlayerTexts] = "n\\Runner\\t\\1";
  level.strings[kPlayerTexts + 1] = "n\\Passer\\t\\2";

  std::vector<uint8_t> file;
  send(file, 1, [&](g3::BitWriter& w) { net::rtcw_write_game_state<Records>(w, level); });
  for (int32_t tick = 0; tick < kTicks; ++tick) {
    const net::RtcwPlayerState own = watched(tick);
    const std::vector<net::RtcwEntityState> others = {passer(tick)};
    const uint8_t areas[] = {0xfe};
    const net::RtcwSnapshotOut<Records> now = {own.command_time, 0, areas, &own, others};
    send(file, 2 + tick, [&](g3::BitWriter& w) {
      net::rtcw_write_snapshot<Records>(w, now, nullptr, 0, level.baselines);
    });
  }
  rtcw_demo_end(file);
  return file;
}

}  // namespace shooters_edge::client
