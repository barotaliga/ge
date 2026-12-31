// THE CAMPAIGN'S DOORS: sliding doors (`func_door`) and swinging doors (`func_door_rotating`) as
// two-position movers. A door rests shut, opens when used, waits and shuts again; the rules move
// it along the path it is given (the mover push), and these functions say which path.
//
// - **Spawn** (`rtcw_door_spawn`, then `rtcw_doors_finish` once every door is in): a sliding
//   door's open place is its shut place moved along its angle by its size less the lip; a
//   swinging door turns `degrees` (90) about its axis (yaw, or roll or pitch by flag) in
//   `speed` ms. Start-open swaps a sliding door's places; toggle doors wait in both places for a
//   use. Doors sharing a `team` move as one, led by the first, which takes the sliding parts' name,
//   so that whoever calls the name sets the team off once. A door that nothing names keeps no
//   key; one named by anything but an AI door trigger or an invisible user is locked to that
//   (only its named users open it); `key -1` is locked for good.
// - **Use** (`rtcw_door_use`): a character's move touched a door, or the player used one. A door
//   at rest and not already in use opens, unless locked or the user lacks its key; the team's
//   lead is the one used. Opening starts 50 ms on (the user's move ran before the clock moved).
//   A swinging door that would open into its user (the user stands on the side it swings to)
//   swings the other way. Used softly (`RtcwDoorManner`) it swings at half speed, both ways;
//   kicked, it opens at twice its speed and shuts as usual. A door that always makes its noise
//   (a cell's iron one, `type` 5) and a sliding one keep their speed however they are used.
// - **The frame** (`rtcw_doors_frame`, after the movers moved): each lead whose path has run out
//   reaches its end: an opened door waits `wait` (2 s; never with -1) and then shuts, a shut one
//   rests. A toggle door waits for the next use.
// - **A button** (`func_button`) is a sliding door with a button's own speed (40), wait (1 s) and
//   lip (4) and no lock but a `target_lock`'s.
// - **Come all the way open**, each part is left in `doors.reached`, to set off what it names.
// - **Blocked** (`rtcw_door_blocked`): a door that cannot move turns back from where it is (a
//   crusher keeps on); a swinging one tells the characters to leave it be for 2 s.
//
// Each change sets the paths of every part of the team; the parts whose path changed are left in
// `doors.moved` for the rules to place and link. A team's lead starting to open or coming to
// rest shut is left in `doors.portals` (open or not) for the server's sight.
//
// ge:summary Return to Castle Wolfenstein's campaign doors: spawn, teams, locks, use, waits, the
// ge:summary blocked turn back
// ge:keywords rtcw door func_door func_button button func_door_rotating swinging-door
// ge:keywords sliding-door mover-team
// ge:keywords door-key locked-door door-wait toggle-door door-blocked activate
// ge:skill shooter
// ge:test tests/rtcw_game_doors_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

enum class RtcwDoorState : uint8_t { kShut, kOpening, kOpen, kShutting };

// How a door is used: plainly, softly (its user holds walk), or by a kick.
enum class RtcwDoorManner : uint8_t { kPlain, kSoft, kKicked };

// What a use comes through: the user's own hand or body, a thing that names the door, or such a
// thing that nobody set off (a level's script, a wall the map itself broke).
enum class RtcwDoorBy : uint8_t { kHand, kNamed, kNobody };

// What came of a use: it opens, it is locked to this user, or it had no effect (no door, one
// already moving or in use, or an open one).
enum class RtcwDoorUse : uint8_t { kNothing, kLocked, kOpens };

// What locks a door: nothing, the one key a player carries, being named by another entity, or
// for good.
inline constexpr int32_t kRtcwDoorKeyNone = 0, kRtcwDoorKeyCount = 2, kRtcwDoorKeyUnset = 3,
                         kRtcwDoorKeyNamed = 4, kRtcwDoorKeyLocked = 5;

