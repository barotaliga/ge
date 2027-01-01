// WHAT A MULTIPLAYER MATCH OF RETURN TO CASTLE WOLFENSTEIN DRAWS OVER THE VIEW, on the list
// rtcw_hud.hpp describes. The player's weapons are in the multiplayer release's numbers; the one
// chosen (`RtcwHudMemory::chosen`), whose scope is looked through, is in the campaign's.
//
// THE ITEMS its own HUD file (`ui_mp/hud.txt`) names by number are the campaign's, but health and
// ammunition stand in the packs' brass digits, health is told with the lives left beside it, and
// one more bar shows how far the class's tool has charged.
//
// AROUND THEM, in this order:
//  - under the items: the flash of a zoom, the crosshair with its still part over the one that
//    opens, a scope's or the binoculars' board, the dynamite's timer, the name under the crosshair,
//    the thing picked up, the side's chat;
//  - over them: the vote or a complaint, the side's players in the corner, and, unless the
//    scoreboard is up, the message in the middle, the warmup's count, whom the player follows,
//    what happened, the compass, an objective's message, the round's clock with who holds each
//    goal, and the word on when the next wave goes in; then what covers the view.
//
// The scoreboard is rtcw_match_board.hpp's, and is drawn last.
//
// ge:summary Return to Castle Wolfenstein's multiplayer HUD: items, compass, goals, side's list
// ge:keywords rtcw multiplayer hud match-hud compass goal-flags round-clock team-list chat vote
// ge:keywords warmup reinforcement spectator follow recharge-bar digits crosshair-name
// ge:keywords rtcw_match_under rtcw_match_over rtcw_match_item rtcw_match_value
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_told.hpp"

namespace shooters_edge::hud {

struct RtcwMatchNow {
  const RtcwMatchTold* told = nullptr;  // with its texts
  std::span<const ge::classic::RtcwEntityState> entities;
  // The keys a word is bound to, as a line tells them (`rtcw_key_names`); "" when none is.
  std::function<std::string(std::string_view word)> key;
  int32_t looked_at = -1;    // the client last under the crosshair
  int32_t looked_since = 0;  // when he last was
  bool board = false;        // the scoreboard is asked for
  int32_t board_since = 0;   // when it last came up
  int32_t board_let_go = 0;  // when it last was no more; 0 never
  uint32_t muted = 0;        // the places the player muted, a bit each
  bool side_menu = false;    // the page to choose a side and a class is up
};

// Whether the items are drawn: a living player's own, or his whom he follows.
bool rtcw_match_items_up(const RtcwHudInput& in);
void rtcw_match_item(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out);
float rtcw_match_value(const RtcwHudInput& in, int32_t number, bool share);

void rtcw_match_under(const RtcwHudInput& in, RtcwHudOps& out);
void rtcw_match_over(const RtcwHudInput& in, RtcwHudOps& out);

// Milliseconds of the round left at `time`; below 0 once it is over its limit.
int32_t rtcw_match_time_left(const RtcwMatchTexts& texts, int32_t time);
// Seconds until the next wave of `side` goes in, 1 at the least.
int32_t rtcw_match_wave_in(const RtcwMatchTexts& texts, int32_t side, int32_t time);
// "m:ss".
std::string rtcw_clock(int32_t ms);

}  // namespace shooters_edge::hud
