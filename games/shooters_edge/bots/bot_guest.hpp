// GUEST BOTS OPENED FOR A MATCH (classic remix's `cr_bots`): another game's own bots seated in this
// match's free slots, each played by that game's own mind (bot_module.hpp's `guest`), the seats'
// `guest_game` and `guest_files` set here from the guest game's install.
//
// - **The files** a guest reads are its own game's (its bot folder: characters, weapons, items,
//   chat) over the match's (the map being played, from which its bot map is built), so a map of
//   any game is one it can play. The bot maps it builds are kept in its own game folder.
// - **Refused** (false, with the line the server's console prints): a game with no guest mind in
//   this build, or an install that does not open; the match's own bots play then.
//
// ge:summary Another game's own bots opened as guests on a match's seats from that game's install
// ge:keywords cr_bots guest-bots bot_guest_open guest-files other-install
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_q3_guest_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace shooters_edge::bots {

// Opens the guest bots of the game `game` (a content profile's id, "q3") installed at `basedir`
// on `b`, reading the match's own files `host` beneath the guest's (null: the guest's alone).
// `host` must outlive the seats. An empty `game` clears the guests. False with `said` when the
// guests cannot play; `b` then has none.
bool bot_guest_open(BotSeats& b, std::string_view game, const std::string& basedir,
                    const ge::classic::content::SearchPath* host, std::string& said);

}  // namespace shooters_edge::bots
