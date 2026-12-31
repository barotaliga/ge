// A SERVER LOOKED AT BEFORE IT IS JOINED (SPACE on JOIN A GAME): its map from the intermission
// camera over the whole window, the game's own scoreboard of the players on it over the picture,
// with their scores and pings as the server last told them, and its name, map, mode and state
// above. It opens at once: the picture is kept on disk by the map, and a server seen before shows
// the scores of its last answer, marked as such, until a new one comes. It stays live: the page
// asks the selected server again and again (`sb_liveupdate`). LEFT and RIGHT look at the server
// before or after, UP and DOWN pick a player, ENTER joins, SPACE goes back to the list.
//
// The window gives what only it has (`ServerPreview`): the pictures of the maps
// (client/content/map_pictures.hpp) and the loaded game's board (client/hud/board_draw.hpp).
// Without the board the players stand in rows of the page's letters.
//
// ge:summary The selected server's map over the window with the game's scoreboard on it, live
// ge:keywords server-preview space map-picture intermission-camera scoreboard join-a-game live
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#pragma once

#include <functional>
#include <string>

#include "net/status.hpp"
#include "shooters_edge/menu/letter_sheet.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"
#include "ui/menu_view.hpp"

namespace shooters_edge::menu {

class ServersPage;

struct ServerPreview {
  // The map's picture, null while there is none (it is asked for each frame, and for the
  // list's selected server too, so it is there when SPACE is pressed).
  std::function<const ge::ui::Image*(const std::string& map)> picture;
  // The small picture beside the list of a map whose packs are not the open ones (a game with two
  // programs), null: the game's look finds its own.
  std::function<const ge::ui::Image*(const std::string& map)> apart;
  // The game's board of the record in the box's middle; false when nobody is on it or the game has
  // no board.
  std::function<bool(ge::ui::DrawList&, const ge::net::Status&, const ge::ui::Rect& box)> board;
};

// The page's preview in a look's letters.
void draw_server_preview(ge::ui::DrawList& list, ServersPage& page, const LetterKit& letters,
                         int width, int height);
// The modern look's letters for it.
LetterKit modern_letters(ge::ui::DrawList& list, const ge::ui::MenuStyle& style, int width,
                         int height);

}  // namespace shooters_edge::menu
