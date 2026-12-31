// QUAKE II'S MOVE BEHIND THE KIT'S SEAM: `q2_move` as a `MoveStep`, so what plays a player through
// `player_move` (the way search's proof, a lab's walk) plays him by Quake II's own bits: its packed
// eighths, its crouch, its ladders, its landing pause. The solids are the kit's (`MoveWorld`); what
// is carried between commands is the kit's `MoveState`, and holds all that `Q2State` does for a
// living player.
//
// ge:summary Quake II's own move run through the kit's player_move, over the kit's solids
// ge:keywords q2 q2_plays move-step seam q2_move move_settings move_state packed-state
// ge:skill classic shooter
// ge:test tests/shooters_edge_q2_way_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include "shooter/pmove.hpp"

namespace ge::classic {

// Names Quake II's move as the one these settings' players move by, with its speeds, its body and
// where it reads the water.
void q2_plays(ge::shooter::MoveSettings& settings);

}  // namespace ge::classic
