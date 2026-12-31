// What the campaign's HUD and a multiplayer match's draw alike, whichever lays it out: the boards
// of the scopes and the binoculars, a mounted gun's sight, the crosshair's colour by health, the
// flash of a zoom, and all that covers the view (fire, a shock, a wound, a script's fade).
// Weapons are in the campaign's numbers here.
//
// ge:summary Return to Castle Wolfenstein's HUD parts shared by the campaign and a match
// ge:keywords rtcw hud scope-board binoculars gun-sight crosshair-health zoom-flash screen-cover
// ge:skill ui shooter
// ge:test tests/rtcw_hud_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace shooters_edge::hud {

RtcwTint rtcw_crosshair_health(const ge::classic::RtcwPlayerState& ps, float alpha);
// What stands in place of the game's own mark, when anything does: the shared style picked, which
// keeps its size however the aim strays, or else another game's mark. False: neither.
bool rtcw_put_other_mark(const RtcwHudInput& in, const RtcwTint& tint, RtcwHudOps& out);
// Another game's mark in the middle, in its own colours lit by `tint`. It stands still, at its own
// size times the player's `crosshair_size`. False when none is lent.
bool rtcw_put_lent_mark(const RtcwHudInput& in, const RtcwTint& tint, RtcwHudOps& out);
// The board of the scope `weapon` is; false when it has none.
bool rtcw_put_scope(const RtcwHudInput& in, int32_t weapon, RtcwHudOps& out);
void rtcw_put_binoculars(RtcwHudOps& out);
void rtcw_put_gun_sight(RtcwHudOps& out);
void rtcw_put_zoom_flash(const RtcwHudInput& in, RtcwHudOps& out);
void rtcw_put_cover(const RtcwHudInput& in, RtcwHudOps& out);

}  // namespace shooters_edge::hud
