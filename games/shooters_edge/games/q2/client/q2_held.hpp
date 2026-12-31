// QUAKE II'S HAND (client/held/held.cpp asks through Quake II's row of the client's module table,
// client_module.hpp): the weapon its rules or a hosted game library hold and the frame they put
// it on, drawn by the shared hand (its place, stride and sinking at death as any game's); a shot
// each time Quake II's own hand steps onto a frame that fires. And a recording's held weapon by
// its view model's name.
//
// ge:summary Quake II's hand: its rules' or a game library's weapon and frame, a recording's gun
// ge:keywords q2 held-weapon hand q2_held step_q2_held q2_demo_weapon native-hand fire-frame
// ge:keywords client-module
// ge:skill shooter render
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <span>

#include "shooters_edge/client/held/held.hpp"

namespace shooters_edge::client {

// The hand when Quake II's rules or a game library keep it (into `out`); false under other rules.
bool q2_held(const Listen& l, const PlayerState& p, const ViewState& v, HeldState& s,
             const view::ViewSettings& settings, std::span<const ge::viewmodel::HeldModel> models,
             double t, double dt, view::HandFrame& out);

// The weapon a Quake II recording's player holds, by its view model's name (the level's model the
// frame names): its row in the rules' table, the held set's order; 0, the blaster, for none known.
int q2_demo_weapon(const DemoState& s);

// ... and its lit model, sent while the plasma beam burns, drawn in the weapon's place.
void q2_demo_lit(const DemoState& s, std::span<const ge::viewmodel::HeldModel> models,
                 view::HandFrame& f);
// The frame of weapon `w`'s held model of `count` frames that the frame sent shows (another game's
// under `cr_items` has a rest and its shot alone).
int q2_demo_frame(const DemoState& s, int w, int frame, int count);
// Whether weapon `w`'s hand fires a shot on its way from frame `before` to `now`.
bool q2_demo_fires(int w, int before, int now);

}  // namespace shooters_edge::client
