// WHAT PLAYERS OF RETURN TO CASTLE WOLFENSTEIN'S MULTIPLAYER HAND ROUND AND FIGHT OVER.
//
// - **Packs**: a medic throws health and a lieutenant ammunition, for a quarter of the charge bar
//   each. Half a minute later a pack can no longer be taken, sinks, and is gone. Whoever threw it
//   scores a point for every fourth health pack, or third ammunition pack, that a teammate of
//   another class takes.
// - **Guns let go of**: the fallen leave the gun they held once they go to wait, unless it is
//   one that only a soldier's own choice brings (the heavy ones). A soldier or a lieutenant may
//   throw the two-handed gun away with the drop button, to take another. The rounds in its clip go
//   with it; it lies there for half a minute.
// - **The objective**: a player who takes the other side's carries it until death, and it falls
//   from the body. Its own side brings it home by touching it; half a minute untouched does too,
//   and so does a place nothing may lie in. Everyone hears of each of these, and the map's script
//   is told (`RtcwMatch::calls`).
//
// ge:summary Return to Castle Wolfenstein's multiplayer packs, dropped guns and the objective
// ge:keywords rtcw match medic-pack ammo-pack drop-weapon objective flag stolen returned secure
// ge:keywords rtcw_match_throw_pack rtcw_match_drop_gun rtcw_match_item_taken
// ge:skill shooter
// ge:test tests/rtcw_match_items_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwItemOut;

// The pack in the hands of `slot` thrown; false when that is no pack.
bool rtcw_match_throw_pack(RtcwGameRules& r, int32_t slot);
// The drop button of `slot`, down or up.
void rtcw_match_drop_button(RtcwGameRules& r, int32_t slot, bool down);
// `slot` goes to wait for a wave: the gun it fell with is left where it lies.
void rtcw_match_leave_gun(RtcwGameRules& r, int32_t slot);
// `slot` lets go of the objective it carries, if any.
void rtcw_match_let_go(RtcwGameRules& r, int32_t slot);
// `slot` has taken `item`: the giver's points, the objective's news. True when that is all of it,
// and the item is no more.
bool rtcw_match_item_taken(RtcwGameRules& r, const RtcwItemOut& item, int32_t slot);
// Something let go is gone untaken: an objective goes home.
void rtcw_match_item_lost(RtcwGameRules& r, const RtcwItemOut& item);
// Each frame: packs nobody took sink.
void rtcw_match_items_frame(RtcwGameRules& r);
// `killer` struck down `victim`, of the other side: more points when that one carried the
// killer's objective, or either stood near where it is kept or in sight of it. False when neither.
bool rtcw_match_objective_guarded(RtcwGameRules& r, int32_t victim, int32_t killer);

}  // namespace shooters_edge::server
