// THE WAY OUT OF A TELEPORTER HELD OPEN: a player thrown out of a teleporter may not steer back
// into it for a moment. Where a teleporter's exit stands with another's mouth close behind it, one
// who holds back would otherwise be in it again within half a second, round and round, and whoever
// tries to come through lands on him or is landed on. For `MoveSettings::teleport_hold` seconds
// after he comes out, the part of his wish that points back against the way he was thrown is
// taken out of his commands; the part to either side, forward, the jump and the view are his own.
//
// WORLD DIRECTIONS, NOT KEYS: the wish is measured along the way out, so turning round and running
// forward into the mouth is held like walking backward into it.
//
// TWO ENDS, ONE ANSWER: the server filters each command it runs, and a client that was told the
// setting filters the commands it makes, before it predicts and sends them. A command filtered
// once is left as it is by the second pass (`kHoldSlack`), so both ends move him by the same one.
//
// THE CLOCK is the player's commands' own (their ms), started by the command after the one that
// touched the teleporter: a slow or a bursting connection holds as long as a quick one.
//
// ge:summary A moment after a teleport in which the player cannot steer back into the teleporter
// ge:keywords teleport hold teleport-hold pm_teleporthold teleporter exit way-out back-in camping
// ge:keywords hold_start hold_command hold_spend telefrag ping-pong
// ge:skill shooter
// ge:test tests/shooter_teleport_hold_test.cpp
#pragma once

#include "core/num.hpp"
#include "shooter/pmove.hpp"
#include "shooter/vec.hpp"

namespace ge::shooter {

struct TeleportHold {
  int left_ms = 0;  // the hold's time left, ms of the player's commands; 0 none
  float yaw = 0;    // the way out he was thrown, degrees
};

// A wish back slower than this passes, units/s: what rounding a filtered command to whole units
// (and the wire's grid of 4) leaves.
inline constexpr float kHoldSlack = 8;

// He came out facing `yaw`, with the server's `seconds` of hold (0: none).
inline TeleportHold hold_start(float yaw, float seconds) {
  return {static_cast<int>(core::num::round(seconds * 1000.0)), yaw};
}

// `cmd` as the hold lets it through: unchanged with no hold standing or no wish back.
inline MoveCmd hold_command(const TeleportHold& h, MoveCmd cmd) {
  if (h.left_ms <= 0) return cmd;
  const Vec3f out = angle_vectors({0, h.yaw, 0}).forward;
  const ViewAxes view = angle_vectors({0, cmd.angles.y, 0});
  const Vec3f wish =
      view.forward * static_cast<float>(cmd.forward) + view.right * static_cast<float>(cmd.side);
  const float along = dot(wish, out);
  if (along > -kHoldSlack) return cmd;
  const Vec3f kept = wish - out * along;
  cmd.forward = static_cast<int16_t>(core::num::round(dot(kept, view.forward)));
  cmd.side = static_cast<int16_t>(core::num::round(dot(kept, view.right)));
  return cmd;
}

// A command of `msec` was run: that much less of the hold.
inline void hold_spend(TeleportHold& h, int msec) {
  h.left_ms = h.left_ms > msec ? h.left_ms - msec : 0;
}

}  // namespace ge::shooter
