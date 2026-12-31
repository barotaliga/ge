// THE COLOURS A SPRITE'S OR A SPECK'S NUMBERS STAND FOR. A paletted game's sprites and effects
// hold no colours, only numbers into their own game's palette. While classic remix opens another
// paletted game's files beside the played one's, each is painted by the palette of the game it is
// of: Quake's (`.spr`) by `gfx/palette.lmp`, Quake II's (`.sp2`) by the one `pics/colormap.pcx`
// carries. (A lent model's skins are put into colours as it is opened: the games' adapters.)
//
// ge:summary Quake's and Quake II's palettes read where a remix opens both games' files
// ge:keywords both-palettes palette remix cr_items sprite speck particle colours first_shades
// ge:skill render classic
// ge:test tests/shooters_edge_both_palettes_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "shooters_edge/client/content/files.hpp"

namespace shooters_edge::client {

struct BothPalettes {
  std::vector<uint8_t> first,
      second;  // Quake's, Quake II's; empty: the files hold none of that game's
  // What the sprite `path` is painted by; `played`: the played game's.
  std::span<const uint8_t> of_sprite(std::string_view path, std::span<const uint8_t> played) const {
    const std::span<const uint8_t> own = path.ends_with(".sp2")   ? second
                                         : path.ends_with(".spr") ? first
                                                                  : played;
    return own.empty() ? played : own;
  }
};

BothPalettes read_both_palettes(const SearchPath& files);

}  // namespace shooters_edge::client
