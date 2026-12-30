// A GAME'S FINE LETTERS MADE READY FOR A PAGE: a game that can draw its letters larger than its
// content holds them hands the sheet over (`HubStills::fine_skin`, spec.hpp); the hub draws none
// itself. A browser draws a glyph at any size by filtering the sheet, which reads past the edge of
// its cell, so every cell gets a rim of its own edge here, or the letter beside it shows as specks;
// and the sheets are packed as files once, since packing one takes longer than a page may wait.
//
// ge:summary A skin's fine letters and board pictures made ready: a rim round each cell, PNG files
// ge:keywords hub pack_fine_skin rimmed_letters glyph sheet cell rim upscaled letters png
// ge:skill net
// ge:test tests/hub_skin_test.cpp
#pragma once

namespace ge::hub {

struct CardPicture;
struct GameSkin;

inline constexpr int kRimPart = 4;  // a rim is this part of its cell, on each side

// The sheet with a rim round each of its 16 x 16 cells; a sheet of no such cells as it is.
CardPicture rimmed_letters(const CardPicture& sheet);

// `skin`, its letters and pictures as fine as they get, made ready: the sheets rimmed
// (`GameSkin::pitch`), everything packed (`GameSkin::files`).
void pack_fine_skin(GameSkin& skin);

}  // namespace ge::hub
