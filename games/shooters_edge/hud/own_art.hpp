// OUR OWN THINGS ON THE STATUS BAR (`cr_items se`): a set's pictures of the guns, their
// ammunition and the armour changed for ours (classic/own_icons.hpp), at the set's own sizes and
// density, so every look of the HUD, its inventory bar and its frag lines show what is really
// carried; a mission pack's own among them (`HudArt::items_bar_dressed`). Everything else (faces,
// keys, figures, panels) stays the set's.
//
// ge:summary A HUD set's guns, ammunition and armour changed for pictures of our own things
// ge:keywords hud-art own-icons cr_items-se inventory-bar gun-picture ammo-icon wear_own_things
// ge:skill ui classic
// ge:test tests/classic_own_icons_test.cpp
#pragma once

#include "shooters_edge/hud/art.hpp"

namespace shooters_edge::hud {

// `art`'s guns (held, lit in hand and flashing at a pickup), ammunition and armour as ours. A
// picture the set lacks stays missing; one ours cannot be drawn for stays the set's.
void wear_own_things(HudArt& art);

}  // namespace shooters_edge::hud
