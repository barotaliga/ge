// QUAKE III ARENA'S ARENAS: what the packs say about each map a match is played on, read from
// their arena lists (`scripts/arenas.txt` and every `scripts/*.arena`): the map, the name the
// player reads, the bots that wait there, the score a single-player match is played to, and the
// games the map was made for. The menus read it: GAME SERVER offers a game type the maps made
// for it, and CHOOSE LEVEL walks the single-player arenas in their order.
//
// A list is blocks in braces, each a run of `key value` pairs, a value in quotes when it holds
// spaces; `//` starts a remark. A later list's block for a map already listed is left out.
//
// ge:summary Quake III Arena's arena lists read from the packs: map, name, bots, games made for
// ge:keywords q3-menu arenas arena-list scripts map longname bots fraglimit game-type made-for
// ge:keywords single-player tiers read_q3_arenas q3_arena_plays g_arenasfile
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_arenas_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "vfs/search.hpp"

namespace shooters_edge::menu {

struct Q3Arena {
  std::string map;       // the map's name in maps/, small letters
  std::string longname;  // the name the player reads ("" none given)
  std::string bots;      // the bots that wait there, words apart
  std::string made_for;  // the games it was made for, words apart ("" none said)
  int fraglimit = 0;     // the score its single-player match is played to; 0: not said
  bool special = false;  // a single-player arena outside the tiers (training, the final)
  std::string kind;      // which one, when special ("training", "final")
};

// The blocks of one list's text, in order; a block with no map is left out.
std::vector<Q3Arena> parse_q3_arenas(std::string_view text);
// Every arena the files list: the main list first (`main_list`, the server's `g_arenasFile`;
// "" scripts/arenas.txt), then each arena file in name order.
std::vector<Q3Arena> read_q3_arenas(const ge::vfs::SearchPath& files,
                                    std::string_view main_list = {});

// Whether `arena` was made for the game of that number (0 free for all, 1 tournament, 2 single
// player, 3 team deathmatch, 4 capture the flag). An arena that names no game is a free for all.
bool q3_arena_plays(const Q3Arena& arena, int game_type);

}  // namespace shooters_edge::menu
