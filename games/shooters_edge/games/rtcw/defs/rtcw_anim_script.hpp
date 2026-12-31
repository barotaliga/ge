// RETURN TO CASTLE WOLFENSTEIN'S ANIMATION SCRIPT: every character's `wolfanim.script` beside its
// animation table (rtcw_anim_table.hpp), which says which clips a body plays for what it is doing
// (its alert state and how it moves), for what happens to it (an event: pain, death, a shot, a
// jump), for a change of alert state, and at random while it stands about (canned clips), each
// chosen by conditions (the weapon held, crouching, an enemy's place, ...).
//
//   classic::RtcwAnimScript script;
//   classic::read_rtcw_anim_script(text, table, &script, &why);   // marks table's clips too
//   const int item = classic::rtcw_move_item(script, kRtcwAlert, kRtcwMoveRun, now);
//
// THE TEXT, words without regard to case (rtcw_anim_words.hpp):
//
// - **Sections**: `defines`, `animations`, `canned_animations`, `statechanges`, `events`, each
//   from its word to the next section's; a section word inside braces is refused.
// - **Defines**: `set <condition> <name> = <values>`, a name for a set of a bit condition's
//   values (`set weapons pistols = luger AND colt`). Other words there are passed over. A weapon
//   define is also an enemy-weapon one. At most 16 a condition, and 10000 bytes of names.
// - **Animations and canned animations**: `state <state> { <movetype> { <conditions> { <commands> }
//   ... } ... }`. **State changes**: `statechange <old> <new> { <conditions> { <commands> } }`.
//   **Events**: `<event> { <conditions> { <commands> } }`. A movetype, state change or event named
//   twice starts its list again (the first list's items still count toward the limit).
// - **Conditions**, one line: `default` (none), or conditions apart by commas. A bit condition
//   (weapons, enemy_position, enemy_weapon, movetype) takes values joined by `AND` (and `MINUS` or
//   `NOT` to take some away), a value being one or more words (`mauser rifle`), a define, `all`, or
//   `none` (the first bit); a value condition with names (mounted, leaning, impact_point,
//   enemy_team, health_level, special_condition) takes one; any other is a plain mark.
// - **Commands**, a line each, at most 8: `<part> <clip> [duration <ms>]`, then for a part that is
//   not `both` optionally a second `<part> <clip> [duration <ms>]` on the same line, then options:
//   `sound <script name>` (a `.wav` refused) and, single player only, `showpart <n>` and `hidepart
//   <n>` (n at most 7; read and checked, and, as the game leaves them, without effect). A line that
//   starts with no part is a command with part -1 holding its options only.
//
// AS THE SHIPPED GAME READS IT, kept: the values joined in one bit condition gather as they go
// (each value adds its bit to the ones before it, so `MINUS` takes away the whole set so far); a
// condition item's second word of bits is carried from one condition to the next (each bit
// condition clears only its first word); a quoted word where a condition or a command starts is
// refused. What a command marks on the table: a clip played on the legs or both under a movetype
// in `animations` gets that movetype's bit (`RtcwClip::movetypes`), and a clip played by the
// `fireweapon` event becomes a firing clip (40 ms to its first frame).
//
// THE LIMITS: 32 items a list and 256 a script in the single player release, 128 and 2048 in the
// multiplayer one.
//
// ge:summary Return to Castle Wolfenstein's animation script (wolfanim.script): read and looked up
// ge:keywords rtcw animation-script wolfanim-script read_rtcw_anim_script state movetype event
// ge:keywords statechange canned-animation condition define weapons enemy-weapon mounted
// ge:keywords leaning impact-point health-level body-part legs torso both duration sound
// ge:keywords showpart hidepart rtcw_move_item rtcw_event_item first-valid-item
// ge:skill classic morph
// ge:test tests/rtcw_anim_script_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_anim_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace ge::classic {

