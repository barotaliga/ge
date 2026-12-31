// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (the single player characters' starting numbers, sounds and weapons: numbers the game fixes)
//
// Return to Castle Wolfenstein's character rows and their classes (rtcw_cast_table.hpp).
//
// ge:summary Return to Castle Wolfenstein's single player character rows and their spawn classes
// ge:keywords rtcw cast-table ai-character character-defaults
// ge:skill classic shooter
// ge:test tests/rtcw_cast_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"

#include <cstddef>

namespace ge::classic {

namespace {

constexpr size_t kCharacters = static_cast<size_t>(RtcwCastCharacter::kCount);

// name, skin, loop; sounds; crouch and stand heights, marks; weapons; attributes (run, walk,
// crouch, fov, yaw, lead, aim, accuracy, attack, react, fight crouch, idle crouch, aggression,
// tactics, camping, alertness, health, hearing, hearing unseen, inner radius, pain); side, large
// box, starting state; special attacks
constexpr RtcwCastRow kRows[kCharacters] = {
    {},
    // Soldier
    {"Soldier",
     "infantryss/default",
     "",
     {"infantrySightPlayer", "infantryAttackPlayer", "infantryOrders", "infantryDeath",
      "infantrySilentDeath", "infantryFlameDeath", "infantryPain", "infantryStay", "infantryFollow",
      "infantryOrdersDeny", ""},
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {kRtcwWeaponMp40, kRtcwWeaponGrenadeLauncher},
     {220, 90,   80,   90, 200,   0,   0.5f, 0.5f, 0.75f, 0.5f, 0.4f,
      0,   0.5f, 0.8f, 0,  16000, 100, 1,    0.9f, 512,   1},
     RtcwCastTeam::kNazi,
     false,
     RtcwCastState::kRelaxed,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // American
    {"American",
     "american/default",
     "",
     {"americanSightPlayer", "americanAttackPlayer", "americanOrders", "americanDeath",
      "americanSilentDeath", "americanFlameDeath", "americanPain", "americanStay", "americanFollow",
      "americanOrdersDeny", ""},
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {kRtcwWeaponThompson, kRtcwWeaponGrenadePineapple},
     {220, 90,   80,   90, 200,   0,   0.7f, 0.7f, 0.75f, 0.5f, 0.3f,
      0,   0.5f, 0.8f, 0,  16000, 100, 1,    0.9f, 512,   1},
     RtcwCastTeam::kAllies,
     false,
     RtcwCastState::kRelaxed,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Zombie
    {"Zombie",
     "zombie/default",
     "",
     {"zombieSightPlayer", "zombieAttackPlayer", "zombieOrders", "zombieDeath", "zombieSilentDeath",
      "zombieFlameDeath", "zombiePain", "sound/weapons/melee/fstatck.wav",
      "sound/weapons/melee/fstmiss.wav", "zombieOrdersDeny", ""},
     32,
     48,
     kRtcwCastNoReload,
     {kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3},
     {200, 60, 80, 90, 350, 0, 0.7f, 0.7f, 0.75f, 0.1f, 0, 0, 1, 0, 0, 16000, 180, 1, 0.9f, 512, 1},
     RtcwCastTeam::kMonster,
     false,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kZombieFlame, RtcwCastAttack::kZombieSpirit, RtcwCastAttack::kZombieMelee}},
    // WarriorZombie
    {"WarriorZombie",
     "warrior/crypt2",
     "",
     {"warzombieSightPlayer", "warzombieAttackPlayer", "warzombieOrders", "warzombieDeath",
      "warzombieSilentDeath", "warzombieFlameDeath", "warzombiePain",
      "sound/weapons/melee/warz_hit.wav", "sound/weapons/melee/warz_miss.wav",
      "warzombieOrdersDeny", ""},
     10,
     48,
     kRtcwCastNoReload,
     {kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3},
     {250, 60, 80, 90, 350, 0, 0.7f, 0.7f, 0.75f, 0.1f, 0, 0, 1, 0, 0, 16000, 180, 1, 0.9f, 512, 1},
     RtcwCastTeam::kMonster,
     false,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kWarriorMelee, RtcwCastAttack::kNone, RtcwCastAttack::kWarriorDefense}},
    // Venom
    {"Venom",
     "venom/default",
     "",
     {"venomSightPlayer", "venomAttackPlayer", "venomOrders", "venomDeath", "venomSilentDeath",
      "venomFlameDeath", "venomPain", "venomStay", "venomFollow", "venomOrdersDeny", ""},
     32,
     48,
     kRtcwCastFlameProof | kRtcwCastWalksForward | kRtcwCastNoReload,
     {kRtcwWeaponFlamethrower},
     {110, 100,  80,   90, 200,   0,   0.7f, 0.7f, 0.75f, 0.5f, 0.05f,
      0,   0.9f, 0.2f, 0,  16000, 240, 1,    0.9f, 512,   1},
     RtcwCastTeam::kNazi,
     false,
     RtcwCastState::kRelaxed,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Loper
    {"Loper",
     "loper/default",
     "sound/world/electloop.wav",
     {"loperSightPlayer", "loperAttackPlayer", "loperOrders", "loperDeath", "loperSilentDeath",
      "loperFlameDeath", "loperPain", "loperAttack2Start", "loperAttackStart", "loperHit1",
      "loperHit2"},
     32,
     32,
     kRtcwCastNoReload,
     {kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3},
     {220, 70, 220,  90, 200,   0,   0.7f, 0.7f, 0.75f, 0.8f, 0.05f,
      0,   1,  0.1f, 0,  16000, 500, 1,    0.9f, 512,   1},
     RtcwCastTeam::kMonster,
     true,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kNone, RtcwCastAttack::kLoperLeap, RtcwCastAttack::kLoperZap}},
    // Elite Guard
    {"Elite Guard",
     "eliteguard/default",
     "",
     {"eliteGuardSightPlayer", "eliteGuardAttackPlayer", "eliteGuardOrders", "eliteGuardDeath",
      "eliteGuardSilentDeath", "eliteGuardFlameDeath", "eliteGuardPain", "eliteGuardStay",
      "eliteGuardFollow", "eliteGuardOrdersDeny", ""},
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {kRtcwWeaponSilencer},
     {230, 90,   100, 90, 200,   0,   0.5f, 1,    0.9f, 0.3f, 0.4f,
      0,   0.5f, 1,   0,  16000, 120, 1,    0.9f, 512,  1},
     RtcwCastTeam::kNazi,
     false,
     RtcwCastState::kRelaxed,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Stim Soldier
    {"Stim Soldier",
     "stim/default",
     "",
     {"stimSoldierSightPlayer", "stimSoldierAttackPlayer", "stimSoldierOrders", "stimSoldierDeath",
      "stimSoldierSilentDeath", "stimSoldeirFlameDeath", "stimSoldierPain", "stimSoldierStay",
      "stimSoldierFollow", "stimSoldierOrdersDeny", ""},
     48,
     64,
     kRtcwCastNoReload,
     {kRtcwWeaponMonsterAttack2},
     {170, 100,  90,   90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 300, 1,    0.9f, 512,  1},
     RtcwCastTeam::kNazi,
     true,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kNone, RtcwCastAttack::kStimDual, RtcwCastAttack::kNone}},
    // Stim Soldier
    {"Stim Soldier",
     "stim/default",
     "",
     {"stimSoldierSightPlayer", "stimSoldierAttackPlayer", "stimSoldierOrders", "stimSoldierDeath",
      "stimSoldierSilentDeath", "stimSoldierFlameDeath", "stimSoldierPain", "stimSoldierStay",
      "stimSoldierFollow", "stimSoldierOrdersDeny", ""},
     48,
     64,
     kRtcwCastNoReload,
     {kRtcwWeaponMp40, kRtcwWeaponMonsterAttack1},
     {170, 100,  90,   90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 300, 1,    0.9f, 512,  1},
     RtcwCastTeam::kNazi,
     true,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kStimRocket, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Stim Soldier
    {"Stim Soldier",
     "stim/default",
     "",
     {"stimSoldierSightPlayer", "stimSoldierAttackPlayer", "stimSoldierOrders", "stimSoldierDeath",
      "stimSoldierSilentDeath", "stimSoldierFlameDeath", "stimSoldierPain", "stimSoldierStay",
      "stimSoldierFollow", "stimSoldierOrdersDeny", ""},
     48,
     64,
     kRtcwCastNoReload,
     {kRtcwWeaponMp40, kRtcwWeaponTesla},
     {170, 100,  90,   90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 300, 1,    0.9f, 512,  1},
     RtcwCastTeam::kNazi,
     true,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kStimRocket, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Super Soldier
    {"Super Soldier",
     "supersoldier/default",
     "",
     {"superSoldierSightPlayer", "superSoldierAttackPlayer", "superSoldierOrders",
      "superSoldierDeath", "superSoldierSilentDeath", "superSoldierFlameDeath", "superSoldierPain",
      "superSoldierStay", "superSoldierFollow", "superSoldierOrdersDeny", ""},
     48,
     64,
     kRtcwCastFlameProof | kRtcwCastNoReload | kRtcwCastTeslaProof,
     {kRtcwWeaponVenom},
     {170, 100, 90, 90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   1,   0,  0,  16000, 300, 1,    0.9f, 512,  2},
     RtcwCastTeam::kNazi,
     true,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Black Guard
    {"Black Guard",
     "blackguard/default",
     "",
     {"blackGuardSightPlayer", "blackGuardAttackPlayer", "blackGuardOrders", "blackGuardDeath",
      "blackGuardSilentDeath", "blackGuardFlameDeath", "blackGuardPain", "blackGuardStay",
      "blackGuardFollow", "blackGuardOrdersDeny", ""},
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastFlips | kRtcwCastIdleTwo,
     {kRtcwWeaponFg42, kRtcwWeaponFg42scope, kRtcwWeaponGrenadeLauncher, kRtcwWeaponMonsterAttack1},
     {220, 90,   100, 90, 300,   0,   0.5f, 0.8f, 0.9f, 0.3f, 0.4f,
      0,   0.5f, 1,   0,  16000, 120, 1,    0.9f, 512,  1},
     RtcwCastTeam::kNazi,
     false,
     RtcwCastState::kRelaxed,
     {RtcwCastAttack::kBlackGuardKick, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Protosoldier
    {"Protosoldier",
     "protosoldier/default",
     "",
     {"protoSoldierSightPlayer", "protoSoldierAttackPlayer", "protoSoldierOrders",
      "protoSoldierDeath", "protoSoldierSilentDeath", "protoSoldierFlameDeath", "protoSoldierPain",
      "protoSoldierStay", "protoSoldierFollow", "protoSoldierOrdersDeny", ""},
     48,
     64,
     kRtcwCastFlameProof | kRtcwCastWalksForward | kRtcwCastNoReload | kRtcwCastTeslaProof,
     {kRtcwWeaponVenom},
     {170, 100,  90,   90, 230,   0,   0.7f, 1,    0.9f, 0.2f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 300, 1,    0.9f, 512,  2},
     RtcwCastTeam::kNazi,
     true,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Frogman
    {"Frogman",
     "frogman/default",
     "",
     {"frogmanSightPlayer", "frogmanAttackPlayer", "frogmanOrders", "frogmanDeath",
      "frogmanSilentDeath", "frogmanFlameDeath", "frogmanPain", "frogmanStay", "frogmanFollow",
      "frogmanOrdersDeny", ""},
     32,
     48,
     0,
     {},
     {170, 100,  90,   90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 200, 1,    0.9f, 512,  1},
     RtcwCastTeam::kNazi,
     false,
     RtcwCastState::kRelaxed,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Helga
    {"Helga",
     "beast/default",
     "",
     {"helgaAttackPlayer", "helgaAttackPlayer", "helgaOrders", "helgaDeath", "helgaSilentDeath",
      "helgaFlameDeath", "helgaAttackPlayer", "sound/weapons/melee/fstatck.wav", "helgaFollow",
      "helgaOrdersDeny", ""},
     90,
     90,
     kRtcwCastWalksForward | kRtcwCastNoReload,
     {kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack2},
     {140, 90, 80, 90, 200, 0, 0.5f, 0.5f, 0.75f, 0.5f, 0, 0, 1, 0, 0, 16000, 100, 1, 0.9f, 512, 3},
     RtcwCastTeam::kMonster,
     true,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kHelgaMelee, RtcwCastAttack::kHelgaSpirit, RtcwCastAttack::kNone}},
    // Heinrich
    {"Heinrich",
     "heinrich/default",
     "",
     {"heinrichSightPlayer", "heinrichAttackPlayer", "heinrichOrders", "heinrichDeath",
      "heinrichSilentDeath", "heinrichFlameDeath", "heinrichPain", "heinrichStay", "heinrichFollow",
      "heinrichStomp", ""},
     72,
     72,
     kRtcwCastFlameProof | kRtcwCastWalksForward | kRtcwCastNoReload,
     {kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3},
     {170, 100, 90, 90, 130,   0,    0.7f, 1,    0.9f, 0.2f, 0.05f,
      0,   1,   0,  0,  16000, 2000, 1,    0.9f, 512,  5},
     RtcwCastTeam::kNazi,
     true,
     RtcwCastState::kAlert,
     {RtcwCastAttack::kHeinrichMelee, RtcwCastAttack::kHeinrichRaiseDead,
      RtcwCastAttack::kHeinrichSpirits}},
    // Partisan
    {"Partisan",
     "partisan/default",
     "",
     {"partisanSightPlayer", "partisanAttackPlayer", "partisanOrders", "partisanDeath",
      "partisanSilentDeath", "partisanFlameDeath", "partisanPain", "partisanStay", "partisanFollow",
      "partisanOrdersDeny", ""},
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {kRtcwWeaponThompson},
     {220, 90,   80,   90, 300,   0,   0.7f, 0.7f, 0.75f, 0.5f, 0.3f,
      0,   0.5f, 0.8f, 0,  16000, 100, 1,    0.9f, 512,   1},
     RtcwCastTeam::kAllies,
     false,
     RtcwCastState::kRelaxed,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
    // Civilian
    {"Civilian",
     "civilian/default",
     "",
     {"civilianSightPlayer", "civilianAttackPlayer", "civilianOrders", "civilianDeath",
      "civilianSilentDeath", "civilianFlameDeath", "civilianPain", "civilianStay", "civilianFollow",
      "civilianOrdersDeny", ""},
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {},
     {220, 90,   80,   90, 300,   0,   0.7f, 0.7f, 0.75f, 0.5f, 0.3f,
      0,   0.5f, 0.8f, 0,  16000, 100, 1,    0.9f, 512,   1},
     RtcwCastTeam::kNeutral,
     false,
     RtcwCastState::kRelaxed,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone}},
};

struct ClassOf {
  std::string_view name;
  RtcwCastCharacter character;
  bool quiet;  // no footsteps
};

constexpr ClassOf kClasses[] = {
    {"ai_soldier", RtcwCastCharacter::kSoldier, false},
    {"ai_american", RtcwCastCharacter::kAmerican, false},
    {"ai_zombie", RtcwCastCharacter::kZombie, true},
    {"ai_warzombie", RtcwCastCharacter::kWarriorZombie, false},
    {"ai_venom", RtcwCastCharacter::kVenom, true},
    {"ai_loper", RtcwCastCharacter::kLoper, true},
    {"ai_eliteguard", RtcwCastCharacter::kEliteGuard, false},
    {"ai_stimsoldier_dual", RtcwCastCharacter::kStimDual, false},
    {"ai_stimsoldier_rocket", RtcwCastCharacter::kStimRocket, false},
    {"ai_stimsoldier_tesla", RtcwCastCharacter::kStimTesla, false},
    {"ai_supersoldier", RtcwCastCharacter::kSuperSoldier, false},
    {"ai_blackguard", RtcwCastCharacter::kBlackGuard, false},
    {"ai_protosoldier", RtcwCastCharacter::kProtosoldier, false},
    {"ai_frogman", RtcwCastCharacter::kFrogman, true},
    {"ai_boss_helga", RtcwCastCharacter::kHelga, false},
    {"ai_boss_heinrich", RtcwCastCharacter::kHeinrich, false},
    {"ai_partisan", RtcwCastCharacter::kPartisan, false},
    {"ai_civilian", RtcwCastCharacter::kCivilian, false},
};

// The small and the large box's sides and floor (the top is the row's standing height).
constexpr float kSmallHalf = 18;
constexpr float kLargeHalf = 32;
constexpr float kFloor = -24;

}  // namespace

const RtcwCastRow& rtcw_cast_row(RtcwCastCharacter c) {
  const auto i = static_cast<size_t>(c);
  return i < kCharacters ? kRows[i] : kRows[0];
}

RtcwCastCharacter rtcw_cast_for_class(std::string_view class_name) {
  for (const ClassOf& k : kClasses) {
    if (k.name == class_name) return k.character;
  }
  return RtcwCastCharacter::kNone;
}

std::string_view rtcw_cast_class(RtcwCastCharacter c) {
  for (const ClassOf& k : kClasses) {
    if (k.character == c) return k.name;
  }
  return {};
}

bool rtcw_cast_quiet_feet(RtcwCastCharacter c) {
  for (const ClassOf& k : kClasses) {
    if (k.character == c) return k.quiet;
  }
  return false;
}

void rtcw_cast_box(RtcwCastCharacter c, float mins[3], float maxs[3]) {
  const RtcwCastRow& r = rtcw_cast_row(c);
  const float half = r.large ? kLargeHalf : kSmallHalf;
  mins[0] = mins[1] = -half;
  maxs[0] = maxs[1] = half;
  mins[2] = kFloor;
  maxs[2] = r.stand_z;
}

}  // namespace ge::classic
