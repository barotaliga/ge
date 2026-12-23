// WHO MAKES A CLASSIC TEXTURE LARGE: the choices of `r_upscaler`, one row each, read by whoever
// makes the enhanced textures (classicenhance/pipeline.hpp, `ge tool classicenhance`'s
// `--upscaler`) and by whoever draws them (enhance/cached.hpp). A new upscaler is one more row here
// and one more branch in classicenhance/redrawn.cpp.
//
// - **0, kernel** and **1, network** (the default) make the cache's own `textures/`, one in the
//   other's place: a run by the other makes them again.
// - **2, blueprint** draws the walls and floors anew from their shapes and materials
//   (blueprint/draw.hpp) into a folder of its own, `textures-blueprint/`, beside `textures/`.
//   Skies, liquids, models, 2D art and the baked light stay as `textures/`'s upscaler makes them,
//   and a texture its folder lacks is drawn from `textures/`. So both sets are kept, and changing
//   the setting swaps them with nothing made again.
//
// ge:summary The texture upscalers r_upscaler picks from, and the cache folder each one fills
// ge:keywords r_upscaler upscaler choices kernel network trained blueprint redrawn folder
// ge:keywords textures-blueprint upscaler_row find_upscaler
// ge:skill classicenhance
// ge:test tests/classic_enhance_cached_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ge::classic {

struct UpscalerRow {
  int32_t value;            // r_upscaler's
  std::string_view word;    // the tool's --upscaler=, and the stage's key
  std::string_view folder;  // where its walls are kept, below the pack's cache folder
  std::string_view text;    // the menu's words
};

inline constexpr std::string_view kTexturesFolder = "textures";
inline constexpr UpscalerRow kUpscalers[] = {
    {0, "kernel", kTexturesFolder, "EDGE KERNEL"},
    {1, "network", kTexturesFolder, "TRAINED"},
    {2, "blueprint", "textures-blueprint", "REDRAWN FROM SHAPES"},
};
inline constexpr int32_t kUpscalerCount = sizeof(kUpscalers) / sizeof(kUpscalers[0]);
inline constexpr int32_t kDefaultUpscaler = 1;

// The row of `value`; the default's for a value that has none.
constexpr const UpscalerRow& upscaler_row(int32_t value) {
  return kUpscalers[value >= 0 && value < kUpscalerCount ? value : kDefaultUpscaler];
}
// The row named `word`; null when none is.
constexpr const UpscalerRow* find_upscaler(std::string_view word) {
  for (const UpscalerRow& u : kUpscalers)
    if (u.word == word) return &u;
  return nullptr;
}
// Whether `u` keeps its walls apart from the textures stage's (the redrawn stage makes them).
constexpr bool draws_apart(const UpscalerRow& u) { return u.folder != kTexturesFolder; }

}  // namespace ge::classic
