// THE PANEL BESIDE THE PICTURE on the Watch, Demo, Play and Join pages (docs/hub.md § The panel
// beside the picture): two tabs, the scores and the match's log.
//
// THE LOG is what the game writes on the screen, from the match's start to the moment on the
// picture, the newest at the bottom, in the game's own letters. The viewer hands it over
// (web/browser.hpp's `show_log`). It follows new lines while its end is in view; a visitor who
// scrolled up stays where they read, with a button back to the newest.
//
// THE SCORES are the hub's word of the server until the viewer says how they stand on the picture
// (`page_scores`): the page then asks the hub for the game's own board of them, `/side?game=<the
// look>&r=<the status record in hex>`, which keeps nothing and answers the same board any page has.
//
// The tabs show once the viewer said a line or its log's start: a game that hands no log over has
// the scores alone, as before. The browser keeps which tab was last picked (`localStorage`,
// `side`).
//
// ge:summary The panel beside the hub's picture: the scores and the match's whole log, two tabs
// ge:keywords hub side-panel tabs scores log-tab match-log side_panel side_answer obituaries
// ge:keywords autoscroll newest live-score
// ge:skill net
// ge:test tests/hub_side_panel_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "hub/skin.hpp"

namespace ge::hub {

class Stills;

// The panel around `scores` (board.hpp's `side_scores`, or `side_empty`), in `game`'s letters.
std::string side_panel(const std::string& scores, std::string_view game, const GameSkin* skin);
// The scores' place where the hub has none of its own: `instead` until the viewer says them.
std::string side_empty(const std::string& instead = "");
// `/side?...` answered; false for another path.
bool side_answer(const HubSpec& spec, const Stills* stills, std::string_view target, Answer& out);

}  // namespace ge::hub