// The alert states, the lowest first.
enum RtcwAnimState : uint8_t { kRtcwRelaxed, kRtcwQuery, kRtcwAlert, kRtcwCombat };
inline constexpr int kRtcwAnimStates = 4;

// How a body moves. 0 is no movetype; kRtcwMoveFallen is the multiplayer release's only.
enum RtcwMovetype : uint8_t {
  kRtcwMoveNone,
  kRtcwMoveIdle,
  kRtcwMoveIdleCrouched,
  kRtcwMoveWalk,
  kRtcwMoveWalkBack,
  kRtcwMoveWalkCrouched,
  kRtcwMoveWalkCrouchedBack,
  kRtcwMoveRun,
  kRtcwMoveRunBack,
  kRtcwMoveSwim,
  kRtcwMoveSwimBack,
  kRtcwMoveStrafeRight,
  kRtcwMoveStrafeLeft,
  kRtcwMoveTurnRight,
  kRtcwMoveTurnLeft,
  kRtcwMoveClimbUp,
  kRtcwMoveClimbDown,
  kRtcwMoveFallen,  // dead, before limbo (multiplayer)
};
inline constexpr int kRtcwMostMovetypes = 18;
constexpr int rtcw_movetypes(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? 17 : 18;
}

enum RtcwAnimEvent : uint8_t {
  kRtcwEventPain,
  kRtcwEventDeath,
  kRtcwEventFireWeapon,
  kRtcwEventJump,
  kRtcwEventJumpBack,
  kRtcwEventLand,
  kRtcwEventDropWeapon,
  kRtcwEventRaiseWeapon,
  kRtcwEventClimbMount,
  kRtcwEventClimbDismount,
  kRtcwEventReload,
  kRtcwEventPickupGrenade,
  kRtcwEventKickGrenade,
  kRtcwEventQuery,
  kRtcwEventInformFriendlyOfEnemy,
  kRtcwEventKick,
  kRtcwEventRevive,
  kRtcwEventFirstSight,
  kRtcwEventRoll,
  kRtcwEventFlip,
  kRtcwEventDive,
  kRtcwEventProneToCrouch,
  kRtcwEventBulletImpact,
  kRtcwEventInspectSound,
};
inline constexpr int kRtcwAnimEvents = 24;

// The part a command plays on (0 none; -1 a command with no part).
enum RtcwBodyPart : int8_t { kRtcwPartNone, kRtcwPartLegs, kRtcwPartTorso, kRtcwPartBoth };

// The conditions; the last two are the single player release's only.
enum RtcwAnimCond : uint8_t {
  kRtcwCondWeapons,
  kRtcwCondEnemyPosition,
  kRtcwCondEnemyWeapon,
  kRtcwCondUnderwater,
  kRtcwCondMounted,
  kRtcwCondMovetype,
  kRtcwCondUnderhand,
  kRtcwCondLeaning,
  kRtcwCondImpactPoint,
  kRtcwCondCrouching,
  kRtcwCondStunned,
  kRtcwCondFiring,
  kRtcwCondShortReaction,
  kRtcwCondEnemyTeam,
  kRtcwCondParachute,
  kRtcwCondCharging,
  kRtcwCondSecondLife,
  kRtcwCondHealthLevel,
  kRtcwCondDefense,
  kRtcwCondSpecialCondition,
};
inline constexpr int kRtcwMostConds = 20;
constexpr int rtcw_conds(RtcwRelease release) { return release == RtcwRelease::kSingle ? 20 : 18; }
// Whether a condition holds bits (several values at once) rather than one value.
constexpr bool rtcw_cond_is_bits(int cond) {
  return cond == kRtcwCondWeapons || cond == kRtcwCondEnemyPosition ||
         cond == kRtcwCondEnemyWeapon || cond == kRtcwCondMovetype;
}

// Where an enemy stands about a body: the bits of kRtcwCondEnemyPosition.
enum RtcwEnemyPosition : uint8_t { kRtcwEnemyNone, kRtcwEnemyBehind, kRtcwEnemyInFront };

