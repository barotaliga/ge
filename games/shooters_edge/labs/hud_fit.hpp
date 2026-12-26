// HOW FAR ONE GAME'S HUD IS FROM ANOTHER'S PICTURE OF IT, over the HUD'S OWN PIXELS: those either
// changed from the bare frame both were drawn over, so a small bar on a large view is not scored
// by the view behind it. A piece drawn in another place or left out counts twice, once where it is
// and once where it should be.
//
// ge:summary The HUD score: how far ours is from the original's over the pixels either drew
// ge:keywords hud_fit HudFit hud-pixels within-4 within-16 mean apart bare-frame picture-score
// ge:keywords compare-original status-bar
// ge:skill classic-compare labs
// ge:test tests/shooters_edge_hud_fit_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "lab/raster.hpp"

namespace ge::classic::labs {

// How far a HUD is from the original's over the HUD's own pixels.
struct HudFit {
  size_t pixels = 0;                     // the HUD's own; 0: neither drew anything
  double within4 = 100, within16 = 100;  // % of them no channel of which is off by more levels
  double mean = 0;                       // levels: the mean difference of a channel over them
  int left = 0, top = 0, right = 0, bottom = 0;  // the box round what is off by more than 16
};

// The most any colour channel of pixel `at` is apart.
inline int hud_apart_at(const lab::Picture& a, const lab::Picture& b, size_t at) {
  int most = 0;
  for (size_t k = 0; k < 3; k++)
    most = std::max(most, std::abs(int(a.rgba[at + k]) - int(b.rgba[at + k])));
  return most;
}

// `ours` held to `original`, both drawn over `bare` (pictures of one size; another size fits 0%).
// `apart`, when given: black where they agree within 4 levels, amber within 16, red beyond, the
// view behind left grey.
inline HudFit hud_fit(const lab::Picture& original, const lab::Picture& bare,
                      const lab::Picture& ours, lab::Picture* apart = nullptr) {
  HudFit fit;
  const size_t bytes = original.rgba.size();
  if (bare.rgba.size() != bytes || ours.rgba.size() != bytes) {
    fit.within4 = fit.within16 = 0;
    return fit;
  }
  if (apart != nullptr) *apart = lab::create_picture(original.width, original.height, {0, 0, 0});
  size_t in4 = 0, in16 = 0;
  double sum = 0;
  fit.left = original.width, fit.top = original.height;
  for (size_t at = 0; at + 3 < bytes; at += 4) {
    const bool drawn = hud_apart_at(original, bare, at) != 0 || hud_apart_at(ours, bare, at) != 0;
    if (!drawn) {
      if (apart != nullptr) {
        const int grey = (bare.rgba[at] + bare.rgba[at + 1] + bare.rgba[at + 2]) / 9 + 24;
        for (size_t k = 0; k < 3; k++) apart->rgba[at + k] = uint8_t(grey);
      }
      continue;
    }
    fit.pixels++;
    const int off = hud_apart_at(original, ours, at);
    in4 += off <= 4 ? 1 : 0;
    in16 += off <= 16 ? 1 : 0;
    for (size_t k = 0; k < 3; k++)
      sum += std::abs(int(original.rgba[at + k]) - int(ours.rgba[at + k]));
    if (off > 16) {
      const int x = int(at / 4) % original.width, y = int(at / 4) / original.width;
      fit.left = std::min(fit.left, x), fit.right = std::max(fit.right, x + 1);
      fit.top = std::min(fit.top, y), fit.bottom = std::max(fit.bottom, y + 1);
    }
    if (apart != nullptr && off > 4) {
      apart->rgba[at] = off > 16 ? 230 : 210;
      apart->rgba[at + 1] = off > 16 ? 40 : 160;
      apart->rgba[at + 2] = 40;
    }
  }
  if (fit.right == 0) fit.left = fit.top = 0;
  if (fit.pixels == 0) return fit;
  fit.within4 = 100.0 * double(in4) / double(fit.pixels);
  fit.within16 = 100.0 * double(in16) / double(fit.pixels);
  fit.mean = sum / (3.0 * double(fit.pixels));
  return fit;
}

}  // namespace ge::classic::labs
