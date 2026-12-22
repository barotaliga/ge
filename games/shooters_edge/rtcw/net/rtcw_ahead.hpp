// THE CAMPAIGN'S PLAYER RUN AHEAD of the server by the kit's run ahead (gen3/run_ahead.hpp: the
// replay, the miss, the solids) on this game's move (defs/rtcw_move.hpp), so a joined level turns,
// walks and shoots at the picture's own rate though the server speaks twenty times a second.
//
//   RtcwSolids solids;  solids.map = rtcw_brush_collide(tracer);   // once a level
//   RtcwAhead ahead;    ahead.solids = &solids;
//   if (ge::gen3::run_ahead_step<RtcwAheadGame>(ahead, end, dt, drawn)) ...  // ahead.state
//
// - The body is a capsule against the map, as the campaign's server moves it.
// - What a move keeps that is never sent (the aim's spread, the heat of a barrel, a lean stopped by
//   a wall) is carried from guess to guess; a level begins with none.
// - The dice of the hands and the figure's own animation are the server's alone: neither moves the
//   player.
// - A player who is at a mounted gun, or held by a scene, stays where the server has him.
//
// ge:summary The campaign's own player run ahead of the server over the kit's run ahead
// ge:keywords rtcw run-ahead prediction rtcwahead rtcwaheadgame rtcwsolids capsule beside-state
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#pragma once

#include <cstdint>

#include "gen3/run_ahead.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::net {

struct RtcwAhead;

struct RtcwAheadGame {
  using PlayerState = ge::classic::RtcwPlayerState;
  using Beside = ge::classic::RtcwMoveKeep;
  using Trace = server::RtcwTrace;
  using Snap = ge::gen3::Snapshot<RtcwSpRecords>;
  static constexpr int32_t kEntityNone = ge::classic::kRtcwEntityNone;
  static constexpr int32_t kEntityWorld = ge::classic::kRtcwEntityWorld;
  static constexpr int32_t kSolidBrushModel = server::kRtcwSolidBrushModel;
  static constexpr int32_t kPutMark = 0x4;  // of the entity flags: turned when he is put elsewhere
  static ge::gen3::Path place_path(const ge::classic::RtcwEntityState& e);
  static ge::gen3::Path turn_path(const ge::classic::RtcwEntityState& e);
  static bool ready(const RtcwAhead& p);
  static bool runs_on(const PlayerState& ps);
  static void move(RtcwAhead& p, const RtcwSpClientEnd& end, const Snap& snap, PlayerState& ps,
                   Beside& keep, const RtcwCommand& command);
};

using RtcwSolids = ge::gen3::SolidWorld<RtcwAheadGame>;

struct RtcwAhead : ge::gen3::RunAhead<RtcwAheadGame> {};

}  // namespace shooters_edge::net
