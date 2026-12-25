// A SINGLE PLAYER CHARACTER AT REST, AND ONE LOOKING INTO A FRIEND: where an idle character looks,
// when its head looks round, and how it goes to see a friend lying dead or fighting.
//
// - **Looking round** (`rtcw_cast_idle_look`): a character that may pick a new heading picks one
//   once its next look is more than 3 seconds past (`rtcw_cast_random_yaw`) and sets its view
//   level; a heading within 45 degrees of where it wants to look holds the next look 1 to 3.5
//   seconds off, a wider one half a second. Between picks it turns towards the heading by the turn
//   left times the think's length (seconds) each frame. An idle character that fought turns so
//   when it is on the allies' side and tactical, else it faces where its last enemy really is,
//   with half the pitch (`rtcw_cast_face_halved`). One looking into a friend always may pick.
// - **A random heading** (`rtcw_cast_random_yaw`): up to four random yaws, each a 512-unit line
//   from its eye through the world, the water and the slime (`RtcwYawLine`). The first clear line
//   wins; failing that the line that went farthest, unless none left the eye at all: then the yaw
//   it already wants.
// - **The head looking round** (`rtcw_cast_head_looks`): each frame its head looks round (the
//   body's flag, cleared before every think) when it holds no enemy, is tactical by half or more,
//   and its script has not turned head look off (`headlook off`). A character whose own marks say
//   it stands in its second idle takes that stand whenever it goes idle, and never while it holds
//   an enemy.
// - **Going to see a friend** (`rtcw_cast_inspect_start`): asked to look into a friend (the
//   look-out's answer), the ask is taken off the friend's record and the friend marked looked into
//   when it is dead or fighting. A dead friend is gone to at once; a living one is first offered
//   to the script as `inspectfriendlycombatstart`, whose denial marks it looked into for good and
//   leaves the character as it was. The character's script waits 4 seconds, renewed every frame
//   it goes on. A character holding an enemy turns to that instead; inspecting a dead friend, it
//   takes up a new ask only when the new friend lives.
// - **On the way** (`rtcw_cast_inspect_step`): it chases the friend to within 64. A friend not in
//   the level is waited by while it may still join (the first 3 seconds), else given up. On first
//   coming within reach on the ground or in water: a dead friend's body is offered to the script
//   as `inspectbodyend` (a denial hands the character back to its script, idle); a living friend
//   is seen at once. Then it stays and looks round.
//
// - **Cannot get there**: it faces the first point of the route from the friend towards it that it
//   sees (rtcw_campaign_way.hpp), found once a look into a friend; until then, the friend.
//
// Not yet: the cover a timid character (aggression under 0.3) takes from a fighting friend (cover
// comes with the fights), dangers, doors, a leader to keep near, reloading, and swimming.
//
// ge:summary Return to Castle Wolfenstein's character at rest: the idle look, the head look, and
// ge:summary going to see a friend
// ge:keywords rtcw cast idle idle-yaw random-view-angle headlook stand-idle2 inspect-friendly
// ge:keywords inspectfriendlycombatstart inspectbodyend
// ge:skill shooter
// ge:test tests/rtcw_cast_idle_test.cpp
#pragma once

#include <cstdint>

#include "core/prng.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_seen.hpp"

namespace shooters_edge::server {

// A client's entity flags the characters' AI sets.
inline constexpr int32_t kRtcwFlagHeadLook = 0x20000;      // its head looks round
inline constexpr int32_t kRtcwFlagTurnsWhole = 0x800000;   // its parts all face one way
inline constexpr int32_t kRtcwFlagStandIdleTwo = 0x40000;  // standing, it plays its second idle
// How near a character goes to a friend it looks into, and how long its script waits meanwhile.
inline constexpr float kRtcwInspectReach = 64;
inline constexpr int32_t kRtcwInspectScriptWaitMs = 4000;

// What a character at rest keeps.
struct RtcwIdle {
  float yaw = 0;              // the heading its look turns to
  float yaw_left = 0;         // the turn left to it (degrees; 0: none)
  int32_t next_look_at = 0;   // ms
  bool no_head_look = false;  // its script turned head look off
  int32_t inspect = -1;       // the friend it looks into, -1
  bool on_way = false;        // it was on its way to the friend
  // Where it faces when it cannot get to the friend: the first point of the route it sees, once
  // found (`route_seen`), else the friend.
  ge::shooter::Vec3f route_at;
  bool route_seen = false;
};

// How far (0 to 1) a 512-unit line from the character's eye along `yaw` (degrees) gets.
struct RtcwYawLine {
  void* ctx = nullptr;
  float (*clear)(void* ctx, float yaw) = nullptr;
};
inline constexpr float kRtcwYawLineLength = 512;

float rtcw_cast_random_yaw(ge::core::Rng& rng, float ideal_yaw, const RtcwYawLine& line);

// One frame of the look round over `ideal` (pitch, yaw, roll).
struct RtcwIdleLookNow {
  int32_t now = 0;
  float think_s = 0;
  bool may_pick = false;
};
void rtcw_cast_idle_look(RtcwIdle& idle, ge::shooter::Vec3f& ideal, const RtcwIdleLookNow& now,
                         ge::core::Rng& rng, const RtcwYawLine& line);

// `ideal` facing `at` from `origin` with half the pitch; nearer than 1, only the pitch levels.
void rtcw_cast_face_halved(ge::shooter::Vec3f& ideal, ge::shooter::Vec3f origin,
                           ge::shooter::Vec3f at);

bool rtcw_cast_head_looks(bool has_enemy, float tactical, bool no_head_look);

struct RtcwInspectAsk {
  bool dead = false;      // the friend is dead
  bool fighting = false;  // the friend is in combat
  bool denied = false;    // its script denied `inspectfriendlycombatstart` (a living friend)
};
// False when the character stays as it was.
bool rtcw_cast_inspect_start(RtcwIdle& idle, int32_t friend_slot, RtcwSeen& seen,
                             const RtcwInspectAsk& ask);

struct RtcwInspectNow {
  float distance = 0;      // to the friend
  bool settled = false;    // on the ground or in water
  bool ready = true;       // the friend is in the level
  bool may_wait = false;   // it may still join
  bool dead = false;       // the friend is dead
  bool has_enemy = false;  // the character holds an enemy
};
// kFight: it turns to its enemy; kWait: it stands by the friend until it joins; kIdle: it gives
// up; kBody, kFriend: it just came within reach of the friend, dead or living.
enum class RtcwInspectStep : uint8_t { kFight, kWait, kIdle, kMove, kBody, kFriend, kStay };
RtcwInspectStep rtcw_cast_inspect_step(RtcwIdle& idle, const RtcwInspectNow& now);

}  // namespace shooters_edge::server
