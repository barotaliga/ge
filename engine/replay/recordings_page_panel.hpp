// The recordings page's panel and its board, for recordings_page_look.cpp alone.
//
// ge:summary What the recordings page's look asks of its panel: the panel drawn, the board filled
// ge:keywords recordings-page demos-page match-panel full-screen-scores
// ge:skill ui replay
// ge:test tests/replay_recordings_page_side_test.cpp
#pragma once

#include <cstddef>
#include <vector>

#include "replay/recordings_page.hpp"
#include "ui/list_page.hpp"

namespace ge::replay {

void draw_recordings_panel(ui::PagePen& pen, RecordingsPage& page, const ui::Rect& box,
                           RecordingsPage::Boxes& boxes);
// The picked one's name, picture and scores into the look. `page` and `setup` outlive it.
// `boxes` takes the names a game's board draws; those of the page's own are its rows, by `players`:
// each row's place in the facts', -1 a team's.
void recordings_board(RecordingsPage& page, const RecordingsSetup& setup, ui::LookPage& look,
                      RecordingsPage::Boxes& boxes, std::vector<int>& players);
void take_names(const std::vector<ui::Rect>& rows, size_t first, const std::vector<int>& players,
                RecordingsPage::Boxes& boxes);

}  // namespace ge::replay
