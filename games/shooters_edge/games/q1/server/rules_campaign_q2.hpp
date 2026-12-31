// QUAKE II'S MONSTERS IN THE CLASSIC CAMPAIGN (classic remix's `cr_monsters q2`): which of the
// Quake II's kinds the campaign runs (all that play a part, games/q2/defs/q2_monster_parts.hpp),
// each with the roster's numbers (games/shooters_edge/games/q2/defs/q2_monster_kinds.hpp) and the
// two sounds its shots and blows make, and the strings they add after the rules' own: per kind its
// model, sight, first pain cry, death, shot, blow and up to two more pain cries (its pain table's,
// games/shooters_edge/games/q2/defs/q2_monster_pain_rules.hpp), then the missiles' models. Internal
// to games/shooters_edge/rules.
//
// ge:summary Quake II's monsters the classic campaign runs: their roster rows and their strings
// ge:keywords campaign cr_monsters remix q2-monsters monster-swap roster strings pain-cries
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>

#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_gib_rules.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_deaths.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_pain_rules.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_parts.hpp"
#endif

namespace shooters_edge::server::rules::campaign {

#if !SE_BUILT_Q2
// Quake II is not in this build (SE_GAMES): the campaign runs none of its monsters and stores
// none of their strings.
inline constexpr int kSqStringCount = 0;
#else

namespace gc = ge::classic;

struct SqRun {
  const char* classname;
  const char* shot;  // a ranged attack's sound
  const char* blow;  // a melee attack's sound
};

inline constexpr SqRun kSqRuns[] = {
    {"monster_soldier_light", "soldier/solatck2.wav", "soldier/solatck2.wav"},
    {"monster_soldier", "soldier/solatck1.wav", "soldier/solatck1.wav"},
    {"monster_soldier_ss", "soldier/solatck3.wav", "soldier/solatck3.wav"},
    {"monster_infantry", "infantry/infatck1.wav", "infantry/melee2.wav"},
    {"monster_gunner", "gunner/gunatck2.wav", "gunner/gunatck3.wav"},
    {"monster_berserk", "berserk/attack.wav", "berserk/attack.wav"},
    {"monster_gladiator", "gladiator/railgun.wav", "gladiator/melee1.wav"},
    {"monster_flyer", "flyer/flyatck3.wav", "flyer/flyatck1.wav"},
    {"monster_parasite", "parasite/paratck3.wav", "parasite/paratck1.wav"},
    {"monster_mutant", "mutant/mutatck1.wav", "mutant/mutatck2.wav"},
    {"monster_chick", "chick/chkatck2.wav", "chick/chkatck3.wav"},
    {"monster_tank", "tank/tnkatck3.wav", "tank/tnkatck1.wav"},
    {"monster_flipper", "flipper/flpatck1.wav", "flipper/flpatck1.wav"},
    {"monster_floater", "floater/fltatck1.wav", "floater/fltatck2.wav"},
    {"monster_medic", "medic/medatck1.wav", "medic/medatck1.wav"},
    {"monster_brain", "brain/brnatck1.wav", "brain/melee1.wav"},
    {"monster_hover", "hover/hovatck1.wav", "hover/hovatck1.wav"},
    {"monster_tank_commander", "tank/tnkatck3.wav", "tank/tnkatck1.wav"},
};
inline constexpr int kSqRunCount = static_cast<int>(std::size(kSqRuns));

// The words each kind adds, in order, then the shared ones once.
enum SqWord : uint8_t {
  kSqModel,
  kSqSight,
  kSqPain,   // its first pain cry; kSqCry1 and kSqCry2 the others (the first again when none)
  kSqDeath,  // its first death cry; kSqDeath2 the other (the first again when none)
  kSqDeath2,
  kSqShot,
  kSqBlow,
  kSqCry1,
  kSqCry2,
  kSqWords
};
inline constexpr const char* kSqShared[] = {
    "models/objects/laser/tris.md2",  "models/objects/grenade/tris.md2",
    "models/objects/rocket/tris.md2", gc::q2_gibs::kPieceModels[0],
    gc::q2_gibs::kPieceModels[1],     gc::q2_gibs::kPieceModels[2],
    gc::q2_gibs::kPieceModels[3],     gc::q2_gibs::kPieceModels[4],
    gc::q2_gibs::kPieceModels[5],     gc::q2_gibs::kTornApart};
// The pieces a body leaves from `kSqPieces` on, in q2_gibs' order (the skull, a player's alone,
// left out).
enum SqSharedWord : uint8_t { kSqLaser, kSqGrenade, kSqRocket, kSqPieces, kSqTorn = 9 };
static_assert(kSqTorn == kSqPieces + int{gc::q2_gibs::kSkull} &&
              std::size(kSqShared) == static_cast<size_t>(kSqTorn) + 1);
inline constexpr int kSqStringCount =
    kSqRunCount * kSqWords + static_cast<int>(std::size(kSqShared));

// The roster's row of a class name; -1 none.
constexpr int sq_roster_of(std::string_view classname) {
  for (size_t i = 0; i < std::size(gc::roster::kKinds); i++)
    if (classname == gc::roster::kKinds[i].classname) return static_cast<int>(i);
  return -1;
}

// A kind's pain cry number `n` (0, 1, 2): its own, else its first, else its roster row's pain.
constexpr const char* sq_cry(const SqRun& r, const gc::roster::Kind& k, int n) {
  for (const int tried : {n, 0})
    if (const char* c = gc::q2_pain::cry(r.classname, tried); c != nullptr) return c;
  return k.pain;
}

// A kind's death cry number `n` (0, 1): its own, else its first, else its roster row's.
constexpr const char* sq_last_cry(const SqRun& r, const gc::roster::Kind& k, int n) {
  for (const int tried : {n, 0})
    if (const char* c = gc::q2_death::cry(r.classname, tried); c != nullptr) return c;
  return k.death;
}

// Kind `run`'s words, laid out in SqWord's order. Taken all at once where every kind's are read: a
// word costs several searches by name, and a compiler counts the steps of a constant.
constexpr std::array<const char*, kSqWords> sq_words(int run) {
  const SqRun& r = kSqRuns[run];
  const gc::roster::Kind& k = gc::roster::kKinds[sq_roster_of(r.classname)];
  return {k.model, k.sight, sq_cry(r, k, 0), sq_last_cry(r, k, 0), sq_last_cry(r, k, 1),
          r.shot,  r.blow,  sq_cry(r, k, 1), sq_cry(r, k, 2)};
}

// Its word `w`; its blow for a word it has not.
constexpr const char* sq_word(int run, int w) {
  return w >= 0 && w < kSqWords ? sq_words(run)[w] : kSqRuns[run].blow;
}

constexpr bool sq_runs_agree() {
  if (std::size(gc::kQ2MonsterParts) != std::size(kSqRuns)) return false;
  for (int i = 0; i < kSqRunCount; i++) {
    if (gc::part_of(gc::kQ2MonsterParts, kSqRuns[i].classname) == gc::MonsterPart::none)
      return false;
    if (sq_roster_of(kSqRuns[i].classname) < 0) return false;
    if (gc::q2_pain::rule_of(kSqRuns[i].classname) == nullptr) return false;  // its pains as data
    if (gc::q2_pain::cry(kSqRuns[i].classname, 3) != nullptr) return false;   // at most 3 cries
    if (gc::q2_death::cry(kSqRuns[i].classname, 2) != nullptr) return false;  // at most 2 deaths'
    for (const char* word : sq_words(i))
      if (word == nullptr) return false;
  }
  return true;
}
static_assert(sq_runs_agree(),
              "each kind the campaign runs plays a part, is in the roster and has its pains");
#endif  // SE_BUILT_Q2

}  // namespace shooters_edge::server::rules::campaign
