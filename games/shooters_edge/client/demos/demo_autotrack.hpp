// AUTOTRACK: the camera of a multiview recording following the hottest player on its own, cut by
// cut, worked out once over the whole demo before a video is made of it (demo_video.hpp's
// `autotrack`), so the cut can land before a fight rather than after it.
//
// THE CUTS are the shooter's planner's (shooter/autotrack.hpp: the rating's streaks and recent
// kills, the margin, the dwell, the waits); this file samples the recording every `every_s` and
// rates what each player holds, his KIT:
//   kit = armour x armour weight + 50 x weapon weight + powerup weight + frags
// - armour weight: green 1, yellow 2, red 3 (the items' armour bit); weapon weight: the best
//   weapon held (the item bits, ammunition not counted), in the order launcher 10, arc 10,
//   grenades 6, heavy spiker 4, spiker 2, double 4, scattergun 2, blade 1; powerup weight: the
//   ring 500, quad 900 and shield 1000, summed for each held;
// - the quad or the shield just taken cuts at once ("quad", "shield").
//
// A Quake II multiview recording (.mvd2) is rated the same, off the stats its view carries for the
// demo player (q2_demo_mvd2.hpp): the weapon in hand stands for the weapons held, no powerups.
// A Quake III Arena server's recording carries each player's place and frags but one player's
// stats, so his streaks and the match's moments choose there.
//
// A pure function of the demo and the settings: the same plan every run.
//
// ge:summary Autotrack: the hottest player's cuts over a multiview recording, by kit and streaks
// ge:keywords autotrack hottest-player streak kill-streak camera-cuts follow-player mvd
// ge:keywords demovideo track-switch rating dwell margin deathwait lookahead
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_autotrack_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "shooter/autotrack.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"

namespace shooters_edge::client {

using ge::shooter::autotrack_at;
using ge::shooter::AutotrackCut;
using ge::shooter::AutotrackPlan;
using ge::shooter::AutotrackSettings;

// The rating's kit part (armour, weapons, powerups, frags) for a player's stats.
double autotrack_kit(int32_t items, int32_t armour, int32_t frags);

// Every slot of the frame `d` stands at, as the planner takes it. `items` is the caller's memory of
// what each held at the last sample (a powerup new since then cuts at once).
void autotrack_players(const Demo& d, std::array<ge::shooter::TrackPlayer, 32>& now,
                       std::array<int32_t, 32>& items);

// `opened` (as `open_demo` left it) and its scan into the plan. False with the reason and the
// next step when it is not a multiview recording or a frame does not read.
bool autotrack_plan(const Demo& opened, const DemoScan& scan, const AutotrackSettings& set,
                    AutotrackPlan& out, std::string& error);

}  // namespace shooters_edge::client
