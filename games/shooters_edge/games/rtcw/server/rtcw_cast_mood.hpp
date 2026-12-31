// A SINGLE PLAYER CHARACTER'S MOOD: relaxed, querying, alert or in combat, what moves it from
// one to the next, and what it does about the bodies it is aware of.
//
// - **Aware of a body** (`rtcw_cast_aware`): the character has seen it (directly, for a direct
//   look) and has not missed it since, and its reaction time has passed since the last miss. The
//   reaction time is the character's attribute, halved once it has started attacking more than
//   once, and shortened to between half and all of it as the body comes inside 384 units (the
//   distance to the enemy it holds, else to where the body was seen). A body that has just left
//   its sight stays in its awareness five seconds, except for a direct look.
// - **A change of mood** (`rtcw_cast_turn`): the new mood is set at once; nothing more when it is
//   the same. Leaving a query stops the query's animation and pause. Then the script gets
//   `statechange` with the old and new moods' names (`relaxed`, `query`, `alert`, `combat`). If
//   the script denies it, nothing else happens, and the change still counts as made. If not,
//   going into combat with no `statechange` answer calls `enemysight` about the enemy, once per
//   body, with the sight sound unless that is denied too (and then the change counts as refused);
//   then the change's animation plays and the character pauses while it does. A query starts its
//   clock: the first query a minute turns to combat after a second in sight, the second after
//   half a second, the third and later at once.
// - **Looking out** (`rtcw_cast_look`): a character an `attack` action set on a living body goes
//   into combat with it alone. Otherwise it sees nothing while its script or itself holds off
//   attacking, its script blinds it, or it is pausing. Of the bodies it is aware of (in slot
//   order, never itself): living ones it holds as enemies come first; failing those, living ones
//   that could turn hostile (another side, a monster on either side, never a neutral) that it has
//   not yet acted on; failing those, friends it is to inspect. Every body it was aware of counts as
//   acted on. The chosen ones are sorted nearest first (a body at no distance last).
//   - Enemies put a calmer character into combat, the nearest as its enemy for the change.
//   - A query candidate puts a relaxed character into a query locked on the nearest; any other
//     mood ignores it.
//   - A friend to inspect: a dead one is first offered to the script as `inspectbodystart` (a
//     denial marks it inspected and ends the look); then a character not in combat goes alert and
//     inspects it when it is dead or fighting.
//   - Nothing seen: a sound heard in the last two seconds, else a bullet's impact in the last
//     second, is to be looked into.
// - **A query** (`rtcw_cast_query`): the character looks where it saw its enemy, never acts on
//   that sighting again, and turns to combat once its lock-on time has passed with the enemy in
//   sight (at once for a third query), or when the enemy has fired since the query began; out of
//   sight the wait is dropped, so back in sight it turns to combat at once; once its legs'
//   animation is over it relaxes.
//
// The character's records and its mood are the watch's (rtcw_cast_watch.hpp); what the mood adds
// is kept per slot in `RtcwMood`. The script, the names, the sounds and the animations are the
// host's.
//
// ge:summary Return to Castle Wolfenstein's character moods: awareness, state change and its
// ge:summary script events, the look-out for enemies, queries and friends
// ge:keywords rtcw cast mood ai-state statechange query alert combat reaction-time awareness
// ge:keywords scan-for-enemies enemysight inspectbodystart deny-action
// ge:skill shooter
// ge:test tests/rtcw_cast_mood_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "shooters_edge/games/rtcw/server/rtcw_cast_watch.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script.hpp"

namespace shooters_edge::server {

inline constexpr float kRtcwAwareNear = 384;

// What a character's mood keeps beside the watch's record.
struct RtcwMood {
  int32_t enemy = -1;  // the body it holds as its enemy, -1
  int32_t last_enemy = -1;
  int32_t attack_count = 0;  // attacks started on its enemy
  int32_t pause_until = 0;   // an animation plays (ms)
  int32_t hold_fire_until = 0;
  int32_t script_hold_fire_until = 0;
  int32_t script_blind_until = 0;
  int32_t script_target = -1;  // the body an `attack` action set, -1
  int32_t query_began = 0;
  int32_t query_count = 0;
  int32_t query_count_until = 0;
  int32_t query_lock_at = 0;  // in sight past this, combat; -1: at once
  int32_t heard_at = 0;       // a sound to look into (0: none)
  int32_t impact_at = 0;      // a bullet's impact to look into (0: none)
};

struct RtcwMoodAnswer {
  bool found = false;   // the script answers the event
  bool denied = false;  // and denies the action
};

struct RtcwMoodHost {
  void* ctx = nullptr;
  RtcwMoodAnswer (*event)(void* ctx, int32_t slot, RtcwCastEvent kind,
                          std::string_view params) = nullptr;
  std::string_view (*name)(void* ctx, int32_t slot) = nullptr;
  void (*sight_sound)(void* ctx, int32_t slot) = nullptr;
  // The change's animation started: its length (ms), 0 for none.
  int32_t (*turned)(void* ctx, int32_t slot, ge::classic::RtcwCastState from,
                    ge::classic::RtcwCastState to) = nullptr;
  void (*still)(void* ctx, int32_t slot) = nullptr;  // its animation stops
};

// The script's name of a mood.
std::string_view rtcw_mood_name(ge::classic::RtcwCastState s);

bool rtcw_cast_aware(const RtcwSeen& s, float reaction_s, int32_t attack_count, float apart,
                     int32_t now, bool direct);

// Whether a body of side `theirs` could turn hostile to a character of side `ours`.
bool rtcw_cast_may_turn(int32_t ours, int32_t theirs);

// False when the change is refused.
bool rtcw_cast_turn(int32_t slot, RtcwWatchMind& mind, RtcwMood& mood,
                    ge::classic::RtcwCastState to, int32_t now, const RtcwMoodHost& host);

enum class RtcwLookOut : uint8_t { kNothing, kEnemies, kQuery, kInspect, kImpact, kHeard };

struct RtcwLook {
  RtcwLookOut out = RtcwLookOut::kNothing;
  int32_t count = 0;
  std::array<int32_t, kRtcwWatchSlots> who{};  // nearest first
};

struct RtcwLookFrom {
  int32_t slot = 0;
  float reaction_s = 0;  // its reaction time attribute
};

RtcwLook rtcw_cast_look(const RtcwLookFrom& self, std::span<const RtcwWatchBody> bodies,
                        std::span<RtcwWatchMind> minds, RtcwMood& mood, int32_t now,
                        const RtcwMoodHost& host);

struct RtcwQueryNow {
  bool in_sight = false;     // the enemy is in its sight now
  bool enemy_fired = false;  // the enemy has fired since the query began
  int32_t legs_timer = 0;    // its legs' animation still playing (ms)
};

// One frame of a query; true when it ended in combat.
bool rtcw_cast_query(int32_t slot, RtcwWatchMind& mind, RtcwMood& mood, const RtcwQueryNow& now_,
                     int32_t now, const RtcwMoodHost& host);

}  // namespace shooters_edge::server
