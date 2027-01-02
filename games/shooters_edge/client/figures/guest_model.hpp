// A FIGURE OF ONE GAME SHOWN IN ANOTHER'S WINDOW in a look of its own (a film's guests,
// client/movie/film_guests.hpp): the window's list of models names it
//
//   guest/<game>/<skin>,<colours>,<held>/<file>        guest/q1/,4 13,/progs/player.mdl
//
// so the same file in two looks is two models of the list, and its own game's module opens it
// dressed (`ClientModule::open_guest`): the first family's shirt in its player's colours, the
// second's skin by its name, the third's parts joined into one with the weapon in its hand.
//
//   std::string listed = guest_model("q1", {.colours = "4 13"}, "progs/player.mdl");
//   if (names_guest(listed)) ok = open_guest_model(files, listed, model, error);
//   guest_file(listed)  // "progs/player.mdl": what its game's tables know it by
//
// ge:summary Another game's figure listed in a look of its own and opened by its own module
// ge:keywords guest-model guest_model guest_file names_guest open_guest_model open_guest film
// ge:keywords cross-game figure skin colours held world-models machinima
// ge:skill shooter morph movie
// ge:test tests/shooters_edge_film_guests_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"

namespace shooters_edge::client {

struct GuestLook {
  std::string skin{};     // as its game names one; "": its own
  std::string colours{};  // "4 13": a player's first and second
  std::string held{};     // the weapon in its hand, where the figure is made with it
  bool operator==(const GuestLook&) const = default;
};

inline constexpr std::string_view kGuestModels = "guest/";
constexpr bool names_guest(std::string_view name) { return name.starts_with(kGuestModels); }

std::string guest_model(std::string_view game, const GuestLook& look, std::string_view file);
// The name taken apart again; false: no guest's.
bool guest_parts(std::string_view name, std::string& game, GuestLook& look, std::string& file);
// The file behind `name`: a guest's, or `name` itself.
std::string_view guest_file(std::string_view name);
// Whether that file is a player's figure, of any game.
bool player_file(std::string_view file);

// The model `name` names, dressed. False with why.
bool open_guest_model(const ge::classic::content::SearchPath& files, std::string_view name,
                      ge::classic::content::OpenedModel& out, std::string& error);
// For a module's `open_guest`: every skin of palette indices `out` has given its picture in
// `palette` (768 bytes), whatever palette the window's own game draws by; `worn`: the index drawn
// for each.
void paint_guest(ge::classic::content::OpenedModel& out, std::span<const uint8_t> palette,
                 const std::array<uint8_t, 256>& worn);
// The two numbers of a look's `colours`; the second is the first when it names one.
bool guest_colours(const GuestLook& look, int& first, int& second);

}  // namespace shooters_edge::client
