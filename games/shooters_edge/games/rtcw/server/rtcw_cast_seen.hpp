// WHO A SINGLE PLAYER CHARACTER HAS SEEN: the record a character keeps of every other body, what a
// sighting or a miss writes into it, and what it leads to.
//
// - **A sighting** stamps the time (and, for a direct look rather than a sound, the direct time
//   and place), keeps where the body was and how it moved, notes its health less one, marks the
//   sighting as not yet acted on, and forgets the chase trail.
// - **A miss** stamps the time, and while the body is being chased leaves up to three trail marks
//   where it is, one each whole second after it was last seen.
// - **The script's sight events.** A named body seen dead that died after it was last seen calls
//   `enemysightcorpse` (a foe) or, once a level, `friendlysightcorpse` (a friend). A named living
//   friend seen for the first time calls `sight`. A foe's first sighting calls nothing here; its
//   `enemysight` is called once per body when the character takes it as an enemy.
// - **Taking a foe as an enemy**: a body of another side seen inside the inner detection radius
//   (ten times as far for a zoomed sniper), or any of them once the character is alert.
// - **A friend seen**: dead, it is to be inspected (once); fighting an enemy while we are not, the
//   same; merely alert while we are calmer, we go alert too.
// - **Sharing**: a character within 384 units of a living friend of exactly its side (not a
//   neutral) takes the friend's record of each third body when the friend saw it more recently,
//   or saw it as an enemy in the last five seconds while we do not. The friend's record is copied
//   whole except our marks and a later sighting time of our own; a foe the friend held as an enemy
//   becomes ours. When we had never seen it directly and the friend had, the friend tells of it.
//
// ge:summary Return to Castle Wolfenstein's character sightings: the record, sight events, enemies,
// ge:summary friends' calls and sharing
// ge:keywords rtcw cast sighting visibility-list sight enemysight enemysightcorpse
// ge:keywords friendlysightcorpse inner-detection-radius chase-marker share-sight inspect
// ge:skill shooter
// ge:test tests/rtcw_cast_seen_test.cpp
#pragma once

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"

#include <array>
#include <cstdint>

namespace shooters_edge::server {

inline constexpr uint8_t kRtcwSeenEnemy = 0x01;
inline constexpr uint8_t kRtcwSeenInspected = 0x02;
inline constexpr uint8_t kRtcwSeenInspect = 0x04;
inline constexpr uint8_t kRtcwSeenUnhandled = 0x08;  // seen, not yet acted on
inline constexpr uint8_t kRtcwSeenEnemySaid = 0x10;  // `enemysight` called for it
inline constexpr float kRtcwShareRange = 384;
inline constexpr int kRtcwTrailMarks = 3;

struct RtcwSeen {
  std::array<ge::shooter::Vec3f, kRtcwTrailMarks> trail{};
  ge::shooter::Vec3f seen_pos, seen_vel, direct_pos;
  int32_t seen_at = 0, checked_at = 0, missed_at = 0;  // 0: never
  int32_t direct_at = 0, direct_checked_at = 0, direct_missed_at = 0;
  int32_t health_seen = 0;
  uint8_t marks = 0;
  uint8_t trail_count = 0;
};

void rtcw_seen_now(RtcwSeen& s, ge::shooter::Vec3f pos, ge::shooter::Vec3f vel, int32_t health,
                   int32_t time, bool direct);
void rtcw_seen_missed(RtcwSeen& s, ge::shooter::Vec3f pos, int32_t time, bool direct);

enum class RtcwSightEvent : uint8_t { kNone, kSight, kEnemyCorpse, kFriendCorpse };

// The event a sighting asks for; `last_seen` is the record's time before it. `corpse_said` is the
// character's once-a-level mark for a friend's corpse.
struct RtcwSightOf {
  int32_t last_seen = 0;
  int32_t died_at = 0;
  bool named = false, dead = false, friend_side = false;
};
RtcwSightEvent rtcw_sight_event(const RtcwSightOf& of, bool& corpse_said);

// Whether the sighting makes a foe an enemy (for one not yet held so).
bool rtcw_seen_takes_enemy(const RtcwSeen& s, float apart, float inner_radius, bool zooming,
                           ge::classic::RtcwCastState state);

enum class RtcwFriendCall : uint8_t { kNone, kInspect, kGoAlert };
struct RtcwFriendSeen {
  bool dead = false;
  bool thinks = false;  // a character, not the player
  bool fighting_an_enemy = false;
  ge::classic::RtcwCastState state = ge::classic::RtcwCastState::kRelaxed;
};
RtcwFriendCall rtcw_seen_friend(RtcwSeen& s, const RtcwFriendSeen& f,
                                ge::classic::RtcwCastState mine);

struct RtcwShareResult {
  bool shared = false;
  bool became_enemy = false;
  bool told = false;  // the friend tells of an enemy we never saw directly
};
RtcwShareResult rtcw_seen_share(RtcwSeen& mine, const RtcwSeen& theirs, int32_t time);

// True the first time: `enemysight` is to be called for this body.
bool rtcw_seen_say_enemy(RtcwSeen& s);

}  // namespace shooters_edge::server
