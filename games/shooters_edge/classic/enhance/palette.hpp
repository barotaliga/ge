// A CLASSIC GAME'S PALETTE: the 256 colours its pack's indexed pictures are painted in, read off
// the pack by the content row, and where its glowing colours start.
//
// ge:summary A classic pack's 256-colour palette, read by the content row, and its fullbright range
// ge:keywords palette colormap fullbright indexed colours pack read_palette
// ge:skill classic
// ge:test tests/shooters_edge_classicenhance_texture_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>

#include "assets/image.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/pak.hpp"

namespace ge::classic {

// 256 RGB triples, as the content's palette file stores them.
struct Palette {
  std::array<uint8_t, 768> rgb{};
};
// The palette's entries from here on are drawn at full brightness by the classic renderer.
inline constexpr int kFullbrightFirst = 224;
// The content row's palette from the pack `bytes` (its directory `pak`); false with the reason
// when the pack has none of 768 bytes.
bool read_palette(const content::Profile& p, const vfs::Pak& pak, std::span<const uint8_t> bytes,
                  Palette* out, std::string* error);

// The picture as the classic renderer shows it: each index through the palette, opaque.
assets::Image to_rgba(std::span<const uint8_t> indexed, int width, int height,
                      const Palette& palette);

}  // namespace ge::classic
