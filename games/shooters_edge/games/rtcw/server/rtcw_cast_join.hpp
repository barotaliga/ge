// HOW A SINGLE PLAYER LEVEL'S CHARACTERS JOIN: each character's spawner waits its turn, then the
// character takes a client slot of its own.
//
// - **Queued at spawn.** Each character spawner, as the level spawns, first tries to join four
//   frames (100 ms each) later, plus one frame for every three characters queued before it on
//   this level (counting itself), so a level's crowd comes in a few at a time.
// - **In line.** A spawner whose try is due joins only when no spawner numbered below it is still
//   waiting, and only once the player is in; otherwise it tries again a frame later.
// - **At most four a frame.** Past the fourth join at one level time, a due spawner tries again a
//   frame later.
// - **The slot.** A character takes the lowest free client slot from 1 up (slot 0 is the
//   player's, even before the player is in); with every slot taken it cannot join, which ends the
//   level with a fault.
//
// The queue says who joins, when, and in which slot. **The seat** (`rtcw_cast_seat`) is the one
// place a joined character is written into the game: its client (standing 9 units above its
// spawner, which maps sink into the floor, facing the spawner's way, at the view height of 40,
// with the speeds, run and sprint scales, stamina and view heights every client spawns with, and
// the character's box, crouch, friction, side, health and weapons; its clock at the level's time)
// and its entity (numbered as its slot, a body of the cast, linked into the entity space unless it
// waits asleep for its script: rtcw_campaign_host.hpp wakes it); the spawner's own rows are
// cleared. Slot 0 is never seated: it is the player's.
//
// ge:summary Return to Castle Wolfenstein's character joins: the spawners' queue, the line, the
// ge:summary four-a-frame cap and the client slots
// ge:keywords rtcw cast cast-join delayed-spawn client-slot spawn-queue ai-char-spawn
// ge:keywords rtcw_cast_queue_frame rtcw_cast_seat
// ge:skill shooter
// ge:test tests/rtcw_cast_join_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_cast.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"

namespace shooters_edge::server {

inline constexpr int kRtcwJoinSlots = 64;         // the campaign's client slots, the player's first
inline constexpr int32_t kRtcwJoinFrameMs = 100;  // a spawner's think step

struct RtcwCastWaiting {
  int32_t spawner = -1;  // the spawner's entity number
  int32_t try_at = 0;    // ms of level time
};

struct RtcwCastQueue {
  std::vector<RtcwCastWaiting> waiting;  // by spawner number
  std::array<bool, kRtcwJoinSlots>
      taken{};             // client slots in use (the player's is never handed out)
  int32_t queued = 0;      // spawners queued this level
  int32_t joins_at = -1;   // the level time of the last join's try
  int32_t joins_then = 0;  // tries at that time after the first
};

// Spawner `spawner` (numbers rising as the level spawns) queued at level time `now`.
void rtcw_cast_queue_add(RtcwCastQueue& q, int32_t spawner, int32_t now);

struct RtcwCastJoin {
  int32_t spawner = -1;
  int32_t slot = -1;  // -1: no slot was free
};

// The spawners' tries due at `now`, in spawner order: each that joins is taken off the queue and
// added to `joined`.
void rtcw_cast_queue_frame(RtcwCastQueue& q, int32_t now, bool player_in,
                           std::vector<RtcwCastJoin>& joined);

// The character `setup` from spawner `spawner` seated in client slot `slot` (1 or more).
void rtcw_cast_seat(RtcwGame& game, int32_t slot, int32_t spawner, const RtcwCastSetup& setup);

}  // namespace shooters_edge::server