struct RtcwDoorPart {
  int32_t entity = 0;
  int32_t lead = -1;  // the team's first part (its own number when it leads or has no team)
  int32_t next = -1;  // the team's next part, -1 after the last
  bool swings = false;
  bool toggle = false, crusher = false;
  bool no_flip = false;       // swinging: always the way it was built, whoever uses it
  bool stays_open = false;    // swinging: once opened it never reaches its end (and is never used)
  bool always_heard = false;  // swinging: used softly or kicked, it still opens as if plainly
  RtcwDoorManner manner = RtcwDoorManner::kPlain;  // how it was last used, until shut again
  RtcwDoorState state = RtcwDoorState::kShut;
  float shut[3] = {}, open[3] = {};  // sliding: the two places
  float axis[3] = {};                // swinging: the axis it turns about
  float degrees = 0;                 // swinging: how far, signed
  int32_t open_ms = 1, shut_ms = 1;  // how long each way takes
  int32_t wait_ms = 2000;            // at open before shutting; kRtcwDoorStays never
  int32_t key = kRtcwDoorKeyUnset;
  bool in_use = false;       // opened by a use and not yet shut again
  int32_t shut_at = 0;       // level ms when an open door starts to shut (0: not set)
  int32_t user = -1;         // who last had it opened (-1: nobody; only the lead's is known)
  int32_t leave_until = 0;   // level ms until which characters should not try it
  int32_t harm = 0;          // what it takes from who stops it
  int32_t noise = 0;         // the family its noises come from; 0 none, kRtcwDoorClicks a button
  bool starts_open = false;  // its two places, and with them its noises, are swapped
  std::string name, team;    // `name`: what it is called by once the teams are chained
};

inline constexpr int32_t kRtcwDoorClicks = -1;

// What a door says: as it sets out and comes to its end each way, when it is found locked, and
// all the while it moves.
enum class RtcwDoorNoise : uint8_t {
  kOpening,
  kOpen,
  kShutting,
  kShut,
  kLocked,
  kOpeningLoop,
  kShuttingLoop,
  kCount
};

struct RtcwDoorHeard {
  int32_t entity = 0;
  RtcwDoorNoise noise = RtcwDoorNoise::kOpening;
  RtcwDoorManner manner = RtcwDoorManner::kPlain;
};

inline constexpr int32_t kRtcwDoorStays = -1000;

struct RtcwDoorPortal {
  int32_t entity = 0;
  bool open = false;
};

// A part that has come all the way open, which sets off what it names.
struct RtcwDoorOpened {
  int32_t entity = 0;
  int32_t user = -1;
};

struct RtcwDoors {
  std::vector<RtcwDoorPart> parts;
  std::vector<int32_t> part_of;  // by entity number: index in `parts`, -1 for none
  std::vector<int32_t> moved;    // entities whose paths changed, for the rules to place
  std::vector<RtcwDoorPortal> portals;
  std::vector<RtcwDoorOpened> reached;  // for the rules to set off and clear
  std::vector<RtcwDoorHeard> heard;     // for the rules to tell and clear
  int32_t refused = 0;                  // uses that hit no door or a locked one
  int32_t opened = 0;                   // doors opened by a use
};

// The part an entity is, or nullptr.
RtcwDoorPart* rtcw_door_of(RtcwDoors& doors, int32_t entity);
const RtcwDoorPart* rtcw_door_of(const RtcwDoors& doors, int32_t entity);

// A door entity `e` (its brush model linked, so `e.r.mins/maxs` hold its size) set up from its
// spawn `pairs`; false when its class is no door.
bool rtcw_door_spawn(RtcwDoors& doors, RtcwEnt& e, const RtcwSpawnPairs& pairs);

// Once every entity is in: teams chained, keys settled from who names each door (`all`: every
// entity's pairs, by entity number; empty pairs for none).
void rtcw_doors_finish(RtcwDoors& doors, RtcwEnt* ents,
                       const std::vector<const RtcwSpawnPairs*>& all, int32_t level_ms);

// A character's (or the player's) use of `entity` with its body at `user_at`, holding `keys`
// (the keys stat). A thing that names the door opens one locked to that; used by nobody, no lock
// holds, not even one for good.
RtcwDoorUse rtcw_door_use(RtcwDoors& doors, RtcwEnt* ents, int32_t entity, const float user_at[3],
                          int32_t keys, RtcwDoorManner manner, int32_t level_ms,
                          RtcwDoorBy by = RtcwDoorBy::kHand);
// The map itself uses door `entity` with nobody behind it, as a script's order through a relay at
// `from` does: no lock holds it, one open waits anew, one under way turns back. True when it opens.
bool rtcw_door_by_map(RtcwDoors& doors, RtcwEnt* ents, int32_t entity, const float from[3],
                      int32_t level_ms);

// The entity is a door no more: it is taken out of its level.
void rtcw_door_gone(RtcwDoors& doors, int32_t entity);

// The lead `lead` moved this frame without being blocked: each part whose path ran out reaches
// its end, and doors due to shut start shutting.
void rtcw_doors_frame(RtcwDoors& doors, RtcwEnt* ents, int32_t level_ms);

// The team led by `lead` could not move (its paths already put back by the frame lost).
void rtcw_door_blocked(RtcwDoors& doors, RtcwEnt* ents, int32_t lead, int32_t level_ms);

}  // namespace shooters_edge::server
