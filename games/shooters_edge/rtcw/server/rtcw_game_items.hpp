// The things lying about in Return to Castle Wolfenstein's single player: the map's items and what
// the dead let go of (what each does to its taker is defs/rtcw_sp_pickup.hpp's).
//
// THE MAP'S ITEMS are put down 200 ms after the level starts, so that what they lie on is there:
// each falls to the floor under it unless the map hangs it where it is, and rides what it lies on.
// One with a name is not there until something uses it. One inside a wall is dropped and counted.
//
// TAKING: a player who walks within reach (50 ahead, 36 to a side) takes what is of use, when its
// client asks for that (`cg_autoactivate`); the use key takes the thing looked at in any case. A
// clipboard is only taken by the use key: its page opens, and it may stay. The taker's client is
// told which item it was, the item's own targets are used, and it is gone for good unless the map
// brings it back. A meal goes in helpings and leaves its plate.
//
// DROPPED weapons are thrown ahead of the body, bounce at half the speed, come to rest on whole
// units and stay.
//
// HELD things are used later (`rtcw_held_used`): wine heals 25, a flask of stamina keeps the legs
// fresh for a minute, a book opens. The hands' step takes the use off the count.
//
// Not yet: characters taking things.
//
// ge:summary Return to Castle Wolfenstein's items in single player: put down, dropped, taken
// ge:keywords rtcw item pickup drop dropped-weapon treasure clipboard respawn autoactivate
// ge:keywords item-registration touch holdable wine book use-item
// ge:skill shooter
// ge:test tests/rtcw_game_items_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwSpEntity;

inline constexpr int32_t kRtcwTypeItem = 2;
// Single player's events of an item: on its taker, on itself as it comes back, told to all.
inline constexpr int32_t kRtcwSpEventPickup = 30, kRtcwSpEventPickupQuiet = 31,
                         kRtcwSpEventPickupAll = 32, kRtcwSpEventItemBack = 63,
                         kRtcwSpEventSound = 68, kRtcwSpEventPopup = 136, kRtcwSpEventBook = 137,
                         kRtcwSpEventGivePage = 138;
// The texts that say which items the level holds, and the clipboards' pages.
inline constexpr int32_t kRtcwSpTextStats = 23, kRtcwSpTextItems = 27, kRtcwSpTextClipboards = 1008;

struct RtcwItemOut {
  int32_t entity = 0;
  int32_t item = 0;      // its row
  bool there = false;    // to be seen and taken
  bool dropped = false;  // it was somebody's: its entity is lent
  bool hangs = false;    // it never falls
  int32_t back_ms = 0;   // level ms it comes back (0: it does not)
  int32_t sound = 0;     // its own, by number
  int32_t page = 0;      // a clipboard's page of the notebook
};

struct RtcwItems {
  std::vector<RtcwItemOut> all;
  int32_t down_ms = -1;  // when the map's are put down (-1: they are)
  int32_t taken = 0, stuck = 0;
};

// The map's item `e`, held back until the level's things are in place.
void rtcw_item_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// The level's items told to the clients, once all are known.
void rtcw_items_known(RtcwGameRules& r);
// A frame: put down, fallen, bounced, come back; and what the campaign's dead dropped.
void rtcw_items_frame(RtcwGameRules& r);
// The player in `slot` has moved: what lies within its reach.
void rtcw_items_reached(RtcwGameRules& r, int32_t slot);
// The use key on `entity`: whether it was an item.
bool rtcw_item_activate(RtcwGameRules& r, int32_t entity, int32_t slot);
// Something used the item by name: it is there again. False when `entity` is no item.
bool rtcw_item_use(RtcwGameRules& r, int32_t entity);

// Item `entity` crushed: it is no more. False when that is no item.
bool rtcw_item_crushed(RtcwGameRules& r, int32_t entity);
// The held things the client in `slot` used since its state counted `events_before`.
void rtcw_held_used(RtcwGameRules& r, int32_t slot, int32_t events_before);
// The mission's figures sent anew to the clients.
void rtcw_send_stats(RtcwGameRules& r);

}  // namespace shooters_edge::server
