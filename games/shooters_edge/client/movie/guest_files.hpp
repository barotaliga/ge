// OTHER GAMES' FILES THAT CAME WITH A FILM (docs/hub.md § Movies): the hub's page is sent one pack,
// its film's game's files under their own names and each guest's under a folder of its game's
// (`guests/q1/progs/player.mdl`). Here they are laid as a computer with every game has them: each
// guest's files by their own names, the film's game's over them all, for the reel (movie_reel.hpp).
//
//   SearchPath mixed;
//   std::vector<KnownGame> guests;
//   if (!mix_guests(files, "q3", ge::web::guest_prefix, mixed, guests, error)) return fail(error);
//   reel.mixed = &mixed, reel.installed = [&] { return guests; };
//
// ge:summary A film's pack of several games' files laid out as one search path, its own game on top
// ge:keywords guest-files mix_guests guest_prefix film web page mixed-games hub movies search-path
// ge:skill movie net
// ge:test tests/shooters_edge_guest_files_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/remix/remix.hpp"

namespace shooters_edge::client {

// `prefix`: the folder a game's files are under in `page`. `guests`: the games that have some,
// none when the film is of one game (`out` is then `page` as it is). `out` shares the pack's bytes;
// a guest's are copied. False with the reason.
bool mix_guests(const SearchPath& page, std::string_view played,
                std::string (*prefix)(std::string_view game), SearchPath& out,
                std::vector<KnownGame>& guests, std::string& error);

}  // namespace shooters_edge::client
