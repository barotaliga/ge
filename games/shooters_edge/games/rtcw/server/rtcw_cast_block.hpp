// A SINGLE PLAYER CHARACTER BLOCKED ON ITS WAY: after each move over its bot map, a character
// looks whether something stands in its way, and if so steps aside for a moment.
//
// - **The look** (`rtcw_cast_blocked`): at most every 0.3 seconds, and only while it moves (some
//   speed, or a forward or side push in its last command), a copy of its body runs this frame's
//   command once for 0.6 seconds. It is blocked when that run touches something that stops a
//   run (a client, an entity that is not a mover at rest, a scripted mover) other than the ground
//   under it and the entity it heads for, unless the run already went past its goal.
// - **The blocker** (`rtcw_cast_blocker`): of what the run touched, the last that counts. An
//   entity counts when it is a scripted mover, or when the run hardly left the start (under 10).
//   The player counts. A character counts unless it is the one being followed or already walking
//   away; one asked to step aside in the last half second and not done so counts; one that keeps
//   its place (`noavoid` in its script) is asked to step aside now (`RtcwBlockHost::ask`), and
//   counts when it finds nowhere to go.
// - **The script** hears `blocked <name>` when the blocker is a named client within 128; when an
//   event of its script answers (or denied what it did), the script handles it and nothing more
//   happens.
// - **The search** (`rtcw_cast_avoid`): only on the ground, at most one character a level frame,
//   with a rest between searches (50 ms plus up to half a second, and up to half a second of grace
//   taken off). A fan of headings round its view: towards a goal, 35-degree steps out to 140 on
//   one side (the side swaps every half second; straight ahead is not tried); with no goal, 60-
//   degree steps out to 300, straight ahead too. Blocked by an entity (not a client), both sides
//   are tried. Each heading is a copy of its body running forward flat out for five runs of 0.4
//   seconds, from its last command. The heading goes into the command's yaw with no account of
//   the body's delta angles, so the fan turns with them (the original's own way, kept). The best
//   end stands on the ground and is nearest the goal, or with no goal farthest from the start, and
//   with a goal its route from there is less than 2 seconds (200 route units) longer.
// - **Stepping aside**: towards the end found, for 0.1 to 0.3 seconds from an entity, 0.3 to 0.7
//   from a client, at 200, jumping when the move stands it on an obstacle, looking the way it
//   goes. A search that finds nothing rests the look for 0.3 seconds.
// - **Asked to step aside** (`RtcwBlock::aside_until`): a character asked walks to the end it
//   found for a second, whatever it does.
//
// - **After a client's move** (the player's or a character's): a character it touched and is
//   aware of (directly seen, by its reaction) sees it at once; one of its side standing still
//   (under 5), not keeping its place and not already asked within the next 0.1 s is asked to step
//   aside (`rtcw_cast_makes_way`) and walks for a second to where its search found: with no goal,
//   or, following a leader (rtcw_campaign_company.hpp), on towards that leader, which may ask it
//   on the move too.
//   A character touching a brush mover uses it (`rtcw_cast_uses`), as doors are opened, unless it
//   is a static brush, a button, a prop or a leading tram car that can be broken (health under
//   999).
//
// - **Running from a danger** (rtcw_cast_danger.hpp), the search tries every way, goal or not, and
//   the best end is the one furthest from the danger.
//
// - **Fighting**, it steps nowhere it could not hit its enemy from, while it can hit it from where
//   it stands (`RtcwBlockHost::hits`).
//
// ge:summary Return to Castle Wolfenstein's character blocked on its way: the look, the step aside
// ge:keywords rtcw cast blocked avoid obstruction step-aside predict-movement noavoid
// ge:skill shooter
// ge:test tests/rtcw_cast_block_test.cpp
#pragma once

#include <cstdint>

#include "core/prng.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_run.hpp"

