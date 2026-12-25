// CLASSIC REMIX'S MONSTERS (`cr_monsters`, docs/goals/M18u.md): each campaign monster of the
// classic game paired with Quake II's that plays its part, by role first (a rifleman beside a
// guard, a leaper beside a leaper, a swimmer beside a swimmer) and then by strength. A map's
// monsters are made the chosen game's by this table, whole: the played game's rules spawn the
// chosen game's monster with its own health, attacks, model and sounds where those rules can run
// it (`kRunsMonsters`), else the played game's partner.
//
// - **By role** (`monster_as`): the first row whose other column names a monster gives the chosen
//   game's; a monster no row knows is kept as it is.
// - **Many to one**: Quake II has three guards and Quake one rifleman; the extra rows
//   follow the first, so going back the first row's monster is taken.
// - **Return to Castle Wolfenstein's** are its module's rows (classic/lent_monsters.hpp), named by
//   its own words for them; the rules of Quake and Quake II run whatever its module lends
//   (server/game_module.hpp's `lent_monsters`). It has no swimmer: the map's own stay. Its own
//   campaign keeps its people as the map has them and dresses them itself (`sv_monsters`), so no
//   map's text is changed for it (`renames_monsters`).
// - **Bosses** (each game's end-of-episode fights, which a map's own triggers drive) are not rows:
//   they stay the map's own.
//
// ge:summary Classic remix's monsters: three games' paired by role
// ge:keywords remix classic-remix cr_monsters monster-swap monster_as monster-match campaign
// ge:keywords rtcw lent-monsters renames_monsters
// ge:keywords remix_monsters runs-monsters single-player
// ge:skill shooter
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace shooters_edge::profiles {

// The games the table's columns are, by content profile id.
inline constexpr std::array<std::string_view, 3> kMonsterGames = {"q1", "q2", "rtcw"};

struct MonsterMatch {
  std::string_view classic;
  std::string_view q2;
  std::string_view rtcw;  // empty: it has none that plays the part
  std::string_view what;  // the part both play, for the lab and the docs
};

inline constexpr MonsterMatch kMonsterMatches[] = {
    {"monster_army", "monster_soldier", "ai_soldier", "rifleman and guard (shotgun)"},
    {"monster_dog", "monster_soldier_light", "ai_officer", "the weakest: hound and light guard"},
    {"monster_enforcer", "monster_infantry", "ai_eliteguard", "trooper and enforcer (rapid fire)"},
    {"monster_knight", "monster_berserk", "ai_warzombie", "swordsman and berserker (blades)"},
    {"monster_ogre", "monster_gunner", "ai_venom", "brute and gunner (grenades)"},
    {"monster_ogre_marksman", "monster_gunner", "ai_venom", "the brute's marksman"},
    {"monster_hell_knight", "monster_gladiator", "ai_blackguard", "death knight and gladiator"},
    {"monster_wizard", "monster_flyer", "ai_sniper", "flyers"},
    {"monster_zombie", "monster_parasite", "ai_zombie", "the slow ones that wear you down"},
    {"monster_demon1", "monster_mutant", "ai_loper", "leapers with claws"},
    {"monster_shalrath", "monster_chick", "ai_protosoldier", "homing and rocket throwers"},
    {"monster_shambler", "monster_tank", "ai_supersoldier", "the heaviest walkers"},
    {"monster_fish", "monster_flipper", "", "swimmers"},
    {"monster_tarbaby", "monster_floater", "ai_loper", "the odd ones"},
    {"monster_enforcer", "monster_soldier_ss", "ai_eliteguard", "heavy guard (machinegun)"},
    {"monster_hell_knight", "monster_medic", "ai_officer", "medic"},
    {"monster_shalrath", "monster_brain", "ai_warzombie", "brains"},
    {"monster_wizard", "monster_hover", "ai_sniper", "hover"},
    {"monster_shambler", "monster_tank_commander", "ai_supersoldier", "tank commander"},
};

// The other game's monsters each game's rules can run whole, by the played game's profile id: the
// classic campaign runs Quake II's monsters of the table (rules/campaign_q2_kinds.cpp), the
// Quake II's rules Quake's (rows of games/shooters_edge/q2/defs/q2_monster_kinds.hpp), each by its
// own game's numbers, models and sounds.
inline constexpr std::string_view kQ1RunsQ2[] = {
    "monster_soldier_light", "monster_soldier",       "monster_soldier_ss", "monster_infantry",
    "monster_gunner",        "monster_berserk",       "monster_gladiator",  "monster_flyer",
    "monster_parasite",      "monster_mutant",        "monster_chick",      "monster_tank",
    "monster_flipper",       "monster_floater",       "monster_medic",      "monster_brain",
    "monster_hover",         "monster_tank_commander"};
inline constexpr std::string_view kQ2RunsQ1[] = {
    "monster_army",   "monster_dog",           "monster_enforcer",    "monster_knight",
    "monster_ogre",   "monster_ogre_marksman", "monster_hell_knight", "monster_wizard",
    "monster_zombie", "monster_demon1",        "monster_shalrath",    "monster_shambler",
    "monster_fish",   "monster_tarbaby"};
struct RunsMonsters {
  std::string_view played;
  std::span<const std::string_view> classnames;
};
inline constexpr RunsMonsters kRunsMonsters[] = {
    {"q1", kQ1RunsQ2},
    {"q2", kQ2RunsQ1},
};

// The class name Quake's and Quake II's rules spawn a lent monster by: its `lent` key names the
// game and the monster ("rtcw/ai_soldier"), its `was` the one of the played game's it stands for.
inline constexpr std::string_view kLentMonster = "monster_lent";

namespace remix_monsters_detail {
constexpr int column(std::string_view game) {
  for (size_t i = 0; i < kMonsterGames.size(); i++)
    if (kMonsterGames[i] == game) return static_cast<int>(i);
  return -1;
}
}  // namespace remix_monsters_detail

// Whether `game` has monsters of its own to lend, or to play another's in place of: Quake III
// Arena has none.
constexpr bool lends_monsters(std::string_view game) {
  return remix_monsters_detail::column(game) >= 0;
}

// Whether `game`'s maps have their monsters renamed for a remix.
constexpr bool renames_monsters(std::string_view game) { return game != "rtcw"; }

// Whether `classname` flies: what stands for it needs a floor under the place it hung in.
constexpr bool flies(std::string_view classname) {
  return classname == "monster_wizard" || classname == "monster_flyer" ||
         classname == "monster_hover" || classname == "monster_floater";
}

// Whether `classname` is a monster of the table (any game's).
constexpr bool is_matched_monster(std::string_view classname) {
  for (const MonsterMatch& m : kMonsterMatches)
    if (m.classic == classname || m.q2 == classname || (!m.rtcw.empty() && m.rtcw == classname))
      return true;
  return false;
}

// The monster `classname` (any game's) as game `game`'s: that game's by the first row whose
// other column names it, else `classname` (also where that game has none for the part).
constexpr std::string_view monster_as(std::string_view classname, std::string_view game) {
  const int to = remix_monsters_detail::column(game);
  if (to < 0) return classname;
  for (const MonsterMatch& m : kMonsterMatches) {
    const std::string_view cols[] = {m.classic, m.q2, m.rtcw};
    for (int c = 0; c < static_cast<int>(kMonsterGames.size()); c++)
      if (c != to && cols[c] == classname) return cols[to].empty() ? classname : cols[to];
  }
  return classname;
}

// Whether `played`'s rules run the monster `classname`: one of its own (its column), or one of
// the other game's it has learnt (`kRunsMonsters`). A lent one is asked of its module instead.
constexpr bool runs_monster(std::string_view played, std::string_view classname) {
  const int mine = remix_monsters_detail::column(played);
  for (const MonsterMatch& m : kMonsterMatches)
    if ((mine == 0 && m.classic == classname) || (mine == 1 && m.q2 == classname)) return true;
  for (const RunsMonsters& r : kRunsMonsters)
    if (r.played == played)
      for (const std::string_view c : r.classnames)
        if (c == classname) return true;
  return false;
}

}  // namespace shooters_edge::profiles
