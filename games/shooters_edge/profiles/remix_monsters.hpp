// CLASSIC REMIX'S MONSTERS (`cr_monsters`, docs/goals/M18u.md): a campaign monster of any game
// made the chosen game's that plays its part. Which part each plays is its own game's table
// (`<id>/defs/<id>_monster_parts.hpp`, the parts in classic/monster_parts.hpp); this file only
// puts the tables side by side. A map's monsters are made the chosen game's whole: the played
// game's rules spawn the chosen game's monster with its own attacks, speed, model and sounds.
//
// - **By part** (`monster_as`): the chosen game's first monster with the part, else with the
//   wider one; a monster that plays none, or a part nobody there plays, is kept as it is.
// - **Return to Castle Wolfenstein's** are its module's rows (classic/lent_monsters.hpp), named by
//   its own words for them; the rules of Quake and Quake II run whatever its module lends
//   (server/game_module.hpp's `lent_monsters`). It has no swimmer: the map's own stay. Its own
//   campaign keeps its people as the map has them and dresses them itself (`sv_monsters`), so no
//   map's text is changed for it (`renames_monsters`).
// - **As hard as the one replaced** (`monster_might`, classic/monster_might.hpp): a monster of
//   another game in one's place has that one's health and its hits are worth that one's damage a
//   second, as much of it as reaches a player (monster_lands.hpp; `cr_monsters_match`); without the
//   setting it keeps its own numbers.
// - **Bosses** (each game's end-of-episode fights, which a map's own triggers drive) play none:
//   they stay the map's own.
//
// ge:summary Classic remix's monsters: every game's table of parts side by side, and the pairing
// ge:keywords remix classic-remix cr_monsters monster-swap monster_as monster-parts campaign
// ge:keywords rtcw lent-monsters renames_monsters monster-casts
// ge:keywords remix_monsters runs-monsters single-player
// ge:skill shooter
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include <array>
#include <iterator>
#include <span>
#include <string_view>

#include "shooters_edge/classic/monster_might.hpp"
#include "shooters_edge/classic/monster_parts.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_monster_might.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_mind.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_parts.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_monster_might.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_parts.hpp"
#endif

namespace shooters_edge::profiles {

// Return to Castle Wolfenstein's people by the names its module lends them under.
inline constexpr ge::classic::PlaysPart kRtcwMonsterParts[] = {
    {"ai_soldier", ge::classic::MonsterPart::rifleman},
    {"ai_officer", ge::classic::MonsterPart::hound},
    {"ai_officer", ge::classic::MonsterPart::medic},
    {"ai_eliteguard", ge::classic::MonsterPart::trooper},
    {"ai_warzombie", ge::classic::MonsterPart::blades},
    {"ai_warzombie", ge::classic::MonsterPart::brain},
    {"ai_venom", ge::classic::MonsterPart::brute},
    {"ai_blackguard", ge::classic::MonsterPart::champion},
    {"ai_sniper", ge::classic::MonsterPart::flyer},
    {"ai_zombie", ge::classic::MonsterPart::ghoul},
    {"ai_loper", ge::classic::MonsterPart::leaper},
    {"ai_loper", ge::classic::MonsterPart::odd},
    {"ai_protosoldier", ge::classic::MonsterPart::homing},
    {"ai_supersoldier", ge::classic::MonsterPart::giant},
};

// A game's cast, by content profile id. `runs_others`: its rules run the monsters of every other
// game marked so whole, by their own game's numbers, models and sounds; a lent game's
// (`runs_others` false) are asked of its module instead.
struct MonsterCast {
  std::string_view game;
  std::span<const ge::classic::PlaysPart> rows;
  bool runs_others = false;
};
inline constexpr MonsterCast kMonsterCasts[] = {
#if SE_BUILT_Q1
    {"q1", ge::classic::kQ1MonsterParts, true},
#endif
#if SE_BUILT_Q2
    {"q2", ge::classic::kQ2MonsterParts, true},
#endif
    {"rtcw", kRtcwMonsterParts, false},
};

// The class name Quake's and Quake II's rules spawn a lent monster by: its `lent` key names the
// game and the monster ("rtcw/ai_soldier"), its `was` the one of the played game's it stands for.
inline constexpr std::string_view kLentMonster = "monster_lent";

// `game`'s cast; null: it has no monsters of its own to lend, or to play another's in place of
// (Quake III Arena).
constexpr const MonsterCast* monster_cast(std::string_view game) {
  for (const MonsterCast& c : kMonsterCasts)
    if (c.game == game) return &c;
  return nullptr;
}
constexpr bool lends_monsters(std::string_view game) { return monster_cast(game) != nullptr; }

// Whether `game`'s maps have their monsters renamed for a remix.
constexpr bool renames_monsters(std::string_view game) { return game != "rtcw"; }

// Whether `classname` flies: what stands for it needs a floor under the place it hung in.
constexpr bool flies(std::string_view classname) {
  return classname == "monster_wizard" || classname == "monster_flyer" ||
         classname == "monster_hover" || classname == "monster_floater";
}

// Whether `classname` plays a part in any game.
constexpr bool is_matched_monster(std::string_view classname) {
  for (const MonsterCast& c : kMonsterCasts)
    if (part_of(c.rows, classname) != ge::classic::MonsterPart::none) return true;
  return false;
}

// Whether the map uses this one as scenery, which game `played`'s own rules show: Quake's zombie
// hung on a wall. It stays as it is, whoever's monsters are played with.
constexpr bool stays_put([[maybe_unused]] std::string_view played,
                         [[maybe_unused]] std::string_view classname,
                         [[maybe_unused]] int spawnflags) {
#if SE_BUILT_Q1
  return played == "q1" && server::q1_mind::hangs(classname, spawnflags);
#else
  return false;
#endif
}

// The monster `classname` (any game's) as game `game`'s: who plays its part there, else
// `classname` (its own, one that plays no part, or a part nobody plays there).
constexpr std::string_view monster_as(std::string_view classname, std::string_view game) {
  const MonsterCast* to = monster_cast(game);
  if (to == nullptr) return classname;
  for (const MonsterCast& c : kMonsterCasts) {
    if (&c == to) continue;
    const std::string_view who = who_plays(to->rows, part_of(c.rows, classname));
    if (!who.empty()) return who;
  }
  return classname;
}

// Whether `played`'s rules run the monster `classname`: one of its own, or one of another game's
// it runs whole. A lent one is asked of its module instead.
constexpr bool runs_monster(std::string_view played, std::string_view classname) {
  const MonsterCast* mine = monster_cast(played);
  if (mine == nullptr || !mine->runs_others) return false;
  for (const MonsterCast& c : kMonsterCasts)
    if (c.runs_others && part_of(c.rows, classname) != ge::classic::MonsterPart::none) return true;
  return false;
}

// How hard the monster `classname` of Quake's or Quake II's is (their class names never meet); no
// health: it is neither's.
constexpr ge::classic::MonsterMight monster_might([[maybe_unused]] std::string_view classname) {
#if SE_BUILT_Q1
  if (const ge::classic::MonsterMight* m = ge::classic::q1_might(classname)) return *m;
#endif
#if SE_BUILT_Q2
  return ge::classic::q2_might(classname);
#else
  return {};
#endif
}

}  // namespace shooters_edge::profiles
