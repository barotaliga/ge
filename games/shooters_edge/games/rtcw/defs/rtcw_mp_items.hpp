// RETURN TO CASTLE WOLFENSTEIN'S MULTIPLAYER ITEMS: everything that can lie about in a match, row
// by row, in the order its numbers go on the wire (an entity's item, the pickup event, the list of
// items a level holds). The rows are the campaign's kind (`RtcwSpItem`), but the list and several
// amounts are multiplayer's own: the medic's pack is "Med Health", the lieutenant's "Ammo Pack",
// the thing one side carries off is the "Objective".
//
// Powers, keys and held things past the first few are numbered otherwise than in the campaign.
//
// ge:summary Return to Castle Wolfenstein's multiplayer items: the table, its powers and lookups
// ge:keywords rtcw multiplayer item-table health-pack ammo-pack objective red-flag blue-flag
// ge:keywords binoculars-key powerup-numbers rtcw_mp_items
// ge:skill classic shooter
// ge:test tests/rtcw_mp_items_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace ge::classic {

// Where multiplayer's powers are, for those the campaign numbers otherwise.
inline constexpr int32_t kRtcwMpPowerNofatigue = 11;
inline constexpr int32_t kRtcwMpPowerRedflag = 12;   // carries the Axis's objective
inline constexpr int32_t kRtcwMpPowerBlueflag = 13;  // the Allies'
inline constexpr int32_t kRtcwMpKeyBinocs = 6;

std::span<const RtcwSpItem> rtcw_mp_items();

// The row of a map entity's class, 0 when it is no item.
int32_t rtcw_mp_find_item(std::string_view class_name);
// The row that gives `weapon`.
int32_t rtcw_mp_find_weapon_item(int32_t weapon);
// The model of `weapon` a match's figures hold: made for the hand of their skeletal body, which the
// item's own third-person model lies wrong in. Empty: they hold that one. A pack may lack some.
std::string_view rtcw_mp_hand_model(int32_t weapon);

}  // namespace ge::classic
