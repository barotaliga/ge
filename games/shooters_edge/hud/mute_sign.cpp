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
  const auto horn = [&](float out, ge::ui::Color c) {  // the magnet and the cone in one outline
    const ge::ui::Vec2 shape[] = {
        at(0.08f - out, 0.34f - out),     at(0.34f, 0.34f - out), at(0.66f + out, 0.08f - 2 * out),
        at(0.66f + out, 0.92f + 2 * out), at(0.34f, 0.66f + out), at(0.08f - out, 0.66f + out)};
    dl.polygon(shape, ge::ui::solid(c));
  };
  horn(0.06f, {0, 0, 0, 0.8f * alpha});
  horn(0, {1, 1, 1, alpha});
  dl.line(at(0.02f, 0.94f), at(0.98f, 0.06f), 0.3f * s, {0, 0, 0, 0.8f * alpha});
  dl.line(at(0.02f, 0.94f), at(0.98f, 0.06f), 0.17f * s, {1, 0.12f, 0.1f, alpha});
}

}  // namespace shooters_edge::hud
