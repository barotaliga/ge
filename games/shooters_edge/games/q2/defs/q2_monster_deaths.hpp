// QUAKE II'S MONSTERS' DEATHS AS DATA, AS ANY RULES RUN THEM: which death run a kind falls by and
// the cry it dies with, by the killing blow or by chance; the soldier's head shot. Header-only, so
// Quake II's server (q2_monster_pain.cpp, q2_poses.cpp) and Quake's campaign running Quake II's
// monsters (games/q1/server/rules_campaign_q2_deaths.cpp) choose alike. How a death ends (a corpse,
// a blast at once, a crash) is the roster's `End` (q2_monster_kind.hpp); the pieces a body leaves
// are q2_gib_rules.hpp's.
//
// ge:summary Quake II's monsters' death runs and cries by kind, killing blow and chance
// ge:keywords q2 monsters death death-run death-cry death-sound head-shot cr_monsters remix
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_monsters_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <cstdint>
#include <iterator>
#include <string_view>

namespace ge::classic::q2_death {

// A death run (its index into the kind's poses) and its cry (null: one of the kind's `sounds`).
struct DeathRun {
  int run;
  const char* sound = nullptr;
};

struct DeathRule {
  const char* classname;
  const char* sounds[2] = {};
  bool everywhere = false;
  int16_t blow = -1;  // a killing blow this or more: the first run, else the second
  DeathRun runs[3] = {};
};

inline constexpr DeathRule kDeaths[] = {
    {.classname = "monster_infantry",
     .runs = {{0, "infantry/infdeth2.wav"},
              {1, "infantry/infdeth1.wav"},
              {2, "infantry/infdeth2.wav"}}},
    {.classname = "monster_chick", .runs = {{0, "chick/chkdeth1.wav"}, {1, "chick/chkdeth2.wav"}}},
    {.classname = "monster_berserk",
     .sounds = {"berserk/berdeth2.wav"},
     .blow = 50,
     .runs = {{0}, {1}}},
    {.classname = "monster_hover",
     .sounds = {"hover/hovdeth1.wav", "hover/hovdeth2.wav"},
     .runs = {{0}}},
    {.classname = "monster_daedalus",
     .sounds = {"daedalus/daeddeth1.wav", "daedalus/daeddeth2.wav"},
     .runs = {{0}}},
    {.classname = "monster_medic_commander",
     .sounds = {"medic_commander/meddeth.wav"},
     .runs = {{0}}},
    {.classname = "monster_boss2",
     .sounds = {"bosshovr/bhvdeth1.wav"},
     .everywhere = true,
     .runs = {{0}}},
    {.classname = "monster_makron",
     .sounds = {"makron/death.wav"},
     .everywhere = true,
     .runs = {{0}}},
};

// The rule of kind `classname`, or null when it has none (its roster row's cry, any run).
constexpr const DeathRule* rule_of(std::string_view classname) {
  for (const DeathRule& d : kDeaths)
    if (classname == d.classname) return &d;
  return nullptr;
}

// Cry `n` (from 0) of those kind `classname` may die with, each once; null past the last.
constexpr const char* cry(std::string_view classname, int n) {
  for (const DeathRule& d : kDeaths) {
    if (classname != d.classname) continue;
    const char* const all[] = {d.sounds[0], d.sounds[1], d.runs[0].sound, d.runs[1].sound,
                               d.runs[2].sound};
    for (int i = 0; i < static_cast<int>(std::size(all)); i++) {
      bool said = all[i] == nullptr;
      for (int k = 0; k < i && !said; k++)
        said = all[k] != nullptr && std::string_view(all[k]) == all[i];
      if (!said && n-- == 0) return all[i];
    }
  }
  return nullptr;
}

// A death as data: the run (its index into the kind's death runs) and the cry.
struct DeathChoice {
  int run = -1;                 // -1: the kind's poses pick (`fallen_run`)
  const char* sound = nullptr;  // null: the roster row's
  bool everywhere = false;
};

// The death of kind `classname` by a blow of `damage`, or {-1, null} for a kind not listed. `roll`
// draws in [0, 1).
template <class Roll>
DeathChoice choose(std::string_view classname, int damage, Roll&& roll) {
  const DeathRule* d = rule_of(classname);
  if (d == nullptr) return {};
  DeathChoice c;
  c.everywhere = d->everywhere;
  int n = 0;
  while (n < 3 && (n == 0 || d->runs[n].run != 0)) n++;
  int pick = 0;
  if (d->blow >= 0)
    pick = damage >= d->blow ? 0 : 1;
  else if (n > 1)
    pick = static_cast<int>(roll() * n);
  pick = pick < n ? pick : n - 1;
  c.run = d->runs[pick].run;
  c.sound = d->runs[pick].sound;
  if (c.sound == nullptr) {
    const int m = d->sounds[1] != nullptr ? 2 : 1;
    c.sound = d->sounds[m == 1 ? 0 : (roll() < 0.5 ? 0 : 1)];
  }
  return c;
}

// The run, of the `n` its poses have, that kind `classname` (looking like `looks_like`) falls by:
// `chosen` when its death named one, else any at even odds. A soldier's third is its head shot's:
// without one the others are picked among the five left. `pick` gives a whole number in [0, m).
template <class Pick>
int fallen_run(std::string_view classname, std::string_view looks_like, int chosen, int n,
               bool head_shot, Pick&& pick) {
  if (chosen >= 0 && chosen < n) return chosen;
  if (chosen >= 0 || n != 6 || !looks_like.starts_with("monster_soldier")) return pick(n);
  if (head_shot) return 2;
  // The Reckoning's laser guard never takes the first (it has no dying shots).
  if (classname == "monster_soldier_lasergun") {
    constexpr int kLaserDeaths[4] = {1, 3, 4, 5};
    return kLaserDeaths[pick(4)];
  }
  const int run = pick(5);
  return run >= 2 ? run + 1 : run;
}

}  // namespace ge::classic::q2_death
