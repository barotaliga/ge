// THE SIGN OF A MUTED PLAYER: a small loudspeaker struck through in red, drawn from lines and
// shapes, so every game's scoreboard has it with no picture of its own. Each board puts it where
// its rows have room: Quake's left of the line, Quake II's on the player's face, Quake III's on
// his head.
//
// ge:summary The struck-through loudspeaker that marks a muted player on a scoreboard
// ge:keywords mute-sign draw_mute_sign muted scoreboard speaker-icon
// ge:skill ui
// ge:test tests/shooters_edge_voices_heard_test.cpp
#pragma once

#include "ui/draw.hpp"

namespace shooters_edge::hud {

// The sign filling `r` (as high as it is wide), at `alpha`.
void draw_mute_sign(ge::ui::DrawList& dl, const ge::ui::Rect& r, float alpha = 1);

}  // namespace shooters_edge::hud
