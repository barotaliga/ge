// QUAKE III ARENA'S WEAPONS' WORDS: what another game's rules need by name to fire these weapons
// (classic remix): the word an arsenal's row names each weapon's fire by, each weapon's sample,
// what a kill by it reads, and the list of every such string, so a rules program compiled into
// the engine carries them after its own (rules/common_q3_arms.cpp) and Quake II's server tells a
// kill in the same words (games/q2/server/q2_arena_arms.cpp).
//
// - **The fire words** (`kQ3ArmFireWords`), the samples (`kQ3ArmFireSounds`) and a kill's words
//   (`q3_arm_words`: "<victim> <words> <killer><tail>") are by the weapon's number (q3_defs.hpp).
// - **The list** (`kQ3ArmStrings`) and an index into it (`q3_arm_string`; -1 none): constant, so
//   a rule names its string at compile time.
//
// ge:summary Quake III Arena's weapons' fire words, samples and obituaries as one list of strings
// ge:keywords q3 q3-arms arm-strings fire-words obituary kill-words samples remix-weapons
// ge:keywords q3_arm_words q3_arm_string cr_items
// ge:skill classic shooter
// ge:test tests/shooters_edge_remix_q1_q3_arms_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "shooters_edge/classic/told_shot.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace ge::classic {

// The word a rules program's arsenal names each weapon's fire by (its `fire` column).
inline constexpr const char* kQ3ArmFireWords[kQ3WeaponCount] = {"",
                                                                "q3_gauntlet",
                                                                "q3_machinegun",
                                                                "q3_shotgun",
                                                                "q3_grenade_launcher",
                                                                "q3_rocket_launcher",
                                                                "q3_lightning",
                                                                "q3_railgun",
                                                                "q3_plasma",
                                                                "q3_bfg",
                                                                "q3_hook"};

// The sample of a shot.
inline constexpr const char* kQ3ArmFireSounds[kQ3WeaponCount] = {"",
                                                                 "weapons/melee/fstatck.wav",
                                                                 "weapons/machinegun/machgf1b.wav",
                                                                 "weapons/shotgun/sshotf1b.wav",
                                                                 "weapons/grenade/grenlf1a.wav",
                                                                 "weapons/rocket/rocklf1a.wav",
                                                                 "weapons/lightning/lg_fire.wav",
                                                                 "weapons/railgun/railgf1a.wav",
                                                                 "weapons/plasma/hyprbf1a.wav",
                                                                 "weapons/bfg/bfg_fire.wav",
                                                                 ""};
inline constexpr const char* kQ3GrenadeBounce = "weapons/grenade/hgrenb1a.wav";
inline constexpr const char* kQ3BlastSound = "weapons/rocket/rocklx1a.wav";
inline constexpr const char* kQ3PlasmaHitSound = "weapons/plasma/plasmx1a.wav";
inline constexpr const char* kQ3NoAmmoSound = "weapons/noammo.wav";
// The missile another game's window draws for the plasma gun's shot: the plasma ball's glow
// material (a name with no kind: classic/shot_glow.hpp).
inline constexpr const char* kQ3PlasmaGlow = "sprites/plasma1";
// The rail's line as a named effect a client draws: Quake III Arena's own (its module's named
// trail, games/q3/client/q3_world_fx.cpp), never another game's rail by its name.
inline constexpr const char* kQ3RailLine = "q3_railtrail";

