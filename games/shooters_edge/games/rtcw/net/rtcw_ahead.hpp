// THE JOINED PLAYER RUN AHEAD of the server by the kit's run ahead (gen3/run_ahead.hpp: the
// replay, the miss, the solids) on this game's move (defs/rtcw_move.hpp), so a joined level turns,
// walks and shoots at the picture's own rate though the server speaks twenty times a second.
//
//   RtcwSolids<release> solids;  solids.map = rtcw_brush_collide(tracer);   // once a level
//   RtcwAhead<release> ahead;    ahead.solids = &solids;    ahead.rules = ...  // the server's
//   if (rtcw_ahead_step(ahead, end, dt, drawn)) ...                         // ahead.state
//
// - The campaign's server moves the body as a capsule, a multiplayer one as its box.
// - What a move keeps that is never sent (the aim's spread, the heat of a barrel, a lean stopped by
//   a wall) is carried from guess to guess; a level begins with none.
// - The dice of the hands and the figure's own animation are the server's alone: neither moves the
//   player.
// - A match's things he walks over and may take are taken in the guess (`items`): told as an event
//   of his, listed in `taken` so they are not drawn, and a gun is his to change to. What the thing
//   gives is the server's to say. His own side's objective is left to the server whole.
// - A player at a mounted gun, held by a scene, watching another or waiting to come back stays
//   where the server has him.
//
// ge:summary The joined player of either release run ahead of the server over the kit's run ahead
// ge:keywords rtcw run-ahead prediction rtcwahead rtcwaheadgame rtcwsolids capsule beside-state
// ge:keywords pickup-ahead cg_predictitems rtcw_ahead_told charge-times pmove_fixed
// ge:skill net shooter
// ge:test tests/rtcw_remote_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "gen3/run_ahead.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::net {

template <RtcwRelease kRelease>
struct RtcwAhead;

template <RtcwRelease kRelease>
struct RtcwAheadGame {
  using End = ge::gen3::ClientEnd<RtcwEndGame<kRelease>>;
  using Ahead = RtcwAhead<kRelease>;
  using PlayerState = ge::classic::RtcwPlayerState;
  using Beside = ge::classic::RtcwMoveKeep;
  using Trace = server::RtcwTrace;
  using Snap = ge::gen3::Snapshot<RtcwRecords<kRelease>>;
  static constexpr int32_t kEntityNone = ge::classic::kRtcwEntityNone;
  static constexpr int32_t kEntityWorld = ge::classic::kRtcwEntityWorld;
  static constexpr int32_t kSolidBrushModel = server::kRtcwSolidBrushModel;
  static constexpr int32_t kPutMark = 0x4;  // of the entity flags: turned when he is put elsewhere
  static ge::gen3::Path place_path(const ge::classic::RtcwEntityState& e);
  static ge::gen3::Path turn_path(const ge::classic::RtcwEntityState& e);
  static bool ready(const Ahead& p);
  static bool runs_on(const PlayerState& ps);
  static bool takes(const Ahead& p, const ge::classic::RtcwEntityState& e, const PlayerState& ps,
                    int32_t at_ms);
  static void took(Ahead& p, const ge::classic::RtcwEntityState& e, PlayerState& ps);
  static void move(Ahead& p, const End& end, const Snap& snap, PlayerState& ps, Beside& keep,
                   const RtcwCommand& command);
};

template <RtcwRelease kRelease>
using RtcwSolids = ge::gen3::SolidWorld<RtcwAheadGame<kRelease>>;

template <RtcwRelease kRelease>
struct RtcwAhead : ge::gen3::RunAhead<RtcwAheadGame<kRelease>> {
  ge::classic::RtcwMoveRules rules{.release = kRelease};  // as the server told them
  const ge::classic::RtcwWorn* worn = nullptr;            // whose weapons it said ours fire as
  const ge::classic::RtcwWornMove* physics = nullptr;     // and move as (`sv_physics`)
  const ge::shooter::BodyBoxes* body = nullptr;           // and whose box it said we have
  ge::bsp::BrushTracer* tracer = nullptr;                 // what sweeps the map in `solids`
  bool reloads = true;                    // the player's own setting, as the server was told it
  int32_t fixed_ms = 0;                   // its moves are cut into this; 0: whole
  bool silent = false, no_clips = false;  // the server's settings
  bool items = true;                      // what he walks over is taken before the server says so
};

// What the server's texts say of the move at a level's start, into `p`: how long a class's tools
// take to charge and the length the moves are cut into (a match's), and whose weapons, body and
// movement the players have.
template <RtcwRelease kRelease>
void rtcw_ahead_told(RtcwAhead<kRelease>& p, std::span<const std::string> strings);

// The body alone moved by one command through `p.solids`, which must be set.
template <RtcwRelease kRelease>
void rtcw_ahead_body(RtcwAhead<kRelease>& p, ge::classic::RtcwPlayerState& ps,
                     ge::classic::RtcwMoveKeep& keep, const ge::classic::RtcwCommand& command);

// One drawn frame of it (gen3's `run_ahead_step`).
template <RtcwRelease kRelease>
bool rtcw_ahead_step(RtcwAhead<kRelease>& p, const typename RtcwAheadGame<kRelease>::End& end,
                     double wall_s, ge::shooter::Vec3f& drawn) {
  return ge::gen3::run_ahead_step<RtcwAheadGame<kRelease>>(p, end, wall_s, drawn);
}

}  // namespace shooters_edge::net
