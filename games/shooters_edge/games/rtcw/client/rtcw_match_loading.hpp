// WHAT A MATCH SHOWS BEFORE IT IS PLAYED, as pieces on the menus' field of 640 by 480: the picture
// of the level that loads, and, while a server is still asked to take the player, the picture for
// a level nobody knows with where the join has come to over it, in the menus' letters:
//
// - `Connecting to <server>`, centred, its foot at 178;
// - the step, centred at 210: `Awaiting challenge...<n>` and `Awaiting connection...<n>` with the
//   requests sent so far, then `Awaiting gamestate...`; the name of a file in its place while one
//   comes down.
//
// While a level loads, the server's message of the day stands on a grey strip near the foot.
//
// ge:summary Return to Castle Wolfenstein's match loading picture and connecting screen, as pieces
// ge:keywords rtcw connecting-screen connecting-to awaiting-challenge awaiting-connection levelshot
// ge:keywords awaiting-gamestate message-of-the-day motd match-loading unknownmap
// ge:keywords rtcw_joining_pieces rtcw_loading_piece
// ge:skill ui net
// ge:test tests/rtcw_match_loading_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "gen3/menu_draw.hpp"
#include "gen3/menu_font.hpp"
#include "shooters_edge/client/join/join_shown.hpp"

namespace shooters_edge::client {

// The picture of a level by its bare name, as the packs name it; of none: the unknown level's.
std::string rtcw_level_shot(std::string_view map);
// `picture` over the whole field.
ge::gen3::MenuPiece rtcw_loading_piece(std::string picture);
// The server's message of the day over it; nothing for an empty one.
void rtcw_greeting_pieces(std::string_view words, const ge::gen3::MenuFonts& fonts,
                          std::vector<ge::gen3::MenuPiece>& out);
// The connecting screen, its picture first.
void rtcw_joining_pieces(const JoinShown& shown, const ge::gen3::MenuFonts& fonts,
                         std::vector<ge::gen3::MenuPiece>& out);

}  // namespace shooters_edge::client