// Where a shot of `weapon` ended, as the named effect that tells it (classic/told_shot.hpp); null:
// that weapon's shots never end so.
constexpr const char* q3_shot_name(ShotEnd end, int32_t weapon) {
  switch (end) {
    case ShotEnd::wall:
      return weapon == kQ3Machinegun ? "q3_wall2" : weapon == kQ3Shotgun ? "q3_wall3" : nullptr;
    case ShotEnd::flesh:
      return weapon == kQ3Gauntlet       ? "q3_flesh1"
             : weapon == kQ3Machinegun   ? "q3_flesh2"
             : weapon == kQ3Shotgun      ? "q3_flesh3"
             : weapon == kQ3LightningGun ? "q3_flesh6"
             : weapon == kQ3Railgun      ? "q3_flesh7"
                                         : nullptr;
    case ShotEnd::spark:
      return weapon == kQ3PlasmaGun ? "q3_spark8" : nullptr;
    case ShotEnd::burst:
      return weapon == kQ3GrenadeLauncher  ? "q3_burst4"
             : weapon == kQ3RocketLauncher ? "q3_burst5"
             : weapon == kQ3Bfg            ? "q3_burst9"
                                           : nullptr;
    case ShotEnd::none:
      break;
  }
  return nullptr;
}

// What a kill by `weapon` reads; `blast`: by its missile's blast rather than its hit.
struct Q3ArmWords {
  const char* words = nullptr;  // null: the weapon has none of its own
  const char* tail = "";
};
constexpr Q3ArmWords q3_arm_words(int32_t weapon, bool blast) {
  switch (weapon) {
    case kQ3Gauntlet:
      return {"was pummeled by"};
    case kQ3Machinegun:
      return {"was machinegunned by"};
    case kQ3Shotgun:
      return {"was gunned down by"};
    case kQ3GrenadeLauncher:
      return blast ? Q3ArmWords{"was shredded by", "'s shrapnel"} : Q3ArmWords{"ate", "'s grenade"};
    case kQ3RocketLauncher:
      return blast ? Q3ArmWords{"almost dodged", "'s rocket"} : Q3ArmWords{"ate", "'s rocket"};
    case kQ3LightningGun:
      return {"was electrocuted by"};
    case kQ3Railgun:
      return {"was railed by"};
    case kQ3PlasmaGun:
      return {"was melted by", "'s plasmagun"};
    case kQ3Bfg:
      return {"was blasted by", "'s BFG"};
    default:
      return {};
  }
}

namespace q3s {

inline constexpr int kMost = 64;

struct List {
  std::array<const char*, kMost> at{};
  int count = 0;
  constexpr void add(const char* s) {
    for (int i = 0; i < count; i++)
      if (std::string_view(at[static_cast<size_t>(i)]) == s) return;
    at[static_cast<size_t>(count++)] = s;
  }
};

constexpr List build() {
  List l;
  for (int w = 1; w < kQ3WeaponCount; w++) {
    if (kQ3ArmFireSounds[w][0] != 0) l.add(kQ3ArmFireSounds[w]);
    for (const bool blast : {false, true}) {
      const Q3ArmWords words = q3_arm_words(w, blast);
      if (words.words == nullptr) continue;
      l.add(words.words);
      l.add(words.tail);
    }
  }
  for (const char* s :
       {kQ3GrenadeBounce, kQ3BlastSound, kQ3PlasmaHitSound, kQ3NoAmmoSound, kQ3RailLine})
    l.add(s);
  for (const ShotEnd end : {ShotEnd::wall, ShotEnd::flesh, ShotEnd::spark, ShotEnd::burst})
    for (int w = 1; w < kQ3WeaponCount; w++)
      if (const char* name = q3_shot_name(end, w); name != nullptr) l.add(name);
  return l;
}

inline constexpr List kList = build();

}  // namespace q3s

inline constexpr int kQ3ArmStringCount = q3s::kList.count;
inline constexpr auto kQ3ArmStrings = [] {
  std::array<const char*, static_cast<size_t>(kQ3ArmStringCount)> a{};
  for (int i = 0; i < kQ3ArmStringCount; i++)
    a[static_cast<size_t>(i)] = q3s::kList.at[static_cast<size_t>(i)];
  return a;
}();

// The index of `name` in `kQ3ArmStrings`; -1 none.
constexpr int q3_arm_string(std::string_view name) {
  for (int i = 0; i < kQ3ArmStringCount; i++)
    if (name == kQ3ArmStrings[static_cast<size_t>(i)]) return i;
  return -1;
}

}  // namespace ge::classic
