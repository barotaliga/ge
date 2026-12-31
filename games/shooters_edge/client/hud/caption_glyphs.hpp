// A GAME'S GLYPH SHEET FROM ITS PACKS: the client row's hook (client_module.hpp's
// `caption_glyphs`) that reads the sheet a game writes its console in off its own packs, for words
// drawn in the game's letters over a picture (the demo video's corner, demo_caption.hpp;
// classic/glyph_caption.hpp draws them). A game with no hook, or whose packs lack the sheet, gets
// the engine's charset. Quake's: games/q1/client/q1_caption_glyphs.hpp.
//
// ge:summary The client row's hook that reads a game's glyph sheet off its packs
// ge:keywords caption-glyphs glyph-sheet conchars packs module-hook caption_find
// ge:skill shooter ui
// ge:test tests/shooters_edge_demo_caption_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ui/image.hpp"

namespace shooters_edge::client {

// A file by its path in the game: a view into `store` or into a pack, empty when none has it
// (files.hpp's `find_file`).
using CaptionFind =
    std::function<std::span<const uint8_t>(std::string_view path, std::vector<uint8_t>& store)>;

// The hook: the packs' glyph sheet into `*out` (16 x 16 cells, see-through where the game draws
// nothing); false with the reason in `*why` when the packs lack it.
using CaptionGlyphsFn = bool (*)(const CaptionFind& find, ge::ui::Image* out, std::string* why);

}  // namespace shooters_edge::client