// The condition and the value the names `cond` and `value` stand for (a level script's
// `anim_condition`), without regard to case; false when either is none, or the condition has no
// named values.
bool rtcw_anim_condition_named(RtcwRelease release, std::string_view cond, std::string_view value,
                               int* cond_out, int* value_out);

// The names the scripts know weapons by, a weapon's number its place (a bit of the weapons
// conditions): each weapon's pickup name, "(unknown)" for a number no weapon item carries.
std::span<const std::string_view> rtcw_anim_weapon_names(RtcwRelease release);

struct RtcwAnimCondition {
  uint8_t cond = 0;                 // RtcwAnimCond
  std::array<uint32_t, 2> value{};  // bits (64), or the value in [0]
};

struct RtcwAnimCommand {
  std::array<int8_t, 2> part{};       // RtcwBodyPart, or -1
  std::array<int16_t, 2> clip{};      // the table's clip
  std::array<int16_t, 2> duration{};  // ms: the clip's own, or `duration`
  std::string sound;                  // a sound script's name, or empty
};

struct RtcwAnimItem {
  std::vector<RtcwAnimCondition> conditions;  // none: always
  std::vector<RtcwAnimCommand> commands;
};

// A list of items tried in order: indices into RtcwAnimScript::items.
using RtcwAnimList = std::vector<int32_t>;

struct RtcwAnimScript {
  RtcwRelease release = RtcwRelease::kSingle;
  std::vector<RtcwAnimItem> items;  // in reading order, a list's earlier items included
  std::array<std::array<RtcwAnimList, kRtcwMostMovetypes>, kRtcwAnimStates> moves{};
  std::array<std::array<RtcwAnimList, kRtcwMostMovetypes>, kRtcwAnimStates> canned{};
  std::array<std::array<RtcwAnimList, kRtcwAnimStates>, kRtcwAnimStates>
      state_changes{};  // [old][new]
  std::array<RtcwAnimList, kRtcwAnimEvents> events{};
};

constexpr int rtcw_most_list_items(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? 32 : 128;
}
constexpr int rtcw_most_script_items(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? 256 : 2048;
}
inline constexpr int kRtcwMostCommands = 8;
inline constexpr int kRtcwMostDefines = 16;

// Reads `text` against `table` (the clips commands name), in the table's release as `release`;
// false with `why` (the line and what is wrong) on a fault, `table` then possibly marked in part.
bool read_rtcw_anim_script(std::string_view text, RtcwRelease release, RtcwAnimTable& table,
                           RtcwAnimScript* out, std::string* why);

// A body's conditions now, as the game keeps them: a bit condition's value is its bits, a value
// condition's is in [0].
struct RtcwAnimNow {
  std::array<std::array<uint32_t, 2>, kRtcwMostConds> value{};
};

// Whether every condition of `item` holds: a bit condition when any of its bits is set now, a
// value condition when its value is the one now.
bool rtcw_item_holds(const RtcwAnimItem& item, const RtcwAnimNow& now);
// The first item of `list` that holds, or -1.
int rtcw_first_item(const RtcwAnimScript& script, const RtcwAnimList& list, const RtcwAnimNow& now);
// The item a body plays moving as `movetype` in `state`: the state's own list, else each lower
// state's, the first that has an item that holds; -1 for none.
int rtcw_move_item(const RtcwAnimScript& script, int state, int movetype, const RtcwAnimNow& now);
// The canned item for `state` and `movetype` (no fallback to lower states), or -1.
int rtcw_canned_item(const RtcwAnimScript& script, int state, int movetype, const RtcwAnimNow& now);
// The item for a change from `old_state` to `new_state`, or -1.
int rtcw_state_change_item(const RtcwAnimScript& script, int old_state, int new_state,
                           const RtcwAnimNow& now);
// The item for `event`, or -1 (an item with no commands counts as none).
int rtcw_event_item(const RtcwAnimScript& script, int event, const RtcwAnimNow& now);

}  // namespace ge::classic
