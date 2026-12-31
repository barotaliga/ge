// WHAT A RETURN TO CASTLE WOLFENSTEIN MOVE SOUNDS LIKE TO THE CAMPAIGN'S CHARACTERS: how many of
// the events a move made are noises they may hear (server/rtcw_cast_hear.hpp says who does).
//
//   const int32_t before = ps.event_sequence;
//   ... the move ...
//   const int32_t noises = rtcw_move_noises(ps, before, cmd.buttons);
//
// - A footstep on any ground, unless the body crouches or its player holds walk. Wading and
//   swimming make none.
// - A landing hard enough to hurt, however the body moves. A short drop makes none.
// Each is one noise of `kRtcwStepHeard` where the body then is.
//
// ge:summary Return to Castle Wolfenstein's noises of a move: footsteps and hard landings
// ge:keywords rtcw noise footstep audible-event hard-landing sneak walk-button crouch-quiet
// ge:skill shooter
// ge:test tests/rtcw_move_noise_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

inline constexpr float kRtcwStepHeard = 256;

// The noises among the events made since the count stood at `since` (the last few of them, when
// more were made than the state holds), by a body whose player holds `buttons`.
int32_t rtcw_move_noises(const RtcwPlayerState& ps, int32_t since, int32_t buttons);

}  // namespace ge::classic
