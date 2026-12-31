// RETURN TO CASTLE WOLFENSTEIN'S CHARACTERS: the eighteen kinds of person and creature the single
// player levels place (`ai_soldier`, `ai_zombie`, ...), each with the numbers it starts from.
//
// A character's number goes into its player state, so the order is fixed. Its row gives:
//
// - **The attributes** (`RtcwCastAttribute`): run, walk and crouch speeds, the field of view, the
//   turn speed, the skills (leading, aiming, accuracy, attacking, reacting), how often it crouches
//   in a fight and at rest, its aggression, tactics and camping, its alertness (a range), its
//   starting health, how far it hears in and out of sight, the radius inside which it fights at
//   once, and its pain threshold's scale. A level changes them by an entity's `aiattributes` key
//   and the cast's `attributes` block, in that order (`rtcw_cast.hpp`).
// - **Its sound scripts** by event (`RtcwCastSound`): sighting the player, attacking, orders,
//   death, a quiet death, death by fire, pain, and the slots a kind uses for its own sounds (a
//   zombie's swipe and miss in the stay and follow slots). Empty where it has none.
// - Its side, its default skin, the weapons it starts with, its box (small: 36 wide, large: 64
//   wide; the head's height crouching and standing), its behaviour marks, the special attacks it
//   runs for the three monster attack weapons, a sound it loops while alive, and the state it
//   starts in (relaxed, or alert for the monsters).
//
// ge:summary Return to Castle Wolfenstein's single player characters:
// ge:summary attributes, sounds, side, skin, weapons, box
// ge:keywords rtcw cast-table ai-character character-defaults attributes running-speed fov
// ge:keywords aim-skill starting-health hearing-scale inner-detection-radius pain-threshold
// ge:keywords ai-team bbox-large sound-script special-attack ai_soldier ai_zombie ai_loper
// ge:keywords rtcw_cast_row rtcw_cast_for_class
// ge:skill classic shooter
// ge:test tests/rtcw_cast_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace ge::classic {

enum class RtcwCastCharacter : uint8_t {
  kNone = 0,
  kSoldier = 1,
  kAmerican = 2,
  kZombie = 3,
  kWarriorZombie = 4,
  kVenom = 5,
  kLoper = 6,
  kEliteGuard = 7,
  kStimDual = 8,    // two machine guns
  kStimRocket = 9,  // a rocket in the left hand
  kStimTesla = 10,  // a tesla in the left hand
  kSuperSoldier = 11,
  kBlackGuard = 12,
  kProtosoldier = 13,
  kFrogman = 14,
  kHelga = 15,
  kHeinrich = 16,
  kPartisan = 17,
  kCivilian = 18,
  kCount = 19
};

// A character's attributes, in the order the attributes block and the `aiattributes` key name them.
enum class RtcwCastAttribute : uint8_t {
  kRunningSpeed = 0,
  kWalkingSpeed = 1,
  kCrouchingSpeed = 2,
  kFov = 3,
  kYawSpeed = 4,
  kLeader = 5,
  kAimSkill = 6,
  kAimAccuracy = 7,
  kAttackSkill = 8,
  kReactionTime = 9,
  kAttackCrouch = 10,
  kIdleCrouch = 11,
  kAggression = 12,
  kTactical = 13,
  kCamper = 14,
  kAlertness = 15,
  kStartingHealth = 16,
  kHearingScale = 17,
  kHearingScaleNotPvs = 18,
  kInnerDetectionRadius = 19,
  kPainThresholdScale = 20,
  kCount = 21
};
inline constexpr int kRtcwCastAttributes = static_cast<int>(RtcwCastAttribute::kCount);
using RtcwCastAttributes = std::array<float, kRtcwCastAttributes>;

enum class RtcwCastSound : uint8_t {
  kSight = 0,
  kAttack = 1,
  kOrders = 2,
  kDeath = 3,
  kQuietDeath = 4,
  kFlameDeath = 5,
  kPain = 6,
  kStay = 7,
  kFollow = 8,
  kOrdersDeny = 9,
  kMisc = 10,
  kCount = 11
};

// The sides; the spare ones are numbers a level's `aiteam` key may use.
enum class RtcwCastTeam : uint8_t {
  kNazi = 0,
  kAllies = 1,
  kMonster = 2,
  kSpare1 = 3,
  kSpare2 = 4,
  kSpare3 = 5,
  kSpare4 = 6,
  kNeutral = 7
};

enum class RtcwCastState : uint8_t { kRelaxed = 0, kQuery = 1, kAlert = 2, kCombat = 3 };

// The special attack a character runs for a monster attack weapon (none: the plain one).
enum class RtcwCastAttack : uint8_t {
  kNone = 0,
  kZombieFlame = 1,
  kZombieSpirit = 2,
  kZombieMelee = 3,
  kWarriorMelee = 4,
  kWarriorDefense = 5,
  kLoperLeap = 6,
  kLoperZap = 7,
  kStimRocket = 8,
  kStimDual = 9,
  kBlackGuardKick = 10,
  kHelgaMelee = 11,
  kHelgaSpirit = 12,
  kHeinrichMelee = 13,
  kHeinrichRaiseDead = 14,
  kHeinrichSpirits = 15
};

// Behaviour marks a character starts with (the cast's own flags; later marks are the AI's).
inline constexpr uint32_t kRtcwCastCatchesGrenades = 0x1;
inline constexpr uint32_t kRtcwCastFlameProof = 0x2;
inline constexpr uint32_t kRtcwCastRolls = 0x10;  // set when its animations have a roll
inline constexpr uint32_t kRtcwCastFlips = 0x20;
inline constexpr uint32_t kRtcwCastIdleTwo = 0x40;  // stands in the second idle
inline constexpr uint32_t kRtcwCastWalksForward = 0x200;
inline constexpr uint32_t kRtcwCastCorpseSharing = 0x1000;  // friends learn from its corpse
inline constexpr uint32_t kRtcwCastNoReload = 0x8000;
inline constexpr uint32_t kRtcwCastHeadshotProof = 0x400000;
inline constexpr uint32_t kRtcwCastDives = 0x800000;  // set when its animations have a dive
inline constexpr uint32_t kRtcwCastTeslaProof = 0x1000000;

struct RtcwCastRow {
  std::string_view name;
  std::string_view skin;
  std::string_view loop_sound;
  std::array<std::string_view, static_cast<size_t>(RtcwCastSound::kCount)> sounds;
  float crouch_z, stand_z;  // the box's top crouching and standing
  uint32_t flags;
  std::array<RtcwWeapon, 4> weapons;  // ends at the first none
  RtcwCastAttributes attributes;
  RtcwCastTeam team;
  bool large;  // the wide box
  RtcwCastState state;
  std::array<RtcwCastAttack, 3> attacks;  // for monster attacks 1, 2 and 3
};

// A character's row (none and out of range: an empty row).
const RtcwCastRow& rtcw_cast_row(RtcwCastCharacter c);
// The character a class spawns (`ai_soldier` ...), or none.
RtcwCastCharacter rtcw_cast_for_class(std::string_view class_name);
// The class that spawns a character ("" for none).
std::string_view rtcw_cast_class(RtcwCastCharacter c);
// Whether a class's character makes no footstep sounds (the zombie, venom, loper, frogman).
bool rtcw_cast_quiet_feet(RtcwCastCharacter c);
// The box's corners for a character (its top is the standing height).
void rtcw_cast_box(RtcwCastCharacter c, float mins[3], float maxs[3]);

}  // namespace ge::classic
