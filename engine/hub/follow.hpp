// WHOM THE PICTURE FOLLOWS, on the pages that show one (docs/hub.md § Whom the picture follows):
// the followed player marked in the scores, a name pressed to follow him, and the Auto button over
// the picture. The viewer says what it can do and what is so, and is asked for the rest
// (web/follow.hpp); until it says so there is no button, and the names are only names.
//
// ge:summary The hub's page half of following: the mark, names to press, the Auto button
// ge:keywords hub follow auto-track auto-tracking follow_script track_button data-p scoreboard
// ge:keywords click-name follow-player spectate
// ge:skill net
// ge:test tests/hub_follow_test.cpp
#pragma once

#include <string>

namespace ge::hub {

// The Auto button, for the controls over the picture (picture_buttons.cpp); hidden until the
// viewer has a camera that chooses.
std::string track_button();
// The script behind it and the scores (`#live-score`, each player's `data-p`); once a page, after
// both. Scores taken from a fresh copy of the page (the `scores` event) are marked again, and the
// keyboard keeps its place in them.
std::string follow_script();

}  // namespace ge::hub
