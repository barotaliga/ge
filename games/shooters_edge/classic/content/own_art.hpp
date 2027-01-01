// A PLAYER'S OWN LETTERS, STATUS BAR AND MENU PICTURES, in a game whose own are small and in its
// palette's colours (Quake, Quake II): what draws them cuts and places them by the pack's pixels,
// so a picture of any size is brought to a whole number of its own for each of the pack's.
//
//   const std::string places[] = {"textures/charsets/conchars", "gfx/conchars"};
//   uint32_t k = own_art(files, places, 128, 128, "the game's letters", 8, &img);   // 0: none
//
// The pictures of a set are drawn at one size together, so `k` is 1, 2, 4 or 8: each divides the
// larger ones. Found as every picture of a player's is (own_pictures.hpp).
//
// ge:summary A player's own letters, bar and menu pictures at a whole multiple of the pack's size
// ge:keywords own-art charset conchars high-resolution hud-picture status-bar menu-picture multiple
// ge:keywords own_art fitted_art art_times replacement-hud density
// ge:skill classic
// ge:test tests/classic_content_own_pictures_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "assets/image.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classic::content {

// How many pixels for each of the pack's a picture `width` wide gives where the pack's is `w`: the
// nearest of 1, 2, 4 and 8, `most` at the largest.
int art_times(int width, int w, int most);
// `img` at `art_times` the pack's `w` x `h` into `out`, and the multiple.
uint32_t fitted_art(const assets::Image& img, int w, int h, int most, assets::Image* out);
// The first picture of `places` (no endings) the player has, so fitted; 0 when there is none. One
// that does not read is named on the status line, `own` saying what is drawn.
uint32_t own_art(const SearchPath& files, std::span<const std::string> places, int w, int h,
                 std::string_view own, int most, assets::Image* out);

}  // namespace ge::classic::content
