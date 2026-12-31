// QUAKE'S ITEMS COMING BACK, CLOCKED BY THE WATCHER (`r_respawns` on a recording or a server that
// tells nothing of them): a deathmatch item's pickup is heard (its sound at the taker), the item
// of that kind gone from the frame near there is due back by the rules' own times (armor and
// health 20 s, weapons and ammo 30 s, ammo 15 s under deathmatch 3 and 5, the quad and the suit
// 60 s, the pentagram and the ring 300 s; nothing under deathmatch 2 but the powerups), and
// DemoState::items_back holds it for the hologram. A megahealth is not clocked (it comes back 20 s
// after its taker's health has rotted down, which a watcher cannot see), nor anything in a game
// alone or cooperative.
//
// ge:summary Quake's items coming back clocked off pickups heard (recordings, classic servers)
// ge:keywords q1 qw r_respawns item-back pickup respawn-time hologram q1_clock_items_back
// ge:keywords deathmatch
// ge:skill shooter replay
// ge:test tests/shooters_edge_q1_items_back_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::client {

// The item kinds a pickup's sound names (0: none of them).
enum class Q1ItemKind : uint8_t { none, armor, health, weapon, ammo, quad, pentagram, ring, suit };

// The kind an item's model is (none: not an item that comes back, or a megahealth).
Q1ItemKind q1_item_kind(std::string_view model);

// The kind a pickup's sound names (none: no pickup's).
Q1ItemKind q1_pickup_kind(std::string_view sound);

// Seconds an item of `kind` stays gone under `deathmatch` (0: it does not come back).
int q1_item_back_s(Q1ItemKind kind, int deathmatch);

// The frame just read: the items seen lying kept, each pickup heard matched to its item gone from
// the frame, and every item due back put in `s.items_back`. Nothing when a server told its own.
void q1_clock_items_back(DemoState& s);

}  // namespace shooters_edge::client
