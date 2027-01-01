// The struck-through loudspeaker (mute_sign.hpp).
//
// ge:summary The struck-through loudspeaker that marks a muted player on a scoreboard
// ge:keywords mute-sign draw_mute_sign muted speaker-icon
// ge:skill ui
// ge:test tests/shooters_edge_voices_heard_test.cpp
#include "shooters_edge/hud/mute_sign.hpp"

#include <algorithm>

namespace shooters_edge::hud {

void draw_mute_sign(ge::ui::DrawList& dl, const ge::ui::Rect& r, float alpha) {
  const float s = std::min(r.w, r.h);
  const auto at = [&](float x, float y) { return ge::ui::Vec2{r.x + x * s, r.y + y * s}; };
  // The magnet and the cone, apart: a polygon drawn must be convex.
  const auto speaker = [&](float out, ge::ui::Color c) {
    const ge::ui::Vec2 magnet[] = {at(0.04f - out, 0.32f - out), at(0.3f, 0.32f - out),
                                   at(0.3f, 0.68f + out), at(0.04f - out, 0.68f + out)};
    const ge::ui::Vec2 cone[] = {at(0.3f, 0.32f - out), at(0.72f + out, 0.02f - 2 * out),
                                 at(0.72f + out, 0.98f + 2 * out), at(0.3f, 0.68f + out)};
    dl.polygon(magnet, ge::ui::solid(c));
    dl.polygon(cone, ge::ui::solid(c));
  };
  speaker(0.06f, {0, 0, 0, 0.8f * alpha});
  speaker(0, {1, 1, 1, alpha});
  dl.line(at(0.04f, 0.96f), at(0.96f, 0.04f), 0.16f * s, {1, 0.1f, 0.08f, alpha});
}

}  // namespace shooters_edge::hud
