// A RETURN TO CASTLE WOLFENSTEIN PLAYER AS OTHERS SEE IT: what a player's own client is told
// (`RtcwPlayerState`) turned into the entity every other client is told (`RtcwEntityState`). The
// server writes it after each command a player sends and at the end of each frame; a predicting
// client writes it for its own player. The same in both releases, but for two numbers each holds
// apart (`RtcwPlayerLook`: where a body is gibbed, and which kept value says a mounted gun is in
// use).
//
// - **Shown or not**: a body is shown as a player unless it watches (spectator, intermission),
// waits
//   in limbo for the next wave, or was blown apart (health at the gib line or under).
// - **Place and view** both say "eased between frames"; with `snap` each part is cut toward zero.
// - **The mounted gun** is marked on the player's own flags first, so its client keeps the mark
//   too; the dead mark is the entity's alone.
// - **Events**, two ways at once: the single event slot shows the outside event, else the oldest of
//   the player's own not yet shown (two bits of count above it); and every event the player made
//   since the last call is copied into the entity's ring of four, overwriting the oldest.
//
// ge:summary Return to Castle Wolfenstein's player state written as the entity others are told
// ge:keywords rtcw rtcw-player-entity player-state entity-state snap gib-line limbo mounted-gun
// ge:keywords event-ring external-event movement-dir invisible
// ge:skill classic shooter
// ge:test tests/rtcw_player_entity_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

inline constexpr int32_t kRtcwTypeInvisible = 10;     // sent for its events alone, never drawn
inline constexpr int32_t kRtcwFlagMountedGun = 0x40;  // behind a mounted gun: no flash of its own
inline constexpr int32_t kRtcwFlagTyping = 0x1000;    // or in a menu
inline constexpr int32_t kRtcwFlagUnheard = 0x2000;   // nothing came from his machine for a while

// A match's entity that smokes until told otherwise: a broken gun, or something burnt black.
inline constexpr int32_t kRtcwMpFlagSmokes = 0x10000, kRtcwMpFlagSmokesBlack = 0x4000;

// The two numbers the releases hold apart.
struct RtcwPlayerLook {
  int32_t gib_line;  // health at or under which a body is blown apart
  int32_t gun_kept;  // the kept value (`persistant`) that says a mounted gun is in use
};

constexpr RtcwPlayerLook rtcw_player_look(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? RtcwPlayerLook{-40, 14} : RtcwPlayerLook{-175, 12};
}

namespace rtcw_player_entity_detail {

inline float cut(float v, bool snap) {
  return snap ? static_cast<float>(static_cast<int32_t>(v)) : v;
}

inline void place(RtcwTrajectory& t, const float (&from)[3], bool snap) {
  t.kind = kRtcwTrInterpolate;
  for (int i = 0; i < 3; ++i) t.base[i] = cut(from[i], snap);
}

// The single slot: the outside event wins; else the oldest unshown one of the player's own (those
// fallen out of the ring of four are skipped).
inline void show_one(const RtcwPlayerState& ps, RtcwMoveKeep& keep, RtcwEntityState& s) {
  if (keep.external_event != 0) {
    s.event = keep.external_event;
    s.event_parm = keep.external_event_parm;
    return;
  }
  int32_t& next = keep.entity_event_sequence;
  if (next >= ps.event_sequence) return;
  if (next < ps.event_sequence - kRtcwMaxEvents) next = ps.event_sequence - kRtcwMaxEvents;
  const int32_t slot = next & (kRtcwMaxEvents - 1);
  s.event = ps.events[slot] | (next & 3) << 8;
  s.event_parm = ps.event_parms[slot];
  ++next;
}

// The ring: every event since the last call, in order, pushed onto the entity's own.
inline void copy_ring(const RtcwPlayerState& ps, RtcwMoveKeep& keep, RtcwEntityState& s) {
  for (; keep.old_event_sequence != ps.event_sequence; ++keep.old_event_sequence) {
    const int32_t from = keep.old_event_sequence & (kRtcwMaxEvents - 1);
    const int32_t to = s.event_sequence++ & (kRtcwMaxEvents - 1);
    s.events[to] = ps.events[from];
    s.event_parms[to] = ps.event_parms[from];
  }
}

}  // namespace rtcw_player_entity_detail

// `ps` written into `s`. The player's own flags gain or lose the mounted-gun mark, and `keep`'s
// event counters move on.
inline void rtcw_player_to_entity(RtcwPlayerState& ps, RtcwMoveKeep& keep, RtcwEntityState& s,
                                  RtcwRelease release, bool snap) {
  namespace d = rtcw_player_entity_detail;
  const RtcwPlayerLook look = rtcw_player_look(release);
  const int32_t health = ps.stats[kRtcwStatHealth];
  const bool watching = ps.move_type == kRtcwMoveSpectator ||
                        ps.move_type == kRtcwMoveIntermission ||
                        (ps.move_flags & kRtcwFlagLimbo) != 0;
  s.type = watching || health <= look.gib_line ? kRtcwTypeInvisible : kRtcwTypePlayer;
  s.number = s.client = ps.client;
  d::place(s.pos, ps.origin, snap);
  d::place(s.apos, ps.view_angles, snap);
  // The legs' heading is a signed byte.
  s.angles2[1] =
      static_cast<float>(ps.movement_dir > 128 ? ps.movement_dir - 256 : ps.movement_dir);
  s.legs_anim = ps.legs_anim;
  s.torso_anim = ps.torso_anim;

  if (ps.persistant[look.gun_kept] != 0) {
    ps.entity_flags |= kRtcwFlagMountedGun;
  } else {
    ps.entity_flags &= ~kRtcwFlagMountedGun;
  }
  s.flags = health > 0 ? ps.entity_flags & ~kRtcwFlagDead : ps.entity_flags | kRtcwFlagDead;

  d::show_one(ps, keep, s);
  d::copy_ring(ps, keep, s);

  s.weapon = ps.weapon;
  s.ground_entity = ps.ground_entity;
  int32_t held = 0;
  for (int i = 0; i < kRtcwListEntries; ++i) held |= (ps.powerups[i] != 0 ? 1 : 0) << i;
  s.powerups = held;
  s.ai_character = ps.ai_character;
  s.team = ps.team;
  s.ai_state = ps.ai_state;
}

}  // namespace ge::classic
