// THE POWERS' SHELLS AND THE ITEMS' PULSE IN EVERY GAME (r_powershells, r_itempulse). Quake II
// draws both from its own bits (its look, read first into the `PowerIn`'s Quake II half); Quake had
// neither, its powers shown by their glow on the walls alone, so it takes them from its own bits
// when the player asks: quad damage (its blue glow bit) a blue shell on its carrier, the pentagram
// (the red) a red one, both magenta (the pickups glow by the same bits and wear none); an item (a
// model that turns as it lies, its model file's rotate flag) pulses. Each is drawn only while its
// switch is on, in any game. Kept here, beside the models' draw, so a build without Quake II
// draws them too.
//
// - THE PULSE: the light gains 0.1 * sin(7 t) a channel, never under 80 % of the light before it.
// - THE SHELL: a second copy of the model, untextured, its points pushed 4 units out along their
//   normals, a flat colour that ignores the room's light, at 0.3.
//
// ge:summary The powers' shells and the items' pulse in every game, by each game's own bits
// ge:keywords power_look r_powershells r_itempulse q1-shells colour-shell glow pulse item-pulse
// ge:skill classic render shooter
// ge:test tests/shooters_edge_q2_look_test.cpp
#pragma once

#include <algorithm>
#include <cstdint>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

inline constexpr uint32_t kFirstQuad = 64u, kFirstPentagram = 128u;  // Quake's glow bits
inline constexpr uint32_t kFirstRotates = 8u;                        // its model flag
inline constexpr float kShellPushUnits = 4;  // a shell's points out along their normals
inline constexpr float kShellAlpha = 0.3f;

struct PowerIn {
  bool q2 = false;                    // Quake II's entity: its look read already (below)
  bool player = false;                // a player (never an item)
  uint32_t effects = 0;               // Quake's effect bits
  uint32_t model_flags = 0;           // Quake's model file flags
  bool shell = false, pulse = false;  // Quake II's look
  float shell_rgb[3] = {0, 0, 0};
};
struct PowerLook {
  bool shell = false, pulse = false;
  float shell_rgb[3] = {0, 0, 0};
};

inline PowerLook power_look(const PowerIn& in, bool power_shells, bool item_pulse) {
  PowerLook out;
  if (in.q2) {
    out.shell = in.shell && power_shells;
    out.pulse = in.pulse && (in.shell ? out.shell : item_pulse);  // a shell pulses its colour
    for (int c = 0; c < 3; c++) out.shell_rgb[c] = in.shell_rgb[c];
    return out;
  }
  const bool blue = (in.effects & kFirstQuad) != 0, red = (in.effects & kFirstPentagram) != 0;
  if (power_shells && in.player && (blue || red)) {  // a power's pickup glows, never wears one
    out.shell = true;
    out.shell_rgb[0] = red ? 1.0f : 0.0f;
    out.shell_rgb[2] = blue ? 1.0f : 0.0f;
  }
  out.pulse = item_pulse && !out.shell && !in.player && (in.model_flags & kFirstRotates) != 0;
  return out;
}

// The pulse on a light `rgb` at the picture's clock `t` (seconds).
inline void power_pulse(float rgb[3], double t) {
  const float gain = static_cast<float>(0.1 * ge::core::libm::sin(7 * t));
  for (int c = 0; c < 3; c++) rgb[c] = std::max(rgb[c] * 0.8f, rgb[c] + gain);
}

}  // namespace shooters_edge::client
