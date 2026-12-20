// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (the single player characters' starting numbers, sounds and weapons: numbers the game fixes)
//
// Return to Castle Wolfenstein's character rows and their classes (rtcw_cast_table.hpp).
//
// ge:summary Return to Castle Wolfenstein's single player character rows and their spawn classes
// ge:keywords rtcw cast-table ai-character character-defaults
// ge:skill classic shooter
// ge:test tests/rtcw_cast_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"

#include <cstddef>

namespace ge::classic {

namespace {

constexpr size_t kCharacters = static_cast<size_t>(RtcwCastCharacter::kCount);

// run, walk, crouch, fov, yaw, lead, aim, accuracy, attack, react, fight crouch, idle crouch,
// aggression, tactics, camping, alertness, health, hearing, hearing unseen, inner radius, pain
constexpr RtcwCastRow kRows[kCharacters] = {
    {},
    // Soldier
    {"Soldier",
     {220, 90,   80,   90, 200,   0,   0.5f, 0.5f, 0.75f, 0.5f, 0.4f,
      0,   0.5f, 0.8f, 0,  16000, 100, 1,    0.9f, 512,   1},
     {"infantrySightPlayer", "infantryAttackPlayer", "infantryOrders", "infantryDeath",
      "infantrySilentDeath", "infantryFlameDeath", "infantryPain", "infantryStay", "infantryFollow",
      "infantryOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "infantryss/default",
     {kRtcwWeaponMp40, kRtcwWeaponGrenadeLauncher},
     false,
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kRelaxed},
    // American
    {"American",
     {220, 90,   80,   90, 200,   0,   0.7f, 0.7f, 0.75f, 0.5f, 0.3f,
      0,   0.5f, 0.8f, 0,  16000, 100, 1,    0.9f, 512,   1},
     {"americanSightPlayer", "americanAttackPlayer", "americanOrders", "americanDeath",
      "americanSilentDeath", "americanFlameDeath", "americanPain", "americanStay", "americanFollow",
      "americanOrdersDeny", ""},
     RtcwCastTeam::kAllies,
     "american/default",
     {kRtcwWeaponThompson, kRtcwWeaponGrenadePineapple},
     false,
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kRelaxed},
    // Zombie
    {"Zombie",
     {200, 60, 80, 90, 350, 0, 0.7f, 0.7f, 0.75f, 0.1f, 0, 0, 1, 0, 0, 16000, 180, 1, 0.9f, 512, 1},
     {"zombieSightPlayer", "zombieAttackPlayer", "zombieOrders", "zombieDeath", "zombieSilentDeath",
      "zombieFlameDeath", "zombiePain", "sound/weapons/melee/fstatck.wav",
      "sound/weapons/melee/fstmiss.wav", "zombieOrdersDeny", ""},
     RtcwCastTeam::kMonster,
     "zombie/default",
     {kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3},
     false,
     32,
     48,
     kRtcwCastNoReload,
     {RtcwCastAttack::kZombieFlame, RtcwCastAttack::kZombieSpirit, RtcwCastAttack::kZombieMelee},
     "",
     RtcwCastState::kAlert},
    // WarriorZombie
    {"WarriorZombie",
     {250, 60, 80, 90, 350, 0, 0.7f, 0.7f, 0.75f, 0.1f, 0, 0, 1, 0, 0, 16000, 180, 1, 0.9f, 512, 1},
     {"warzombieSightPlayer", "warzombieAttackPlayer", "warzombieOrders", "warzombieDeath",
      "warzombieSilentDeath", "warzombieFlameDeath", "warzombiePain",
      "sound/weapons/melee/warz_hit.wav", "sound/weapons/melee/warz_miss.wav",
      "warzombieOrdersDeny", ""},
     RtcwCastTeam::kMonster,
     "warrior/crypt2",
     {kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3},
     false,
     10,
     48,
     kRtcwCastNoReload,
     {RtcwCastAttack::kWarriorMelee, RtcwCastAttack::kNone, RtcwCastAttack::kWarriorDefense},
     "",
     RtcwCastState::kAlert},
    // Venom
    {"Venom",
     {110, 100,  80,   90, 200,   0,   0.7f, 0.7f, 0.75f, 0.5f, 0.05f,
      0,   0.9f, 0.2f, 0,  16000, 240, 1,    0.9f, 512,   1},
     {"venomSightPlayer", "venomAttackPlayer", "venomOrders", "venomDeath", "venomSilentDeath",
      "venomFlameDeath", "venomPain", "venomStay", "venomFollow", "venomOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "venom/default",
     {kRtcwWeaponFlamethrower},
     false,
     32,
     48,
     kRtcwCastFlameProof | kRtcwCastWalksForward | kRtcwCastNoReload,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kRelaxed},
    // Loper
    {"Loper",
     {220, 70, 220,  90, 200,   0,   0.7f, 0.7f, 0.75f, 0.8f, 0.05f,
      0,   1,  0.1f, 0,  16000, 500, 1,    0.9f, 512,   1},
     {"loperSightPlayer", "loperAttackPlayer", "loperOrders", "loperDeath", "loperSilentDeath",
      "loperFlameDeath", "loperPain", "loperAttack2Start", "loperAttackStart", "loperHit1",
      "loperHit2"},
     RtcwCastTeam::kMonster,
     "loper/default",
     {kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3},
     true,
     32,
     32,
     kRtcwCastNoReload,
     {RtcwCastAttack::kNone, RtcwCastAttack::kLoperLeap, RtcwCastAttack::kLoperZap},
     "sound/world/electloop.wav",
     RtcwCastState::kAlert},
    // Elite Guard
    {"Elite Guard",
     {230, 90,   100, 90, 200,   0,   0.5f, 1,    0.9f, 0.3f, 0.4f,
      0,   0.5f, 1,   0,  16000, 120, 1,    0.9f, 512,  1},
     {"eliteGuardSightPlayer", "eliteGuardAttackPlayer", "eliteGuardOrders", "eliteGuardDeath",
      "eliteGuardSilentDeath", "eliteGuardFlameDeath", "eliteGuardPain", "eliteGuardStay",
      "eliteGuardFollow", "eliteGuardOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "eliteguard/default",
     {kRtcwWeaponSilencer},
     false,
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kRelaxed},
    // Stim Soldier
    {"Stim Soldier",
     {170, 100,  90,   90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 300, 1,    0.9f, 512,  1},
     {"stimSoldierSightPlayer", "stimSoldierAttackPlayer", "stimSoldierOrders", "stimSoldierDeath",
      "stimSoldierSilentDeath", "stimSoldeirFlameDeath", "stimSoldierPain", "stimSoldierStay",
      "stimSoldierFollow", "stimSoldierOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "stim/default",
     {kRtcwWeaponMonsterAttack2},
     true,
     48,
     64,
     kRtcwCastNoReload,
     {RtcwCastAttack::kNone, RtcwCastAttack::kStimDual, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kAlert},
    // Stim Soldier
    {"Stim Soldier",
     {170, 100,  90,   90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 300, 1,    0.9f, 512,  1},
     {"stimSoldierSightPlayer", "stimSoldierAttackPlayer", "stimSoldierOrders", "stimSoldierDeath",
      "stimSoldierSilentDeath", "stimSoldierFlameDeath", "stimSoldierPain", "stimSoldierStay",
      "stimSoldierFollow", "stimSoldierOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "stim/default",
     {kRtcwWeaponMp40, kRtcwWeaponMonsterAttack1},
     true,
     48,
     64,
     kRtcwCastNoReload,
     {RtcwCastAttack::kStimRocket, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kAlert},
    // Stim Soldier
    {"Stim Soldier",
     {170, 100,  90,   90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 300, 1,    0.9f, 512,  1},
     {"stimSoldierSightPlayer", "stimSoldierAttackPlayer", "stimSoldierOrders", "stimSoldierDeath",
      "stimSoldierSilentDeath", "stimSoldierFlameDeath", "stimSoldierPain", "stimSoldierStay",
      "stimSoldierFollow", "stimSoldierOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "stim/default",
     {kRtcwWeaponMp40, kRtcwWeaponTesla},
     true,
     48,
     64,
     kRtcwCastNoReload,
     {RtcwCastAttack::kStimRocket, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kAlert},
    // Super Soldier
    {"Super Soldier",
     {170, 100, 90, 90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   1,   0,  0,  16000, 300, 1,    0.9f, 512,  2},
     {"superSoldierSightPlayer", "superSoldierAttackPlayer", "superSoldierOrders",
      "superSoldierDeath", "superSoldierSilentDeath", "superSoldierFlameDeath", "superSoldierPain",
      "superSoldierStay", "superSoldierFollow", "superSoldierOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "supersoldier/default",
     {kRtcwWeaponVenom},
     true,
     48,
     64,
     kRtcwCastFlameProof | kRtcwCastNoReload | kRtcwCastTeslaProof,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kAlert},
    // Black Guard
    {"Black Guard",
     {220, 90,   100, 90, 300,   0,   0.5f, 0.8f, 0.9f, 0.3f, 0.4f,
      0,   0.5f, 1,   0,  16000, 120, 1,    0.9f, 512,  1},
     {"blackGuardSightPlayer", "blackGuardAttackPlayer", "blackGuardOrders", "blackGuardDeath",
      "blackGuardSilentDeath", "blackGuardFlameDeath", "blackGuardPain", "blackGuardStay",
      "blackGuardFollow", "blackGuardOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "blackguard/default",
     {kRtcwWeaponFg42, kRtcwWeaponFg42scope, kRtcwWeaponGrenadeLauncher, kRtcwWeaponMonsterAttack1},
     false,
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastFlips | kRtcwCastIdleTwo,
     {RtcwCastAttack::kBlackGuardKick, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kRelaxed},
    // Protosoldier
    {"Protosoldier",
     {170, 100,  90,   90, 230,   0,   0.7f, 1,    0.9f, 0.2f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 300, 1,    0.9f, 512,  2},
     {"protoSoldierSightPlayer", "protoSoldierAttackPlayer", "protoSoldierOrders",
      "protoSoldierDeath", "protoSoldierSilentDeath", "protoSoldierFlameDeath", "protoSoldierPain",
      "protoSoldierStay", "protoSoldierFollow", "protoSoldierOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "protosoldier/default",
     {kRtcwWeaponVenom},
     true,
     48,
     64,
     kRtcwCastFlameProof | kRtcwCastWalksForward | kRtcwCastNoReload | kRtcwCastTeslaProof,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kAlert},
    // Frogman
    {"Frogman",
     {170, 100,  90,   90, 150,   0,   0.7f, 1,    0.9f, 0.6f, 0.05f,
      0,   0.9f, 0.1f, 0,  16000, 200, 1,    0.9f, 512,  1},
     {"frogmanSightPlayer", "frogmanAttackPlayer", "frogmanOrders", "frogmanDeath",
      "frogmanSilentDeath", "frogmanFlameDeath", "frogmanPain", "frogmanStay", "frogmanFollow",
      "frogmanOrdersDeny", ""},
     RtcwCastTeam::kNazi,
     "frogman/default",
     {},
     false,
     32,
     48,
     0,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kRelaxed},
    // Helga
    {"Helga",
     {140, 90, 80, 90, 200, 0, 0.5f, 0.5f, 0.75f, 0.5f, 0, 0, 1, 0, 0, 16000, 100, 1, 0.9f, 512, 3},
     {"helgaAttackPlayer", "helgaAttackPlayer", "helgaOrders", "helgaDeath", "helgaSilentDeath",
      "helgaFlameDeath", "helgaAttackPlayer", "sound/weapons/melee/fstatck.wav", "helgaFollow",
      "helgaOrdersDeny", ""},
     RtcwCastTeam::kMonster,
     "beast/default",
     {kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack2},
     true,
     90,
     90,
     kRtcwCastWalksForward | kRtcwCastNoReload,
     {RtcwCastAttack::kHelgaMelee, RtcwCastAttack::kHelgaSpirit, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kAlert},
    // Heinrich
    {"Heinrich",
     {170, 100, 90, 90, 130,   0,    0.7f, 1,    0.9f, 0.2f, 0.05f,
      0,   1,   0,  0,  16000, 2000, 1,    0.9f, 512,  5},
     {"heinrichSightPlayer", "heinrichAttackPlayer", "heinrichOrders", "heinrichDeath",
      "heinrichSilentDeath", "heinrichFlameDeath", "heinrichPain", "heinrichStay", "heinrichFollow",
      "heinrichStomp", ""},
     RtcwCastTeam::kNazi,
     "heinrich/default",
     {kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3},
     true,
     72,
     72,
     kRtcwCastFlameProof | kRtcwCastWalksForward | kRtcwCastNoReload,
     {RtcwCastAttack::kHeinrichMelee, RtcwCastAttack::kHeinrichRaiseDead,
      RtcwCastAttack::kHeinrichSpirits},
     "",
     RtcwCastState::kAlert},
    // Partisan
    {"Partisan",
     {220, 90,   80,   90, 300,   0,   0.7f, 0.7f, 0.75f, 0.5f, 0.3f,
      0,   0.5f, 0.8f, 0,  16000, 100, 1,    0.9f, 512,   1},
     {"partisanSightPlayer", "partisanAttackPlayer", "partisanOrders", "partisanDeath",
      "partisanSilentDeath", "partisanFlameDeath", "partisanPain", "partisanStay", "partisanFollow",
      "partisanOrdersDeny", ""},
     RtcwCastTeam::kAllies,
     "partisan/default",
     {kRtcwWeaponThompson},
     false,
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kRelaxed},
    // Civilian
    {"Civilian",
     {220, 90,   80,   90, 300,   0,   0.7f, 0.7f, 0.75f, 0.5f, 0.3f,
      0,   0.5f, 0.8f, 0,  16000, 100, 1,    0.9f, 512,   1},
     {"civilianSightPlayer", "civilianAttackPlayer", "civilianOrders", "civilianDeath",
      "civilianSilentDeath", "civilianFlameDeath", "civilianPain", "civilianStay", "civilianFollow",
      "civilianOrdersDeny", ""},
     RtcwCastTeam::kNeutral,
     "civilian/default",
     {},
     false,
     32,
     48,
     kRtcwCastCatchesGrenades | kRtcwCastIdleTwo,
     {RtcwCastAttack::kNone, RtcwCastAttack::kNone, RtcwCastAttack::kNone},
     "",
     RtcwCastState::kRelaxed},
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
