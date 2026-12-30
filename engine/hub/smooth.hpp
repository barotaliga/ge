// A GAME'S OLD LETTERS MADE FINE: a skin whose letters are a few texels high (skin.hpp) looks
// broken into squares at a page's sizes, so its sheet and the pictures its scoreboard names are
// drawn again four times larger by the texture grower (docs/blueprint.md), their see-through
// outlines with them. It runs on whatever a game's `skin` hook gives, so every game's letters get
// it and none asks for it; a skin that says `smooth` is fine already and is left alone.
//
// ge:summary A skin's coarse letters and board pictures drawn again four times larger, see-through
// ge:keywords hub grow_skin smooth letters upscale glyph sheet board pictures scoreboard
// ge:skill net
// ge:test tests/hub_skin_test.cpp
#pragma once

#include <string>

namespace ge::hub {

struct CardPicture;
struct GameSkin;

inline constexpr int kSkinGrow = 4;     // how much larger
inline constexpr int kCoarseCell = 24;  // a glyph's cell this wide or wider is fine as it is

// Whether `skin`'s letters are coarse enough to be drawn again.
bool coarse_letters(const GameSkin& skin);

// The letters and every board picture drawn again; sets `skin.grown`. Seconds of work the first
// time: each picture is kept in the folder `kept` ("" keeps none) under a hash of what it was grown
// from, and read from there after.
void grow_skin(GameSkin& skin, const std::string& kept);

// A sheet of 16 x 16 cells, each grown on its own inside a rim of its own edge (`GameSkin::pitch`),
// so that nothing of the next glyph shows at a cell's side however small a page draws it.
CardPicture grown_letters(const CardPicture& sheet);
CardPicture grown_picture(const CardPicture& picture);

}  // namespace ge::hub
