// WHO LOOKS AT WHOM EACH FRAME IN A SINGLE PLAYER LEVEL: the sight pass over the level's client
// slots (the player in slot 0, the characters after it), and what each sighting or miss does.
//
// - **The budget.** A frame's round makes 50 checks a second of the time it covers, counting at
//   most 100 ms of it, and never fewer than 5: so 5 for any frame that covers time. A frame that
//   covers none makes no pass, and neither does a frame while a save loads.
// - **The player first.** Every awake living character checks the living player, unless its last
//   check of them saw them directly, or it checked them within the last 40 to 79 ms (drawn each
//   time). These checks are outside the budget, so how soon a character sees the player depends
//   on its reaction, not the frame rate.
// - **Then the round.** Every pair of slots, the viewer's row by row, takes its turn where the last
//   frame's round stopped; the round stops once it has made one check more than the budget, and
//   starts again from the top when it reaches the end. A pair is passed over (and costs nothing)
//   when the viewer is free, asleep, dead or blinded by its script, the other is free, asleep or
//   the viewer itself, the viewer checked it within 200 ms (or later than now, after a load), it
//   is dead and was already seen dead, or it is a friend seen at the last check unhurt since,
//   checked within 2 to 3 seconds (500 ms to 1 s when that friend is fighting).
// - **A check** is rtcw_cast_sight.hpp's, from the viewer's eye along its view, with its mood; a
//   body not to be targeted is never seen.
// - **A sighting** (rtcw_cast_seen.hpp) records it and calls the script's sight events; a foe may
//   become an enemy; a friend (of a viewer on the allies' or the Nazis' side) seen dead or fighting
//   is to be inspected, seen alert makes a calmer viewer go alert. Then, when the one seen is alive
//   and of exactly the viewer's side (not neutral), the viewer goes through every other slot: in
//   share range it takes the friend's record (rtcw_seen_share; a foe the friend held becomes ours
//   with its `enemysight`, and a friend that saw a foe we never saw tells us of it), out of range
//   only bodies both have seen are looked at; either way a viewer in combat takes as an enemy
//   every body the friend holds as one.
// - **A miss** stamps the record and leaves the chase trail.
// - **What reaches the game** goes through `RtcwWatchHost` the moment it happens, in order: the
//   script events, going alert (the host changes the slot's state, which later checks in the same
//   pass read), and a friend telling of a foe (its animation). A character on fire running from
//   what it sees, and the character's own sight sound, come with their own steps.
//
// Where each body is, how it looks (its head's place and turn, or its origin raised and its view)
// and its attributes are the caller's; the records, the friend's corpse mark and the mood are
// kept here between frames.
//
// ge:summary Return to Castle Wolfenstein's sight pass: who checks whom each frame, sightings,
// ge:summary misses, sharing among friends, the budget and the round
// ge:keywords rtcw cast sight-pass sight-update visibility-list round-robin sight-budget
// ge:keywords share-sight enemysight go-alert inform-friendly rtcw_watch_frame
// ge:skill shooter
// ge:test tests/rtcw_cast_watch_test.cpp
#pragma once

#include "core/prng.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_seen.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_sight.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace shooters_edge::server {

// The campaign's client slots: the player and up to 63 characters.
inline constexpr int kRtcwWatchSlots = 64;

// One slot as the pass reads it this frame.
struct RtcwWatchBody {
  bool in_use = false;
  bool thinks = false;    // a character, not the player
  bool inactive = false;  // waits for its script to wake it
  bool named = false;     // has a name its script events can give
  int32_t health = 0;
  int32_t died_at = 0;  // ms of level time
  int32_t team = 0;     // a RtcwCastTeam number
  RtcwSightBody body;   // its number, origin, box, view height, not-target mark
  ge::shooter::Vec3f velocity;
  ge::shooter::Vec3f eye, view;  // where it looks from and the angles it looks along
  // A character's own (the player leaves them 0):
  float fov = 0, alertness = 0, inner_radius = 0;
  bool zooming = false;
  bool fought = false;      // has had an enemy before
  bool has_enemy = false;   // holds an enemy now
  int32_t blind_until = 0;  // its script lets it see nothing through this time (ms)
};

// What a slot keeps of its looking between frames.
struct RtcwWatchMind {
  std::array<RtcwSeen, kRtcwWatchSlots> seen{};
  ge::classic::RtcwCastState state = ge::classic::RtcwCastState::kRelaxed;
  bool corpse_said = false;  // `friendlysightcorpse` called this level
};

enum class RtcwWatchCallKind : uint8_t {
  kSight,              // script event `sight`, about the friend seen
  kEnemySight,         // script event `enemysight`, about the new enemy
  kEnemySightCorpse,   // script event `enemysightcorpse`, about the dead foe
  kFriendSightCorpse,  // script event `friendlysightcorpse`
  kGoAlert,            // the slot goes alert (the host changes its state)
  kTellFriend,         // the slot tells a friend of `about`, a foe (its animation)
};

struct RtcwWatchCall {
  RtcwWatchCallKind kind = RtcwWatchCallKind::kSight;
  int32_t slot = 0;
  int32_t about = 0;
};

struct RtcwWatchHost {
  void* ctx = nullptr;
  void (*call)(void* ctx, const RtcwWatchCall& call) = nullptr;
};

// Where the round stopped: the next pair, as viewer * slots + other.
struct RtcwWatchCursor {
  int32_t next = 0;
};

struct RtcwWatchFrame {
  int32_t time = 0;            // ms of level time
  int32_t elapsed_ms = 0;      // since the last frame
  int32_t since_load_ms = -1;  // since a save was loaded (negative: none)
  bool loading = false;        // a save is loading: no pass
};

// The round's checks for a frame covering `elapsed_ms` (0 when it covers none).
int32_t rtcw_watch_budget(int32_t elapsed_ms);

// One frame's pass over `bodies` and `minds` (kRtcwWatchSlots each).
void rtcw_watch_frame(const RtcwSightWorld& world, std::span<const RtcwWatchBody> bodies,
                      std::span<RtcwWatchMind> minds, RtcwWatchCursor& cursor, ge::core::Rng& rng,
                      const RtcwWatchFrame& frame, const RtcwWatchHost& host);

// Viewer `viewer` sees `seen` at once, out of the pass (a body that touched it): the sighting as
// the pass makes one, its script events, marks, friend's calls and sharing included.
void rtcw_watch_sees(std::span<const RtcwWatchBody> bodies, std::span<RtcwWatchMind> minds,
                     int32_t viewer, int32_t seen, ge::core::Rng& rng, const RtcwWatchFrame& frame,
                     const RtcwWatchHost& host);

}  // namespace shooters_edge::server
