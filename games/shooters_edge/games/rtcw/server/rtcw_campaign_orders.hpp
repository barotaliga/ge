// WHAT A SINGLE PLAYER CHARACTER'S SCRIPT ORDERS ABOUT ITS WEAPONS, ITS FIGHT AND ITS WAITING, over
// the game's state (rtcw_campaign_frame.hpp hands each such action here). The player's own script
// orders the same of the player.
//
// - **Weapons**: `giveweapon` (a second pistol makes the pair; a scoped rifle and its rifle come
//   together; a knife and a monster's attack come with endless rounds; a zombie given its first
//   attack no longer burns), `takeweapon` (one, or `all` with every round), `selectweapon` (in its
//   hands at once, and kept there while it can be used), `setammo` and `setclip` (rounds added to
//   the reserve, or the clip set and what it cannot hold put in the reserve). An unknown name
//   holds `setammo` and `setclip` for good and is a fault for the others.
// - **The fight**: `attack` lets it fire again, at one named character first when it names one;
//   `noattack <ms>` holds its fire, `nosight <ms>` blinds it and `sight` ends that.
// - **`wait <ms|forever> [range] [name]`**: the script goes on after the time. With range 0 the
//   character stays where it is; with a range it may move, but holds its ground while it can hit
//   its enemy or its enemy can do nothing to it, and past the range goes back to where the wait
//   began; with none it does as it likes. A name has it face that entity all the while.
//
// ge:summary Return to Castle Wolfenstein's script orders: weapons given, fire held, waiting
// ge:keywords rtcw cast-script giveweapon takeweapon selectweapon setammo setclip attack noattack
// ge:keywords nosight wait moverange facetarget
// ge:skill shooter
// ge:test tests/rtcw_campaign_orders_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"

namespace shooters_edge::server {

// The character of exactly that name in the level (`player` the player): its slot, -1.
int32_t rtcw_campaign_cast_named(const RtcwGame& game, const RtcwCampaign& c,
                                 std::string_view name);
// An entity's target name; a character's is its spawner's (the player has none).
std::string_view rtcw_campaign_target_name(const RtcwGame& game, const RtcwCampaign& c,
                                           int32_t number);

// The entity with that target name, or the character of that name: its number, -1.
int32_t rtcw_campaign_named(const RtcwGame& game, const RtcwCampaign& c, std::string_view name);

// One order carried out. `ear` is the think's (none outside a frame's thinks: a wait then only
// starts); `fault` is left what the order got wrong.
struct RtcwOrder {
  RtcwGame& game;
  RtcwCampaign& c;
  const RtcwScript& script;
  const RtcwScriptAction& action;
  int32_t slot;  // whose script it is
  const RtcwCastEar* ear = nullptr;
};

// Carries out `o` when it is one of the orders above: whether it is, and in `done` whether the
// script goes on.
bool rtcw_campaign_order(const RtcwOrder& o, bool& done, std::string& fault);

}  // namespace shooters_edge::server
