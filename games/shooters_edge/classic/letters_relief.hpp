// LETTERS IN RELIEF: a classic menu's big letters are pictures of carved metal, a dozen pixels
// tall, each with its own light painted on. Drawn large, that painting is a heap of blots. So a
// letter is taken apart: its outline is traced (letters_traced.hpp) and rounded a little, its rim
// is what lies within a pixel of it, its edges are sloped and lit from above, and only the slow run
// of light over its face is the painting's. The metal is the pack's: a ramp of its own colours from
// dark to light, which the light picks from, so every letter of a set is the same metal whether the
// pack has it or not.
//
// A letter can be drawn wider or taller than its texels say (a capital from its small capital): the
// outline is stretched, the rim and the slope keep their width.
//
// ge:summary A classic menu's carved letters drawn large: outline, rim, sloped edges lit anew
// ge:keywords letter relief carved emboss bevel rim metal ramp menu upscale distance-field lit
// ge:skill classic ui
// ge:test tests/shooters_edge_letters_relief_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "assets/image.hpp"

namespace ge::classic {

// Colours by lightness, 0 to 255 in steps of 8 (0.3 R + 0.6 G + 0.1 B): the means of what was
// taken.
class MetalRamp {
 public:
  void take(const uint8_t* rgb);
  bool empty() const;
  // The colour at a lightness, run between the steps that hold one and past the last as they go.
  std::array<float, 3> at(float light) const;

 private:
  std::array<std::array<float, 4>, 32> sum_{};
};

// A letter's texels: which are its metal, and how light each is painted (none: all of it `tone`).
struct ReliefLetter {
  int w = 0, h = 0;
  std::vector<uint8_t> in;
  std::vector<float> light;
  float tone = 0;
};

// Rubs out what is wear at a texel and a blot when large: specks of metal under `speck` texels,
// pits inside of up to `pit`, and nicks a texel wide in a side.
void smooth_relief(ReliefLetter& letter, int speck, int pit);

struct ReliefLook {
  MetalRamp metal;
  float round = 0.35f;         // how far a corner is rounded, in texels
  float slope = 1.4f;          // how wide the sloped edge is
  float lit = 60, dark = 34;   // how much lighter an edge turned up is, and darker one turned down
  float painted = 0.5f;        // how much of the painting's own light over the face is kept
  std::array<float, 3> rim{};  // the rim's colour
  float rim_w = 1, rim_fade = 0;  // whole this far out, in texels, and then fading over this far
  float drop_x = 0, drop_y = 0;   // where the rim lies from the letter: a shadow's
};

// Where the letter's w x h texels stand in the picture drawn, in its pixels.
struct ReliefRoom {
  float x = 0, y = 0, w = 0, h = 0;
};

// The letter in a clear picture of `width` x `height`, `d` pixels a texel wide its rim and slope.
assets::Image draw_relief(const ReliefLetter& letter, const ReliefLook& look, int width, int height,
                          const ReliefRoom& room, int d);

}  // namespace ge::classic
