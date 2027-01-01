// EVERY GAME'S PEOPLE IN ONE FILM (docs/movies.md § Guests from other games): the casts of the
// other games whose files are on this computer, put after the played game's own. A film names one
// by its game and its name:
//
//   actor ranger figure quake:player colours 4 13 holds rocketlauncher at door
//   actor grunt  figure quake2:player skin male/grunt holds railgun at gate
//   effect quake2:bolt from gate to door
//
// or by the name alone where no game before it has one (`chthon`, `tank`). What it holds is its
// own game's first.
//
// - **A guest is an entity of its model's own file**, its frame the film's, in any game's window:
//   the shared figures draw it with its face, its limp body and its light as at home.
// - **What it fires flies as its own missile** and lands as the window's game shows such a thing
//   (`guest_effect`): an explosion of the map's game, its sparks, its arrival.
//
// ge:summary Other games' casts added to a film's: quake:player, quake2:tank and what they fire
// ge:keywords film-guests add_guest_cast film_word guest_effect cross-game cast quake:player
// ge:keywords machinima trailer heroes remix figures
// ge:skill shooter movie
// ge:test tests/shooters_edge_film_guests_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/client/movie/movie_set.hpp"

namespace shooters_edge::client {

// How a film calls the game with this id ("q2": "quake2"); the id itself for one with no word.
std::string_view film_word(std::string_view id);

// Whether `module` has a cast another game's film can use: none when its figures are no single
// models and it has not said how they leave home (`FilmCast::lend`).
bool lends_cast(const ClientModule* module);

// `module`'s cast after those in `out`, read through `files` (every game's, the played one's
// first). False when it lends nobody.
bool add_guest_cast(const ClientModule& module, const SearchPath& files, ReadCast& out);

// What the window's own cast (`cast`'s first) has for `what`, an effect of a guest's; null: the
// shared effects draw it as it is.
const FilmEffect* guest_effect(const FilmCast& cast, const DemoEffect& what);

}  // namespace shooters_edge::client
