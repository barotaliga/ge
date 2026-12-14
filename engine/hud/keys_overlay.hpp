// THE KEYS OVERLAY, drawn over a recording that kept every player's commands: a cross of four
// move keys, a wide jump key and a wide fire key below it, a row (or rows) of the other buttons
// that someone in the recording used, a crouch key when anyone crouched, and a square beside
// them where the last half second of aiming is traced with the latest point in the middle.
// Held buttons light up. Input is the plain `KeysPicture`; `replay/keys_trail.hpp` fills one
// from any game's commands.
//
// One number scales it all: `size`, the height of a key in pixels. Keys are spaced by 0.12 of it.
// The HUD style gives the colours (ink for a held key with a dark label, the plate for a free
// one with a caption label, the accent for the square's middle) and the caption face.
//
// ge:summary The keys overlay: move keys, jump, fire and every pressed button lit, the pointer's
// ge:summary path traced in a box beside them
// ge:keywords keys-overlay demo-keys input-overlay wasd jump fire duck buttons mouse-path view
// ge:keywords trail recording replay hud key-cap
// ge:skill replay
// ge:test tests/hud_keys_overlay_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "hud/hud.hpp"
#include "ui/draw.hpp"

namespace ge::hud {

// A key past the cross and the wide pair: its label and whether it is down.
struct ExtraKey {
  std::string label;
  bool down = false;
};

// One moment, already decided: which keys are down, which extra keys exist, the aim's trace.
struct KeysPicture {
  // The cross, clockwise from the top: W, D, S, A.
  std::array<bool, 4> cross{};
  bool jump = false;
  bool fire = false;
  std::vector<ExtraKey> extras;  // in the order drawn
  std::vector<ui::Vec2> trace;   // oldest first; drawn when it has two points or more
  bool trace_in_counts = false;  // pointer counts; false: degrees of view
};

// The overlay with its top-left at `at`; returns the height it took, px.
float draw_keys(ui::DrawList& out, const Style& style, ui::Vec2 at, float size,
                const KeysPicture& pic);

}  // namespace ge::hud
