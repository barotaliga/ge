// QUAKE III ARENA'S FLAMING BANNER: the model its packs carry for the top of the main menu
// (`models/mapobjects/banner/banner5`), drawn on the CPU into a picture the menu lays across the
// top 120 rows of its 640 x 480 screen (q3_look.hpp). The model hangs 300 units in front of the eye
// and 32 below it, seen through a view 60 degrees wide and 19.6875 high, and sways five degrees
// either way round its upright, once in 31 seconds.
//
// Each part of the model is drawn by the material the packs' own script gives it, read into the
// brush plugin's material table and worked here a stage at a time: a stage's picture found by the
// part's own coordinates or by the eye's mirror image in the surface, moved as the script says
// (scaled, slid, turned, stretched, swung), its brightness steady or riding a wave, and either
// covering what is behind it or added to it as light. Parts that cover are drawn first, nearest
// wins; light is added over them wherever nothing nearer covers.
//
// ge:summary Quake III Arena's flaming menu banner: the packs' model drawn on the CPU as light
// ge:keywords q3-menu quake-iii-arena banner model flames additive layers scroll sway raster cpu
// ge:keywords material stages environment mirror turbulence wave depth
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "brush/material.hpp"
#include "ui/image.hpp"

namespace shooters_edge::menu {

// One stage of a part's material.
struct Q3BannerLayer {
  ge::ui::Image picture;
  bool adds = false;      // its light is added to what is behind; false: it covers it
  bool mirrored = false;  // found by the eye's mirror image in the surface, not the part's own
  std::vector<ge::brush::CoordMove> moves;
  ge::brush::Wave wave;  // its brightness; no cycle: steady at full
};

// A run of the model's triangles and the stages that draw it.
struct Q3BannerPart {
  uint32_t first = 0, count = 0;  // into `idx`
  std::vector<Q3BannerLayer> layers;
  bool covers() const { return !layers.empty() && !layers.front().adds; }
};

struct Q3Banner {
  std::vector<float> pos;     // xyz a vertex, the model's units (x ahead, y left, z up)
  std::vector<float> normal;  // xyz a vertex, unit length; empty: every one faces the eye
  std::vector<float> st;      // two a vertex, 0..1 across a picture
  std::vector<uint32_t> idx;  // three a triangle
  std::vector<Q3BannerPart> parts;

  bool ready() const {
    for (const Q3BannerPart& p : parts)
      if (p.count >= 3 && !p.layers.empty() && !p.layers.front().picture.empty()) return true;
    return false;
  }
};

// The banner at `t` seconds as a `width` x `height` picture: its light, see-through where none
// falls. Empty when the banner is not ready.
ge::ui::Image draw_q3_banner(const Q3Banner& banner, int width, int height, double t);

}  // namespace shooters_edge::menu