namespace shooters_edge::server {

// What a character keeps of being blocked.
struct RtcwBlock {
  int32_t steer_until = 0;   // ms: it steps aside through this time; the look rests 0.3 s after
  float steer_yaw = 0;       // degrees: the way it steps aside
  int32_t search_after = 0;  // ms: its next search (less a grace)
  int32_t aside_until = 0;   // ms: asked by another, it walks to `aside_at` through this time
  ge::shooter::Vec3f aside_at;
  bool keeps_place = false;  // `noavoid`: it is asked to step aside instead of others
};

// What the level's characters share: the level frame the last search ran in.
struct RtcwBlockShared {
  int32_t searched_at = -1;
};

// One run of a copy of a body: where it ended, standing on what, and what the last run touched.
struct RtcwPredict {
  RtcwRunStop stop = RtcwRunStop::kNone;
  ge::shooter::Vec3f end;
  int32_t ground = ge::classic::kRtcwEntityNone;
  int32_t touch_count = 0;
  int32_t touch[ge::classic::kRtcwMaxTouch] = {};
};

// `frames` runs of `frame_ms` from `ps` (copied) with `cmd`. With `hit` 0 or more it stops on
// touching `hit` (reached) or what `host.stops` names (stopped), and with `hit_at` each run after
// the first heads straight there. Ending in the air, it drops onto what lies up to 32 below.
RtcwPredict rtcw_cast_predict(ge::classic::RtcwPlayerState ps, ge::classic::RtcwCommand cmd,
                              int32_t frames, int32_t frame_ms, int32_t hit,
                              const RtcwRunHost& host, const ge::shooter::Vec3f* hit_at = nullptr);

// A search for somewhere to step aside to.
struct RtcwAvoidAsk {
  ge::classic::RtcwPlayerState ps;
  ge::classic::RtcwCommand cmd;  // its last command
  int32_t now = 0;
  bool has_goal = false;
  ge::shooter::Vec3f goal;
  bool wide = false;    // blocked by an entity: both sides
  bool averts = false;  // it runs from a danger at `danger`: any way, the furthest from it
  ge::shooter::Vec3f danger;
};

// What the search and the look ask of the game.
struct RtcwBlockHost {
  void* ctx = nullptr;
  RtcwRunHost run;
  // The route time to the goal from `from` (0 when it has none).
  int32_t (*travel)(void* ctx, ge::shooter::Vec3f from) = nullptr;
  // What blocks: `entity` as a blocker.
  struct Blocker {
    enum class Kind : uint8_t { kEntity, kScriptMover, kPlayer, kCharacter } kind = Kind::kEntity;
    ge::shooter::Vec3f origin, velocity;
    bool named = false;          // a client with a name the script can hear
    RtcwBlock* block = nullptr;  // a character's
  };
  Blocker (*blocker)(void* ctx, int32_t entity) = nullptr;
  // Asks the character in `entity` to search for somewhere to step aside to (no goal, blocked by
  // a client); true with the end found in `at`.
  bool (*ask)(void* ctx, int32_t entity, ge::shooter::Vec3f& at) = nullptr;
  // Sends `blocked` naming `entity` to the character's script: true when the script takes it.
  bool (*heard)(void* ctx, int32_t entity) = nullptr;
  // Whether it may step to `at` for its fight's sake; null: anywhere.
  bool (*hits)(void* ctx, ge::shooter::Vec3f at) = nullptr;
};

// The search: true with the end found in `at`.
bool rtcw_cast_avoid(RtcwBlock& b, RtcwBlockShared& shared, const RtcwAvoidAsk& ask,
                     const RtcwBlockHost& host, ge::core::Rng& rng, ge::shooter::Vec3f& at);

// A character's look this frame.
struct RtcwBlockNow {
  ge::classic::RtcwPlayerState ps;
  ge::classic::RtcwCommand cmd;       // this frame's
  ge::classic::RtcwCommand last_cmd;  // the last frame's
  int32_t now = 0;
  int32_t self = 0;
  int32_t follow = -1;       // the entity it follows
  int32_t goal_entity = -1;  // the entity it heads for, -1
  bool has_goal = false;
  ge::shooter::Vec3f goal;
  bool averts = false;  // it runs from a danger at `danger`
  ge::shooter::Vec3f danger;
};

// Of what a blocked run touched, the blocker: an entity number, or -1.
int32_t rtcw_cast_blocker(const RtcwBlockNow& now, const RtcwPredict& run,
                          const RtcwBlockHost& host);

// The look: true while it steps aside, its way in `dir` (flat, of length 1).
bool rtcw_cast_blocked(RtcwBlock& b, RtcwBlockShared& shared, const RtcwBlockNow& now,
                       const RtcwBlockHost& host, ge::core::Rng& rng, ge::shooter::Vec3f& dir);

// Whether bodies of sides `a` and `b` are friends: one side, or a neutral not held as an enemy
// (`held`: the first holds the second as one).
bool rtcw_cast_same_side(int32_t a, int32_t b, bool held);

// Whether a character of the mover's side (`same_side`) standing at `speed` is asked to step
// aside from the mover at `now`.
bool rtcw_cast_makes_way(const RtcwBlock& other, bool same_side, float speed, int32_t now);

// What a character touching a brush mover finds: its class and its health.
struct RtcwTouchedMover {
  bool brush = false;  // a mover with a brush model
  bool fixed = false;  // a static brush or a button
  bool prop = false;
  bool tram = false;  // a leading tram car (one that can be broken)
  int32_t health = 0;
};
// Whether it uses it.
bool rtcw_cast_uses(const RtcwTouchedMover& m);

// The speed it steps aside at, and how long one asked walks aside.
inline constexpr float kRtcwStepAsideSpeed = 200;
inline constexpr int32_t kRtcwAsideMs = 1000;

}  // namespace shooters_edge::server
