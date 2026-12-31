// THE FILE COMING, IN THE GAME'S OWN LETTERS: while a game joins a server from the console, a box
// in the middle of the window tells the file, the time left, the bytes come and the rate
// (download_words.hpp), written in the glyphs of the game loaded (Quake's or Quake II's) in the
// game's own text box. The console's last line and its bar stay as they are. In classic mode the
// box is left out: those games told a name and a share, which the console's last line does. A game
// with a connecting screen of its own places the words there instead.
//
//   draw_download_box(overlay, art, remote.coming, classic, w, h);  // after the console
//
// ge:summary The file coming from a joined server, in a box in the loaded game's own letters
// ge:keywords download download-box download-progress joining-screen glyphs text-box coming
// ge:skill ui net
// ge:test tests/shooters_edge_download_box_test.cpp
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "shooters_edge/client/join/join_shown.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// The box's lines, none wider than `columns` glyphs (at least 16): a long file name loses its
// front, its share kept.
std::vector<std::string> download_box_lines(const JoinShown& shown, int columns);

// Draws nothing with no file coming, in classic mode or before the game's glyphs are read.
void draw_download_box(ge::ui::DrawList& list, const menu::ClassicArt& art,
                       const std::optional<JoinShown>& coming, bool classic, int width, int height);

}  // namespace shooters_edge::client
