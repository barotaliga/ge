// WOLFENSTEIN'S PEOPLE LENT TO ANOTHER GAME'S FILM (client/movie/film_guests.hpp,
// `figure wolfenstein:infantryss`): each of them, bones, head, hat, pack and gun, baked into one
// model of whole-body runs, which is how another game's window draws a guest.
//
// - **The runs** are named as every lent figure's (`stand`, `run`, `walk`, `attack`, `deatha` ..)
//   and each is what his own animation script plays there with the gun he holds: a man with a
//   rifle walks otherwise than one with empty hands. What a run is called, how many frames it has
//   and how long it takes is the same whatever he holds, as the film counts them once.
// - **The gun** is named by the model the campaign's people hold (`GuestLook::held`); a match's
//   players hold their own cut of it. He is baked with empty hands for none.
// - **The files** may hold both programs' packs at once, as another game's window opens them.
// - **Left out**: what moves by itself in his own game's picture (the flame, the spinning barrel,
//   a face that acts).
//
// ge:summary Wolfenstein's characters and match players baked for films made in another game
// ge:keywords rtcw film guests lend open_guest lend_rtcw_people rtcw_open_guest
// ge:keywords bake runs cross-game
// ge:skill shooter morph
// ge:test tests/rtcw_film_guests_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/figures/guest_model.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"

namespace shooters_edge::client {

// FilmCast::lend.
void lend_rtcw_people(const ge::classic::content::SearchPath& files,
                      std::vector<FilmFigure>& figures, std::vector<std::vector<FilmClip>>& clips);

// ClientModule::open_guest: `file` is a figure's as lent, or any model of the packs.
bool rtcw_open_guest(const ge::classic::content::SearchPath& files, const GuestLook& look,
                     const std::string& file, ge::classic::content::OpenedModel& out,
                     std::string& error);

// ClientModule::corpse_marks, for a lent figure's file: where one not built like a person bends;
// "" for the others.
std::string_view rtcw_file_marks(std::string_view file);

}  // namespace shooters_edge::client
