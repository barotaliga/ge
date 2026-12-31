// THE BOTS' TABLES: what every game's bot tables share, and the table of the games' own. The
// plugin's bots (kits/shooterbots: the fighter, its mind and its map) are in view by their own
// names in the game's bot files; a game's arsenal builds its weapons with `make_weapon_row`.
//
// THE TABLES' TABLE: one row a game module that keeps tables other games' bots read where its
// maps or its weapons play (the classic remix): its maps' book (people's tricks, routes and item
// rules by map name) and its weapons' fire sounds. One row a module
// (`games/shooters_edge/games/<id>/bots/<id>_tables.cpp`), written from SE_GAMES at configure time
// (`bot_tables.cpp.in`), as the bots' module table is (bot_module.hpp); no server, so the
// standalone bots (bot/) read it too. A game left out of the build takes its rows with it: its
// maps' tricks and its weapons' sounds are known to no other game's bots then.
//
// ge:summary The bots' tables: the plugin's in view, the weapon row, every built game's map book
// ge:keywords bot-table bot_tables tables-table make_weapon_row built_map_book built_fire_sounds
// ge:keywords map-book fire-sounds remix se_games shooters-edge-bots
// ge:skill bots shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "shooterbots/bot_arsenal.hpp"
#include "shooterbots/map_book.hpp"

namespace shooters_edge::bots {

using namespace ge::shooterbots;  // NOLINT(google-build-using-namespace): the plugin's bots, by
                                  // their own names, in the game's bot files

// A weapon's row as the bots aim and score it (every game's arsenal builds its weapons with it).
BotWeapon make_weapon_row(int32_t bit, int number, const char* name, int ammo, float cost,
                          float shot_speed, float aim_dz, float width, float range, float refire_s,
                          bool stream, bool blast, WeaponCurve curve, float worth, float arms = 1);

struct BotTable {
  const char* id;  // the game module's id ("q1")
  // Its maps' book, by map name.
  const MapBook& (*maps)();
  // Its weapons' fire sounds, each the weapon a heard sample is.
  std::span<const BotFireSound> (*fire_sounds)();
};

// Every row this build holds, in SE_GAMES's order.
std::span<const BotTable* const> bot_tables();
// Every built game's maps' book as one: a map's rows from the first game whose book has any.
const MapBook& built_map_book();
// Every built game's fire sounds, in SE_GAMES's order.
std::span<const BotFireSound> built_fire_sounds();

}  // namespace shooters_edge::bots
