// RETURN TO CASTLE WOLFENSTEIN'S LEVEL SCRIPTS READ: a single player map carries two script files
// beside it, `maps/<map>.script` for its scripted entities (movers, models, cameras, counters) and
// `maps/<map>.ai` for its cast of characters (the player and every enemy and friend by its
// `ainame`). Both are written in one text: blocks named after the entity, each block a list of
// EVENTS (`spawn`, `trigger <name>`, `pain <health>`, ...), each event a list of ACTIONS, one
// action a line (`wait 500`, `trigger nazi1 door1`, `accum 0 bitset 3`). The run is
// games/rtcw/server/rtcw_script_run.hpp.
//
// - **Words**: the generation's plain word reader (gen3/words.hpp): white space, `//` and `/* */`
//   comments skipped, a double-quoted word may hold spaces. An action's words are the rest of its
//   line; everything else crosses lines.
// - **A block is read for one entity at a time**, as the game asks for it, by the generation's
//   level script reader (gen3/level_script.hpp) with this game's events, actions and limits: the
//   file is read from the top up to the first block whose name equals the entity's (without regard
//   to case), every block on the way checked word by word. So a fault in a block at or before the
//   entity's refuses the file for that entity, named by its line; one after it never shows.
//   `faults()` reads every block of the file, for a check of the whole.
// - **An event**: its name (refused when unknown to the file's kind), then words up to the `{`
//   joined by single spaces as its PARAMETERS (an entity script keeps up to 1023 bytes, a cast
//   script 63: longer text is cut), then actions up to the `}`. At most 64 events a block and 63
//   actions an event; more is refused.
// - **An action**: its name (refused when unknown; a few have two names, kept apart in `name`),
//   then the rest of its line joined by single spaces, a word holding a space put back in double
//   quotes, cut at the same lengths as the event's; the action's WORDS are that text read again,
//   so a cut text reads as the run will read it.
// - **A cast block's `attributes { NAME value ... }`** sets the character's attributes by name
//   (`RUNNING_SPEED` ... `PAIN_THRESHOLD_SCALE`, `RtcwCastAttribute`), in any layout across lines;
//   unknown names are passed over. It is read here and blanked out before the events are read. A
//   cast's `statechange` event names states (`RELAXED`, `QUERY`, `ALERT`, `COMBAT`): any other word
//   longer than one letter is refused. A `friendlysightcorpse` event turns the cast's sharing of
//   corpses seen off; each `foundsecret` action read adds one secret to the level.
//
// The tables are the single player release's; the multiplayer release's entity scripts name a
// few actions of their own (`remove`, the objective pictures), read with its rules.
//
// ge:summary Return to Castle Wolfenstein's entity and cast scripts (.script, .ai) read into blocks
// ge:keywords rtcw script level-script entity-script ai-script cast-script maps-script maps-ai
// ge:keywords script-event script-action scriptname ainame attributes statechange foundsecret
// ge:keywords rtcwscriptfile rtcw_script_read campaign
// ge:skill shooter quakec
// ge:test tests/rtcw_script_test.cpp
#pragma once

#include "gen3/level_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::server {

// Which file a script is: the scripted entities' or the cast's.
enum class RtcwScriptKind : uint8_t { kEntity, kCast };

// The entity script's events, in the file's order of names.
enum class RtcwEntityEvent : uint8_t {
  kSpawn,
  kTrigger,
  kPain,
  kDeath,
  kActivate,
  kStopCam,
  kCount
};

// The cast script's events. The numbers are kept: a saved game names an event by its number.
enum class RtcwCastEvent : uint8_t {
  kSpawn,
  kPlayerStart,
  kEnemySight,
  kSight,
  kEnemyDead,
  kTrigger,
  kPain,
  kDeath,
  kActivate,
  kEnemySightCorpse,
  kFriendlySightCorpse,
  kAvoidDanger,
  kBlocked,
  kStateChange,
  kBulletImpact,
  kInspectBodyStart,
  kInspectBodyEnd,
  kInspectSoundStart,
  kInspectSoundEnd,
  kAttackSound,
  kFakeDeath,
  kBulletImpactSound,
  kInspectFriendlyCombatStart,
  kPainEnemy,
  kForcedMg42Unmount,
  kCount
};

// The entity script's actions (one value an action, its second name folded in).
enum class RtcwEntityAction : uint8_t {
  kGotoMarker,
  kPlaySound,
  kPlayAnim,
  kWait,
  kTrigger,
  kAlertEntity,
  kAccum,
  kMissionFailed,
  kMissionSuccess,
  kPrint,
  kFaceAngles,
  kResetScript,
  kAttachToTag,
  kHalt,
  kStopSound,
  kStartCam,
  kEntityScriptName,
  kAiScriptName,
  kMapDescription,
  kAxisRespawnTime,
  kAlliedRespawnTime,
  kObjectiveCount,
  kObjectiveAxisText,
  kObjectiveAlliedText,
  kSetWinner,
  kSetObjectiveStatus,
  kAnnounce,
  kEndRound,
  kSetRoundTimeLimit,
  kBackupScript,
  kRestoreScript,
  kSetHealth,
  kMusicStart,
  kMusicPlay,
  kMusicStop,
  kMusicFade,
  kMusicQueue,
  // Multiplayer's own.
  kObjectiveShortAxisText,
  kObjectiveShortAlliedText,
  kObjectiveImage,
  kSetDefendingTeam,
  kOverviewImage,
  kRemove,
  kCount
};

