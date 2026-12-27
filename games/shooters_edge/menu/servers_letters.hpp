// JOIN A GAME OVER THE WHOLE WINDOW in a game's own letters (servers_page.hpp): the page DEMOS is
// (demos_letters.hpp), for servers. How the refresh stands is on the title's line, what is shown
// and hidden on the lines under it, each word a button; then the servers down the window's height
// in the player's columns, with the selected one's players, their scores and pings beside them, or
// under them where the window is narrow; its address and the keys at the foot. A look hands in its
// letters (letter_sheet.hpp), its game's word for a server's mode and its own buttons.
//
// ge:summary JOIN A GAME over the whole window in a game's letters, a server's players beside it
// ge:keywords server-browser servers join-a-game full-screen letters layout players pings filters
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "shooters_edge/menu/letter_sheet.hpp"
#include "shooters_edge/menu/servers_page.hpp"

namespace shooters_edge::menu {

struct ServersSheet {
  LetterKit letters;
  std::string title = "JOIN A GAME";
  // A server's kind of game in the game's words (null: as the answer has it).
  std::function<std::string(const ge::net::ServerInfo&)> mode;
  // Draws a server's map in the box and says so (null or false: there is no picture of it).
  std::function<bool(const ge::net::ServerInfo&, const ge::ui::Rect&)> picture;
  std::vector<ge::browser::LookButton> more;  // the look's own buttons, drawn already
};

// Draws the page over a backdrop the look has drawn.
void draw_servers_letters(ge::ui::DrawList& list, ServersPage& page, ServersSheet sheet, int width,
                          int height);

// The players of a server in lines of at most `n` letters (score, ping, name), the best first; by
// team, each under its sum, where they stand in teams; then who watches.
// `friends`: whose names are lit.
using FriendTest = std::function<bool(std::string_view name)>;
std::vector<SheetLine> server_players(const LetterKit& letters, const ge::net::ServerInfo& info,
                                      size_t n, const FriendTest& friends = {});

}  // namespace shooters_edge::menu
