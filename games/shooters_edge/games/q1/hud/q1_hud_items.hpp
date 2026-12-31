// QUAKE'S ITEMS WORD ON ITS STATUS BAR: what Quake's program says in its items word (the 32 item
// bits and the weapon in hand; status.hpp) read onto the classic bar through the HUD's seam
// (shooters_edge/hud/items_bar.hpp). The base game's word gives the ammunition icon (bits 7-10, a
// pack's own weapon in hand included). A MISSION PACK's graphics archive replaces the base game's
// whole and adds its own pictures by name; the pack's set loads when every one of its pictures is
// there (any pack or mod whose archive carries the same names gets the same status bar), and the
// bar then reads the word as that pack's program fills it:
//
//   - Scourge of Armagon: the laser cannon (bit 23) and Mjolnir (bit 7) after the beam gun, the
//     proximity gun (bit 16) sharing the grenade launcher's slot, the wetsuit (bit 24) and empathy
//     shields (bit 25) on the item row, the keys on the main bar, the runes from bits 28-31.
//   - Dissolution of Eternity: a pack gun in hand over its base slot (no flash), the inventory bar
//     by the family in hand, the armour (bits 23-25) and the ammunition icon off the moved bits,
//     the power shield (bit 29) and anti-grav belt (bit 30) on the item row, no runes, and its team
//     border over the portrait in a team game (teamplay 4 to 6, its capture modes).
//
// ge:summary Quake's items word on its status bar: the ammunition bits and the mission packs' bars
// ge:keywords q1 hud items-word mission-pack scourge-of-armagon dissolution-of-eternity
// ge:keywords pack-pictures team-border q1_items_bar armagon eternity inventory-bar
// ge:skill ui
// ge:test tests/shooters_edge_hud_test.cpp
#pragma once

#include "shooters_edge/hud/art.hpp"

namespace shooters_edge::hud {

// Quake's fill for the set `find` reads: the mission pack's pictures when a pack's whole set is
// there, else the base game's reading alone.
// `dressed`: set to make the same with its pack's pictures changed, when a pack has some.
ItemsBarFill q1_items_bar(const PictureFind& find, ItemsBarDressed* dressed = nullptr);

}  // namespace shooters_edge::hud