// The cast script's actions (`runtomarker` is `gotomarker`, `runtocast` is `gotocast`,
// `objectivemet` is `missionsuccess`, `denyactivate` is `deny`).
enum class RtcwCastAction : uint8_t {
  kGotoMarker,
  kWalkToMarker,
  kCrouchToMarker,
  kGotoCast,
  kWalkToCast,
  kCrouchToCast,
  kFollowCast,
  kPlaySound,
  kPlayAnim,
  kClearAnim,
  kWait,
  kAbortIfLoadGame,
  kTrigger,
  kSetAmmo,
  kSetClip,
  kSelectWeapon,
  kNoAttack,
  kSuggestWeapon,
  kAttack,
  kGiveArmor,
  kSetArmor,
  kGiveInventory,
  kGiveWeapon,
  kTakeWeapon,
  kMoveType,
  kAlertEntity,
  kSaveGame,
  kFireAtTarget,
  kGodMode,
  kAccum,
  kSpawnCast,
  kMissionFailed,
  kObjectiveMet,
  kObjectivesNeeded,
  kNoAiDamage,
  kPrint,
  kFaceTargetAngles,
  kResetScript,
  kMount,
  kUnmount,
  kSavePersistant,
  kChangeLevel,
  kEndGame,
  kTeleport,
  kFoundSecret,
  kNoSight,
  kSight,
  kNoAvoid,
  kAvoid,
  kAttrib,
  kDeny,
  kLightningDamage,
  kHeadLook,
  kBackupScript,
  kRestoreScript,
  kStateType,
  kKnockBack,
  kZoom,
  kParachute,
  kCigarette,
  kStartCam,
  kStartCamBlack,
  kStopCam,
  kEntityScriptName,
  kAiScriptName,
  kSetHealth,
  kNoTarget,
  kCvar,
  kMusicStart,
  kMusicPlay,
  kMusicStop,
  kMusicFade,
  kMusicQueue,
  kExplicitRouting,
  kLockPlayer,
  kAnimCondition,
  kPushAway,
  kCatchFire,
  kCount
};

// A character's attributes (`rtcw_cast_table.hpp`).
using ge::classic::kRtcwCastAttributes;
using ge::classic::RtcwCastAttribute;

inline constexpr int kRtcwScriptEventsMost = 64;   // events in one block
inline constexpr int kRtcwScriptActionsMost = 63;  // actions in one event
// The longest parameter text an event or action keeps, by the file's kind.
inline constexpr size_t rtcw_script_text_most(RtcwScriptKind k) {
  return k == RtcwScriptKind::kEntity ? 1023 : 63;
}

struct RtcwScriptAction {
  uint8_t op = 0;                  // RtcwEntityAction or RtcwCastAction by the file's kind
  std::string name;                // the name as the table spells it (`runtomarker` apart)
  std::string text;                // the parameters as kept (joined, quoted, cut)
  std::vector<std::string> words;  // `text` read again as words
  int32_t line = 0;
};

struct RtcwScriptEvent {
  uint8_t kind = 0;    // RtcwEntityEvent or RtcwCastEvent
  std::string params;  // empty when it has none: it then answers every event of its kind
  std::vector<RtcwScriptAction> actions;
  int32_t line = 0;
};

struct RtcwScriptBlock {
  std::string name;  // as the file spells it
  std::vector<RtcwScriptEvent> events;
  // A cast's attributes block: each attribute set, and its value.
  std::array<bool, kRtcwCastAttributes> attribute_set{};
  std::array<float, kRtcwCastAttributes> attribute{};
  bool corpse_sharing_off = false;  // a `friendlysightcorpse` event is in the block
  int32_t secrets = 0;              // `foundsecret` actions read
  ge::gen3::ScriptBlock kit;        // the same events as the kit read them: the run's shape
};

// One entity's block read: `found` false and no fault when the file has none of its name.
struct RtcwScriptRead {
  bool found = false;
  std::string fault;  // empty when it read: else the file, line, what and what to do
  RtcwScriptBlock block;
};

class RtcwScriptFile {
 public:
  // The file's kind, its path in the packs (for faults) and its text.
  RtcwScriptFile(RtcwScriptKind kind, std::string path, std::string text);

  RtcwScriptKind kind() const { return kind_; }
  const std::string& path() const { return path_; }

  // The block of the entity named `name` (its `scriptname` or `ainame`), read as above.
  RtcwScriptRead read(std::string_view name) const;
  // The names of the file's top-level blocks in order (each name once, first spelling kept).
  std::vector<std::string> names() const;
  // Every fault the file's blocks have, each block read as its entity would read it.
  std::vector<std::string> faults() const;

 private:
  RtcwScriptKind kind_;
  std::string path_;
  std::string text_;
};

// A kind's events, actions and caps as the kit's reader and runner take them, each event with
// the rule its argument answers by: `trigger` and `activate` (and a cast's named events) the same
// name, `pain` a health crossed (`"<after> <before>"`), the rest anything.
const ge::gen3::ScriptWords& rtcw_script_words(RtcwScriptKind kind);

// An event's or action's name looked up in a kind's table: -1 when unknown.
int rtcw_script_event_of(RtcwScriptKind kind, std::string_view name);
int rtcw_script_action_of(RtcwScriptKind kind, std::string_view name);
// The table's name of an event or an action (the first name of an action with two).
std::string_view rtcw_script_event_name(RtcwScriptKind kind, uint8_t event);
std::string_view rtcw_script_action_name(RtcwScriptKind kind, uint8_t op);
// A character attribute's name as the attributes block spells it; and back (-1 when unknown).
std::string_view rtcw_cast_attribute_name(RtcwCastAttribute a);
int rtcw_cast_attribute_of(std::string_view name);

}  // namespace shooters_edge::server
