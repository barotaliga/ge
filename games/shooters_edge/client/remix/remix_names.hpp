// WHAT QUAKE'S RULES AND BAR CALL ANOTHER GAME'S THINGS while they wear them (classic remix's
// `cr_items`; the names and pictures are profiles/thing_labels.hpp's, a lender's its own):
//
// - **The words**: Quake's rules name what a player picks up by the server's `localinfo <class>
//   "<name>"` lines ("You got the ..."), so each class one of the other game's things lies in
//   place of is named again (`worn_name_lines`), and by Quake's own name once it does not
//   (`own_name_line`).
// - **The pictures**: the status bar's armour and ammunition and the guns of the inventory bar are
//   drawn from the other game's own bar, each fitted into the space Quake's picture had; a gun
//   carried but not in the hand is darker, as Quake's are (`dress_bar`). Quake II's things need
//   none of it: their own bar is drawn (client/module/game_screen.hpp). Ours have names and no
//   pictures.
// - **The words on the bar**: the one under the ammunition's count and the melee weapon's, in
//   capitals as Quake's stand there (`HudArt::ammo_word`, `HudArt::melee_word`).
//
// Quake II's and Quake III Arena's bars put their own right: games/q2/server/q2_bar.cpp and
// games/q3/client/q3_worn_names.hpp.
//
// ge:summary Another game's names and bar pictures in Quake's pickup words and status bar
// ge:keywords worn_name_lines own_name_line dress_bar localinfo pickup-words bar-icons cr_items
// ge:keywords remix-names inventory-bar ammo-word ammo_word melee_word
// ge:skill classic ui
// ge:test tests/shooters_edge_thing_labels_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/hud/art.hpp"

namespace shooters_edge::client {

// The server lines that name what `r` wears; none while the things are Quake's own or another
// game's rules play.
std::vector<std::string> worn_name_lines(const RemixFiles& r);
// The line that gives class `class_name` its own name again.
std::string own_name_line(std::string_view class_name);
// `r`'s things' pictures and words over Quake's in `art`; each one its files do not hold stays.
void dress_bar(const RemixFiles& r, hud::HudArt& art);

}  // namespace shooters_edge::client
