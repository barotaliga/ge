// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A QUAKE III ARENA PLAYER AS THE ENTITY OTHERS SEE: the player state (what its own client is
// told and predicts) written into the entity state every other client is told. The server does
// it after each command and at each frame's end; a predicting client does it for its own player.
//
// - **The kind** is a player's, but invisible while spectating, at an intermission, or gibbed
//   (health at `kQ3GibHealth` or under).
// - **The place and the view** are copied (cut to whole numbers when `snap`), the velocity kept
//   as the trajectory's rate; the `ahead` form says "moving in a line from this command's time",
//   for at most 50 ms, so others see a smooth runner between the server's frames.
// - **One event a call**: the event another source put on the player if there is one, else the
//   oldest of the move's own not yet passed on, with its two-bit count.
// - **A direction as angles** (`q3_to_angles`): pitch up negative, yaw from +x toward +y, each
//   step a 32-bit float one.
//
// ge:summary Quake III Arena's player state as the entity state others are told; direction angles
// ge:keywords q3 q3-player-entity player-state entity-state snap extrapolate external-event
// ge:keywords event-sequence gib-health invisible to-angles yaw-of
// ge:skill classic shooter
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include "shooters_edge/q3/defs/q3_built.hpp"

#include <algorithm>
#include "core/libm/libm.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/q3/defs/q3_arms.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_state.hpp"

namespace ge::classic {

inline constexpr int32_t kQ3GibHealth = -40;
inline constexpr float kQ3Pi = 3.14159265358979323846f;
inline constexpr float kQ3Turn = 360.0f, kQ3QuarterTurn = kQ3Turn / 4;

namespace q3_player_entity_detail {

// The angle whose tangent is a / b, in degrees.
inline float degrees(float a, float b) {
  const auto radians =
      static_cast<float>(core::libm::atan2(static_cast<double>(a), static_cast<double>(b)));
  return radians * (kQ3Turn / 2) / kQ3Pi;
}

// The heading of (x, y), not both 0: 0 along x, turning toward y, from 0 up to a whole turn;
// straight along y exactly a quarter or three.
inline float heading(float x, float y) {
  const float a = x != 0 ? degrees(y, x) : y > 0 ? kQ3QuarterTurn : 3 * kQ3QuarterTurn;
  return a < 0 ? a + kQ3Turn : a;
}

}  // namespace q3_player_entity_detail

// A direction as pitch, yaw, roll in degrees.
inline ge::shooter::Vec3f q3_to_angles(ge::shooter::Vec3f v) {
  namespace d = q3_player_entity_detail;
  if (v.x == 0 && v.y == 0) return {v.z > 0 ? -kQ3QuarterTurn : -3 * kQ3QuarterTurn, 0, 0};
  const float level = ge::shooter::root_of(v.x * v.x + v.y * v.y);
  const float pitch = d::degrees(v.z, level);
  return {-(pitch < 0 ? pitch + kQ3Turn : pitch), d::heading(v.x, v.y), 0};
}

// The yaw of a direction (0 for one straight up or down).
inline float q3_yaw_of(ge::shooter::Vec3f v) {
  return v.x == 0 && v.y == 0 ? 0 : q3_player_entity_detail::heading(v.x, v.y);
}

namespace q3_player_entity_detail {

inline void common(Q3PlayerState& ps, Q3EntityState& s, bool snap) {
  const int32_t health = ps.stats[kQ3StatHealth];
  const bool unseen = health <= kQ3GibHealth || ps.move_type == kQ3MoveSpectator ||
                      ps.move_type == kQ3MoveIntermission;
  s.type = unseen ? kQ3KindInvisible : kQ3KindPlayer;
  s.number = s.client = ps.client;
  s.flags = health > 0 ? ps.entity_flags & ~kQ3EfDead : ps.entity_flags | kQ3EfDead;
  s.generic1 = ps.generic1;
  s.loop_sound = ps.loop_sound;
  s.ground_entity = ps.ground_entity;
  s.weapon = ps.weapon;
  s.torso_anim = ps.torso_anim;
  s.legs_anim = ps.legs_anim;
  s.angles2[1] = static_cast<float>(ps.movement_dir);

  // Where he is and how he faces (whole units when snapped), eased between frames by clients.
  const auto placed = [snap](float v) { return snap ? q3_whole(v) : v; };
  std::ranges::transform(ps.view_angles, s.apos.base, placed);
  std::ranges::transform(ps.origin, s.pos.base, placed);
  std::ranges::copy(ps.velocity, s.pos.delta);
  s.apos.kind = kQ3TrInterpolate;

  // The powers held, a bit each.
  int32_t held = 0;
  for (int i = kQ3MaxPowerups; i-- > 0;) held = held << 1 | (ps.powerups[i] ? 1 : 0);
  s.powerups = held;

  // One event at a time: one from outside first, else the oldest of his own not yet shown (only
  // the newest few are still held).
  if (ps.external_event) {
    s.event_parm = ps.external_event_parm;
    s.event = ps.external_event;
  } else if (int32_t& shown = ps.entity_event_sequence; shown < ps.event_sequence) {
    shown = std::max(shown, ps.event_sequence - kQ3MaxPlayerEvents);
    const int32_t slot = shown % kQ3MaxPlayerEvents;
    s.event_parm = ps.event_parms[slot];
    s.event = ps.events[slot] | (shown % 4) << 8;
    ++shown;
  }
}

}  // namespace q3_player_entity_detail

// `ps` into `s`, resting where it is (a client eases between the frames it is told).
inline void q3_player_to_entity(Q3PlayerState& ps, Q3EntityState& s, bool snap) {
  q3_player_entity_detail::common(ps, s, snap);
  s.pos.kind = kQ3TrInterpolate;
}

// `ps` into `s`, moving on in a line from `time` for at most 50 ms.
inline void q3_player_to_entity_ahead(Q3PlayerState& ps, Q3EntityState& s, int32_t time,
                                      bool snap) {
  q3_player_entity_detail::common(ps, s, snap);
  s.pos.kind = kQ3TrLinearStop;
  s.pos.time = time;
  s.pos.duration = 50;
}

}  // namespace ge::classic
