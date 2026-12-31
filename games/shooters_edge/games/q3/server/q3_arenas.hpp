// QUAKE III ARENA'S ARENAS: the single-player ladder's levels as the packs describe them
// (`scripts/arenas.txt`, or the list `g_arenasFile` names, then every `scripts/*.arena`), each a
// map with its long name, its limits, the bots that play it and whether it is special (the
// training level, the final). What the rules make of the arena a single-player map plays:
//
// - **its limits**: the frags and the minutes it names, 0 for one it does not; an arena that
//   names neither plays to 10 frags. They are asked of the server as its settings are set, so the
//   console shows them;
// - **its bots**: each bot it names, in its order, joins at the ladder's skill (`g_spSkill`, held
//   to 1..5 and set back when outside), the first 2 seconds into the level and every next one 1.5
//   seconds after the one before; the training level holds them back 10 seconds more. A restart
//   of the level keeps the bots it has and seats none.
//
// ge:summary Quake III Arena's single-player arenas: the list read, a map's limits and its bots
// ge:keywords q3 arenas arenas-txt g_arenasfile single-player ladder spmap fraglimit timelimit
// ge:keywords training g_spskill q3_arenas q3_arena_of q3_arena_limits q3_arena_bots
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_single_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q3/server/q3_bot_roster.hpp"

namespace shooters_edge::server {

struct Q3Arena {
  std::string map, longname, fraglimit, timelimit, bots, special, type;
};

// Every arena the files describe: `arenas_file`'s list (empty: `scripts/arenas.txt`), then each
// `scripts/*.arena` that `list` names (none when `list` is empty).
std::vector<Q3Arena> q3_arenas(const Q3FileRead& read, const Q3FileList& list,
                               std::string_view arenas_file);

// The first arena on `map` (any letters' size), or null.
const Q3Arena* q3_arena_of(const std::vector<Q3Arena>& arenas, std::string_view map);

// What the server's console says as a level starts and the bots' and arenas' lists are read: a
// main list the files lack (in red), then how many bots, then how many arenas were read.
std::vector<std::string> q3_lists_said(const Q3FileRead& read, const Q3FileList& list,
                                       std::string_view bots_file, std::string_view arenas_file);

// The settings the arena's limits set, each as the server's console types it (`fraglimit 15`).
std::vector<std::string> q3_arena_limits(const Q3Arena& arena);

// The ladder's skill as the arena's bots play it: `sp_skill` held to 1..5.
float q3_ladder_skill(float sp_skill);

// One of an arena's bots: the words after `addbot`, its delay last (it connects as the level
// starts, so every game knows its figure, and enters the world `join_ms` into the level).
struct Q3ArenaBot {
  std::string words;
  int32_t join_ms = 0;
};
std::vector<Q3ArenaBot> q3_arena_bots(const Q3Arena& arena, float skill);

}  // namespace shooters_edge::server
